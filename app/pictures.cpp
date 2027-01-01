// The pictures of the game on show. Everything slow is done on the loader's thread with a renderer of its own: reading the
// artwork, finding the buttons and the openings in it, and making the surfaces with the controller. The display only gets
// finished pictures. What is shown changes in one step, once all of it is there (Look).
#include "app.h"
#include "../third_party/stb_image.h"
#include "../third_party/stb_image_write.h"
#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <set>

#ifndef GW_LOOKS
#define GW_LOOKS "?"
#endif

namespace ui {
namespace fs = std::filesystem;

Away::Away() : surface_(SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32)), r_(surface_ ? SDL_CreateSoftwareRenderer(surface_) : nullptr) { if (r_) g_ = std::make_unique<Gfx>(r_); }
Away::~Away() { g_.reset(); if (r_) SDL_DestroyRenderer(r_); SDL_DestroySurface(surface_); }

// --- finished surfaces on disk -------------------------------------------------

namespace {
constexpr uint64_t kMostKept = 60'000'000; // bytes, for all games together
constexpr const char* kKind = "Beep & Watch surface 2";

// All that decides how one looks, besides the wish itself: the artwork file and this version of the app
std::string stamp_of(const std::string& art, bool own) { return std::string(GW_VERSION) + "|" + GW_LOOKS + (own ? "|own|" : "|") + file_stamp(art); }

std::string sum_of(const std::string& s) {
    uint64_t h = 1469598103934665603ull;
    for (const char c : s) h = (h ^ uint8_t(c)) * 1099511628211ull;
    char t[20];
    std::snprintf(t, sizeof t, "%016llx", (unsigned long long)h);
    return t;
}

std::string file_of(const std::string& dir, const std::string& game, const std::string& key) {
    return dir + game + "-" + sum_of(key) + ".face";
}

void put(std::string& s, const std::string& t) { const uint32_t n = uint32_t(t.size()); s.append(reinterpret_cast<const char*>(&n), 4); s += t; }
bool get(const std::string& s, size_t& at, std::string& t) {
    uint32_t n = 0;
    if (s.size() - at < 4) return false;
    std::memcpy(&n, s.data() + at, 4);
    at += 4;
    if (s.size() - at < n) return false;
    t = s.substr(at, n);
    at += n;
    return true;
}
} // namespace

static std::shared_ptr<Flat> unpacked(const std::string& png) {
    auto px = std::make_shared<Flat>();
    int n = 0;
    unsigned char* p = stbi_load_from_memory(reinterpret_cast<const unsigned char*>(png.data()), int(png.size()), &px->w, &px->h, &n, 4);
    if (!p) return nullptr;
    px->px.assign(p, p + size_t(px->w) * size_t(px->h) * 4);
    stbi_image_free(p);
    return px;
}
static std::string packed(const Flat& px) {
    std::string png;
    const auto add = [](void* to, void* data, int size) { static_cast<std::string*>(to)->append(static_cast<const char*>(data), size_t(size)); };
    return stbi_write_png_to_func(add, &png, px.w, px.h, 4, px.px.data(), px.w * 4) ? png : std::string();
}

// Reads one back. Nothing if it is of another artwork file, another version of the app, or damaged.
std::shared_ptr<PlayScreen::Made> PlayScreen::read_made(const std::string& file, const std::string& stamp, std::string& key) {
    std::ifstream f(fs::u8path(file), std::ios::binary);
    if (!f) return nullptr;
    std::string s((std::istreambuf_iterator<char>(f)), {});
    if (s.size() < 16 || sum_of(s.substr(0, s.size() - 16)) != s.substr(s.size() - 16)) return nullptr;
    s.resize(s.size() - 16);
    size_t at = 0;
    std::string kind, was, facts, rest, png;
    if (!get(s, at, kind) || kind != kKind || !get(s, at, was) || was != stamp || !get(s, at, key) || !get(s, at, rest) || rest.size() != sizeof(SDL_FRect) || !get(s, at, facts) || !get(s, at, png)) return nullptr;
    const auto px = unpacked(png);
    if (!px) return nullptr;
    auto m = std::make_shared<Made>();
    m->face = std::make_shared<Face>();
    std::memcpy(&m->rest, rest.data(), sizeof m->rest);
    if (!m->face->from_facts(facts, px)) return nullptr;
    m->ok = true;
    m->stamp = stamp;
    std::error_code ec;
    fs::last_write_time(fs::u8path(file), fs::file_time_type::clock::now(), ec); // used: it goes last
    return m;
}

namespace {
void write_made(const std::string& dir, const std::string& file, const std::string& stamp, const std::string& key, SDL_FRect rest, const std::string& facts, const Flat& px) {
    std::error_code ec;
    fs::create_directories(fs::u8path(dir), ec);
    const std::string png = packed(px);
    std::string s;
    if (png.empty()) return;
    put(s, kKind); put(s, stamp); put(s, key); put(s, std::string(reinterpret_cast<const char*>(&rest), sizeof rest)); put(s, facts); put(s, png);
    s += sum_of(s);
    bool ok = false;
    { std::ofstream f(fs::u8path(file + ".tmp"), std::ios::binary); f.write(s.data(), std::streamsize(s.size())); ok = f.good(); }
    if (ok) fs::rename(fs::u8path(file + ".tmp"), fs::u8path(file), ec);
    if (!ok || ec) { fs::remove(fs::u8path(file + ".tmp"), ec); return; }
    // Those not used for the longest time go
    struct Old { fs::path p; fs::file_time_type t; uint64_t size; };
    std::vector<Old> all;
    uint64_t sum = 0;
    for (fs::directory_iterator it(fs::u8path(dir), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e;
        if (it->path().extension() != ".face") continue;
        all.push_back({it->path(), it->last_write_time(e), uint64_t(it->file_size(e))});
        sum += all.back().size;
    }
    std::sort(all.begin(), all.end(), [](const Old& a, const Old& b) { return a.t < b.t; });
    for (auto& o : all) { if (sum <= kMostKept) break; fs::remove(o.p, ec); sum -= o.size; }
}
} // namespace

// --- what is to be shown ---------------------------------------------------------

int PlayScreen::kind_now() const {
    const auto b = below();
    // Nothing of ours is on the other display, or nothing at all, and this one has to have the buttons: as if it were the only one
    const bool alone = b == App::Below::Apps || (b == App::Below::Black && a_.fingers() && !pair_layout().device);
    return a_.dual() && !alone ? pair_kind() : 2 + (game_.info->screen_count > 1);
}

PlayScreen::Look PlayScreen::look_now() const {
    Look l;
    l.kind = kind_now();
    l.layout = shown_layout(chosen_layout());
    l.swapped = a_.swapped(a_.dual() ? pair_kind() : l.kind);
    l.style = a_.touch_look;
    l.touch[0] = touch_now(false);
    l.touch[1] = touch_now(true);
    if (l.kind < 2 && !(l.kind == 1 && l.layout.place == App::Place::Split) && l.layout.beside == App::Beside::Black) l.touch[0] = l.touch[1] = false; // chosen to stay empty
    if (l.kind == 1 && l.layout.place == App::Place::Split && !l.layout.device) l.touch[0] = a_.split_keys || a_.fingers(); // its own choice: there is room below the lower screen
    l.pad = a_.last_pad != 0;
    l.names = !a_.handheld() && a_.guide[l.kind < 2];
    const auto* e = a_.entry(game_.info->id);
    l.art = e ? e->art : game_.art;
    const std::string id = game_.info->id;
    l.own = a_.own_labels.count(id) > 0;
    const auto chosen = [&](const std::string& k) { const auto v = a_.views.find(k); return v == a_.views.end() ? std::string() : v->second; };
    l.screen = chosen(id + "#screen");
    l.unit = chosen(id);
    // The LCD is shown close up; a whole unit on the only display needs no more than that has
    const float most = std::max(a_.w, a_.h) * 1.4f;
    l.quality = l.kind < 2 || !l.layout.device || most > 3000 ? 3000 : most > 2200 ? 3000 : most > 1600 ? 2200 : 1600;
    if (l.kind >= 2 && l.layout.device && most > 3000) l.quality = 4096;
    return l;
}

// Which views that takes. Both also need the names of all views, which are in the artwork.
PlayScreen::Names PlayScreen::names_for(const std::vector<gw::View>& views, const Look& l, const Need& n) {
    Names r;
    const auto pick = [&](const std::string& name, bool screen) { return views[size_t(pick_view(views, name, screen))].name; };
    r.screen = pick(l.screen, true);
    r.unit = pick(n.pair ? unit_view_for(views, r.screen, l.unit) : l.unit, false);
    return r;
}

PlayScreen::Need PlayScreen::need() const { // for shown_
    Need n;
    n.screen = !layout().device;
    n.pair = device_behind() || surface_around();
    n.unit = layout().device || unit_below() || pieces_wanted() || n.pair;
    return n;
}

const std::shared_ptr<PlayScreen::Pic>* PlayScreen::pic(const std::string& art, const std::string& name, bool screen, int quality, bool own) const {
    for (auto& p : pics_) if (p->art == art && p->name == name && p->screen == screen && p->quality >= quality && p->own == own) return &p;
    return nullptr;
}

// --- loading ---------------------------------------------------------------------

struct PlayScreen::Loaded {
    std::string error, warning, rom_note, stamp;
    bool rom_older = false;
    std::shared_ptr<GameData> game; // the first time
    std::vector<gw::View> views;
    std::vector<std::shared_ptr<Pic>> pics;
    std::shared_ptr<GameView> unit; // whose openings these are
    std::vector<GameView::Opening> openings;
    std::map<std::string, std::shared_ptr<Made>> made;
};

// The surfaces of a game used last, so that they are there with its first picture.
std::map<std::string, std::shared_ptr<PlayScreen::Made>> PlayScreen::kept_for(const std::string& dir, const std::string& game, const std::string& stamp) {
    struct Old { std::string p; fs::file_time_type t; };
    std::vector<Old> all;
    std::error_code ec;
    for (fs::directory_iterator it(fs::u8path(dir), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e;
        const std::string name = it->path().filename().u8string();
        if (name.rfind(game + "-", 0) == 0 && it->path().extension() == ".face") all.push_back({dir + name, it->last_write_time(e)});
    }
    std::sort(all.begin(), all.end(), [](const Old& a, const Old& b) { return a.t > b.t; });
    if (all.size() > 3) all.resize(3);
    std::map<std::string, std::shared_ptr<Made>> r;
    for (size_t i = all.size(); i-- > 0;) { std::string key; if (auto m = read_made(all[i].p, stamp, key)) r[key] = m; } // the newest last: it stays the newest
    return r;
}

// All that what is read depends on.
std::string PlayScreen::load_key(const std::string& rom, const Look& l, const Need& n) {
    return file_stamp(rom) + "\n" + rom + "\n" + stamp_of(l.art, l.own) + "\n" + l.art + "\n" + l.screen + "\n" + l.unit + "\n" + std::to_string(l.quality) + std::to_string(l.layout.device) + std::to_string(n.screen) + std::to_string(n.unit) + std::to_string(n.pair);
}

// The pictures of one view in memory, ready to make surfaces from. On any thread but that of the display.
std::shared_ptr<GameView> PlayScreen::copy_of(const gw::GameInfo* info, const std::vector<gw::View>& views, const std::string& art, const std::string& name, int quality, bool own, std::string* warning, const std::atomic<bool>* stop) {
    auto g = std::make_unique<GameData>();
    g->info = info;
    g->own_labels = own;
    g->views = views;
    for (size_t i = 0; i < views.size(); i++) if (views[i].name == name) g->view = int(i);
    load_view_images(*g, art, quality, stop);
    if (warning) *warning = g->warning;
    auto v = std::make_shared<GameView>(std::move(g));
    v->work();
    return v;
}

// On the loader's thread. When stopped, what is in `out` is of no use.
void PlayScreen::read_all(Loaded& out, App* app, const gw::GameInfo* info, const std::string& rom, bool first, const Look& l, const Need& n, const std::vector<Have>& have, const std::atomic<bool>* stop) {
    // The ROM and the pictures are read at the same time
    std::future<std::unique_ptr<GameData>> game;
    if (first) game = std::async(std::launch::async, [&] { return load_rom(*info, rom, stop); });
    GameData d;
    d.info = info;
    load_views(d, l.art);
    out.warning = d.warning;
    out.views = d.views;
    out.stamp = stamp_of(l.art, l.own);
    const auto names = names_for(d.views, l, n);
    const auto known = [&](const std::string& name, bool screen, int quality) { for (auto& h : have) if (h.name == name && h.screen == screen && h.quality >= quality) return h.away; return std::shared_ptr<GameView>(); };
    const auto read = [&](const std::string& name, bool screen, int quality) {
        auto p = std::make_shared<Pic>();
        p->art = l.art; p->name = name; p->screen = screen; p->quality = quality; p->own = l.own; p->stamp = out.stamp;
        p->away = copy_of(info, d.views, l.art, name, quality, l.own, &p->warning, stop);
        p->view = p->away->handed();
        if (const auto* box = screen ? nullptr : p->away->unit_box(); box && !Face().plain(*p->away, p->colour)) { // no unit has buttons or an LCD there
            const int w = 12, h = 90;
            const auto px = p->away->read(nullptr, {box->x + box->w * .025f, box->y + box->h * .2f, box->w * .06f, box->h * .6f}, w, h);
            std::vector<uint8_t> c[3];
            for (size_t i = 0; i < px.size(); i++) if (i % 4 < 3) c[i % 4].push_back(px[i]);
            for (auto& v : c) std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
            p->colour[0] = p->colour[1] = {c[0][c[0].size() / 2], c[1][c[1].size() / 2], c[2][c[2].size() / 2], 255};
        }
        return p;
    };
    const auto add = [&](const std::shared_ptr<Pic>& p) { if (out.warning.empty()) out.warning = p->warning; out.pics.push_back(p); return p->away; };
    const int unit_quality = l.layout.device ? l.quality : 3000;
    std::shared_ptr<GameView> screen, unit;
    std::future<std::shared_ptr<Pic>> unit_read;
    if (n.unit && !(unit = known(names.unit, false, unit_quality))) unit_read = std::async(std::launch::async, read, names.unit, false, unit_quality);
    std::future<std::map<std::string, std::shared_ptr<Made>>> kept;
    if (first) kept = std::async(std::launch::async, kept_for, app->pref + "faces/", std::string(info->id), out.stamp);
    if (n.screen && !(screen = known(names.screen, true, 3000))) screen = add(read(names.screen, true, 3000));
    if (unit_read.valid()) unit = add(unit_read.get());
    if (screen && unit && info->screen_count > 1) {
        unit->openings_from(nullptr, *screen);
        out.unit = unit;
        out.openings = unit->openings();
    }
    if (stop && *stop) return;
    if (first) {
        out.game = game.get();
        if (!out.game->error.empty()) { out.error = out.game->error; return; }
        out.rom_note = out.game->rom_note;
        out.rom_older = out.game->rom_older;
        out.made = kept.get();
    }
}

// A game that is read before it is opened
struct PlayScreen::Ahead {
    std::string key;
    std::atomic<bool> stop{false};
    std::shared_ptr<Loaded> got;   // there when all is read
    std::function<void()> ready;   // the game was opened meanwhile, and waits for it
    std::string art;               // of the name
    std::shared_ptr<Flat> name;
    bool named = false;            // it is known
};

void PlayScreen::forget(App& a) {
    if (!a.ahead) return;
    const auto h = std::static_pointer_cast<Ahead>(std::move(a.ahead));
    a.ahead = nullptr;
    h->stop = true;
    if (h->got) for (auto& p : h->got->pics) a.loader->post([away = std::move(p->away)] {}); // see drop()
    h->got = nullptr;
}

void PlayScreen::prepare(App& a, const Entry& e) {
    forget(a);
    Look l;
    Need n;
    { PlayScreen as(a, e); l = as.shown_; n = as.need(); } // as it would open now
    const auto h = std::make_shared<Ahead>();
    h->key = load_key(e.rom, l, n);
    h->art = l.art;
    a.ahead = h;
    const bool guide = !l.art.empty() && a.at_start != App::AtStart::Never && a.guide_there();
    a.loader->post([h, app = &a, info = e.info, rom = e.rom, l, n, guide] {
        if (h->stop) return;
        auto out = std::make_shared<Loaded>();
        read_all(*out, app, info, rom, true, l, n, {}, &h->stop);
        std::shared_ptr<GameView> unit;
        for (auto& p : out->pics) if (!p->screen) unit = p->away;
        app->finish([h, app, out] {
            if (h->stop) { for (auto& p : out->pics) app->loader->post([away = std::move(p->away)] {}); return; }
            h->got = out;
            app->mark("game ready ahead");
            if (const auto use = std::move(h->ready)) use(); // which may be the end of h
        });
        if (!guide || h->stop) return;
        const auto px = name_of(app->pref + "faces/", info, l.art, l.unit, unit.get());
        app->finish([h, px] { h->name = px; h->named = true; });
    });
}

void PlayScreen::load(const Look& l, const Need& n) {
    if (!base_ && a_.ahead) {
        const auto h = std::static_pointer_cast<Ahead>(a_.ahead);
        if (h->key == load_key(game_.rom, l, n)) {
            a_.ahead = nullptr;
            if (h->named) { sign_ = {}; sign_.art = h->art; sign_.px = h->name; sign_.known = true; }
            const auto use = [this, alive = alive_, app = &a_, h, l] {
                const auto got = std::move(h->got);
                if (*alive) { loaded(*got, l); return; }
                for (auto& p : got->pics) app->loader->post([away = std::move(p->away)] {});
            };
            if (h->got) use(); else loading_ = true, h->ready = use;
            return;
        }
        forget(a_);
    }
    loading_ = true;
    std::vector<Have> have;
    for (auto& p : pics_) if (p->art == l.art && p->own == l.own) have.push_back({p->name, p->screen, p->quality, p->away});
    a_.loader->post([this, alive = alive_, app = &a_, info = game_.info, rom = base_ ? std::string() : game_.rom, first = !base_, model = model_, l, n, have] {
        auto out = std::make_shared<Loaded>();
        read_all(*out, app, info, rom, first, l, n, have, nullptr);
        if (model && first && out->game && out->error.empty()) { // a game in progress
            auto& m = *out->game->machine;
            m.run(gw::Machine::kTickRate * 3);
            m.press(gw::Action::GameA, true); m.run(gw::Machine::kTickRate / 4);
            m.press(gw::Action::GameA, false); m.run(gw::Machine::kTickRate * 6);
        }
        app->finish([this, alive, app, out, l] {
            if (*alive) { loaded(*out, l); return; }
            for (auto& p : out->pics) app->loader->post([away = std::move(p->away)] {});
        });
    }, true);
}

void PlayScreen::loaded(Loaded& got, const Look& l) {
    loading_ = false;
    news_++;
    changed();
    if (!got.error.empty()) { error_ = got.error; start_ = {}; return; }
    if (!got.warning.empty()) note(got.warning, 6);
    views_ = std::move(got.views);
    views_of_ = l.art;
    views_known_ = true;
    for (auto& p : got.pics) pics_.push_back(p);
    for (auto& p : pics_) if (got.unit && p->away == got.unit) { p->view->openings(got.openings); p->fits = names_for(views_, l, Need{true, true, true}).screen; }
    for (auto& [k, m] : got.made) made_[k] = m;
    if (!got.game) return;
    rom_note_ = got.rom_note;
    rom_older_ = got.rom_older;
    if (!rom_note_.empty() && a_.noted.insert(game_.rom).second) { a_.save_settings(); if (note_time_ <= 0) note(rom_note_, 7); } // once; later in Settings
    base_ = std::make_unique<GameView>(std::make_unique<GameData>(std::move(*got.game)));
    base_->upload(a_.r);
    if (model_) { base_->update(a_.ghost); return; }
    std::ifstream f(fs::u8path(a_.state_path(*game_.info)), std::ios::binary);
    run_ = std::make_unique<Runner>(std::move(base_->data->machine), std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {}), a_.timing, a_.tap, std::move(base_->data->twin), a_.follow_clock());
    run_->volume = a_.volume;
    if (f) if (const auto n = a_.players.find(game_.info->id); n != a_.players.end()) two_ = n->second;
}

// The name of the game, cut from the artwork once and then kept in a small file. On the loader's thread; null: there is none in it.
// have: any picture of the unit from that artwork; null: it is read here.
std::shared_ptr<Flat> PlayScreen::name_of(const std::string& dir, const gw::GameInfo* info, const std::string& art, const std::string& view, GameView* have) {
    const std::string file = dir + info->id + ".name", stamp = stamp_of(art, false);
    {
        std::ifstream f(fs::u8path(file), std::ios::binary);
        std::string s((std::istreambuf_iterator<char>(f)), {}), was, png;
        size_t at = 0;
        if (s.size() > 16 && sum_of(s.substr(0, s.size() - 16)) == s.substr(s.size() - 16) && get(s, at, was) && was == stamp && get(s, at, png)) {
            if (png.empty()) return nullptr;
            if (auto px = unpacked(png)) return px;
        }
    }
    std::shared_ptr<GameView> own;
    if (!have) { // only the screen is on the display
        auto g = std::make_unique<GameData>();
        g->info = info;
        load_views(*g, art);
        g->view = pick_view(g->views, view, false);
        load_view_images(*g, art, 1600);
        own = std::make_shared<GameView>(std::move(g));
        own->work();
        have = own.get();
    }
    const auto px = Face().sign(*have, 160);
    std::string s;
    put(s, stamp);
    put(s, px ? packed(*px) : std::string());
    s += sum_of(s);
    std::error_code ec;
    fs::create_directories(fs::u8path(dir), ec);
    std::ofstream(fs::u8path(file), std::ios::binary) << s;
    return px;
}

void PlayScreen::ask_sign() {
    if (sign_.art != shown_.art) sign_ = {}, sign_.art = shown_.art;
    if (sign_.known || sign_.asked) return;
    if (shown_.art.empty()) { sign_.known = true; return; }
    sign_.asked = true;
    a_.loader->post([this, alive = alive_, app = &a_, info = game_.info, art = shown_.art, view = shown_.unit, away = unit_pic_ ? unit_pic_->away : nullptr] {
        const auto px = name_of(app->pref + "faces/", info, art, view, away.get());
        app->finish([this, alive, px, art] {
            if (!*alive || sign_.art != art) return;
            sign_.known = true;
            sign_.px = px;
            a_.redraw();
            if (a_.dual()) a_.second_dirty = true;
        });
    });
}

bool PlayScreen::sign_tick(float dt) {
    if (!sign_.known) return false;
    if (!start_.open && !helper_beside()) { sign_.seen = 1; return false; }
    if (sign_.seen >= 1 || (!coming_ && wait_ <= kPatience)) return false; // together with what is on the other display
    sign_.seen = std::min(1.f, sign_.seen + dt / kCome);
    if (a_.dual()) a_.second_dirty = true;
    return true;
}

// The game is on the display for the first time.
void PlayScreen::first_shown() {
    a_.mark("game shown");
    if (model_) return;
    // The units show the time until a game is chosen, which newcomers cannot know
    const bool fingers = a_.handheld() && !a_.last_pad;
    if (!guided_) start_open(); // the controller may have come after the first picture
    if (!guided_ && note_time_ <= 0 && a_.starts < 3 && !guide_shown()) for (auto& h : hints()) if (h.text == "Game A" || h.key == "Game A") note("Press " + (fingers ? "Game A" : h.text.empty() ? h.key : h.key + " (" + h.text + ")") + " to start", 6);
}

// Takes what `l` needs into use, as shown_. False: something is not there yet, and on its way; then nothing has changed.
bool PlayScreen::take(const Look& l) {
    const Look was = shown_;
    shown_ = l;
    const std::string art = game_.art;
    game_.art = l.art;
    const auto back = [&] { shown_ = was; game_.art = art; return false; };
    const Need n = need();
    if (!base_ || !views_known_ || views_of_ != l.art) { if (!loading_) load(l, n); return back(); }
    const auto names = names_for(views_, l, n);
    const auto* s = n.screen ? pic(l.art, names.screen, true, 3000, l.own) : nullptr;
    const auto* u = n.unit ? pic(l.art, names.unit, false, l.layout.device ? l.quality : 3000, l.own) : nullptr;
    if ((n.screen && !s) || (n.unit && !u) || (s && u && game_.info->screen_count > 1 && (*u)->fits != names.screen)) { if (!loading_) load(l, n); return back(); }
    for (const auto* p : {s, u}) if (p && !(*p)->there) {
        if (!(*p)->view->upload_some(a_.r, v_ ? 5'000'000 : 20'000'000)) { a_.redraw(); return back(); }
        (*p)->view->follow(*base_);
        (*p)->there = true;
    }
    screen_pic_ = s ? *s : nullptr;
    unit_pic_ = u ? *u : nullptr;
    v_ = n.screen ? screen_pic_->view.get() : unit_pic_->view.get();
    unit_ = n.screen && unit_pic_ ? unit_pic_->view.get() : nullptr;
    return true;
}

// Brings what is shown up to date with what was chosen: all of it at once, or not yet.
void PlayScreen::follow_choice() {
    if (!error_.empty()) return;
    const Look l = look_now();
    const bool first = !v_;
    if (!first && l == shown_) return;
    const std::string tried = std::to_string(news_) + "/" + std::to_string(int(a_.w)) + "x" + std::to_string(int(a_.h));
    if (tried == tried_ && l == tried_for_ && (loading_ || making_)) return; // nothing new since
    const Look was = shown_;
    const auto was_art = game_.art;
    const auto s = screen_pic_, u = unit_pic_;
    auto* const v0 = v_;
    auto* const u0 = unit_;
    if (!take(l)) { if (first) shown_ = l; else { tried_ = tried; tried_for_ = l; } return; }
    const auto now = [&] { return std::make_tuple(chips_, piece_hits_, chips_on_, unit_on_, pad_menu_on_, pad_menu_, menu_spots_, half_box_, face_rest_, face_, around_, fade_, around_fade_); };
    const auto use = [&](const auto& k) { std::tie(chips_, piece_hits_, chips_on_, unit_on_, pad_menu_on_, pad_menu_, menu_spots_, half_box_, face_rest_, face_, around_, fade_, around_fade_) = k; };
    const auto keep = now();
    probe();
    if (first ? missing_between_ > 0 : missing_ > 0) { // the first time the game does not wait for the controller, unless its place depends on that
        use(keep);
        if (!first) { shown_ = was; game_.art = was_art; }
        screen_pic_ = s; unit_pic_ = u; v_ = v0; unit_ = u0;
        tried_ = std::to_string(news_) + tried.substr(tried.find('/')); tried_for_ = l;
        return;
    }
    if (!first) { // the new one comes over what there was
        const auto after = now();
        const auto s1 = screen_pic_, u1 = unit_pic_;
        auto* const v1 = v_;
        auto* const u2 = unit_;
        shown_ = was; game_.art = was_art; screen_pic_ = s; unit_pic_ = u; v_ = v0; unit_ = u0;
        use(keep);
        std::array<Texture, 2> old;
        for (int display = 0; display < (a_.dual() ? 2 : 1); display++) on_display(display, [&] {
            Texture t(SDL_CreateTexture(a_.r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, int(a_.w), int(a_.h)));
            if (!t) return;
            SDL_Texture* const before = SDL_GetRenderTarget(a_.r);
            SDL_SetRenderTarget(a_.r, t.get());
            in_game([&] { game_part(display); });
            SDL_SetRenderTarget(a_.r, before);
            SDL_SetTextureBlendMode(t.get(), SDL_BLENDMODE_BLEND);
            old[size_t(display)] = std::move(t);
        });
        shown_ = l; game_.art = l.art; screen_pic_ = s1; unit_pic_ = u1; v_ = v1; unit_ = u2;
        use(after);
        fade_ = around_fade_ = 1;
        for (size_t i = 0; i < 2; i++) before_[i] = std::move(old[i]);
        come_ = 0;
        coming_ = true;
    }
    if (!(was.art == l.art)) for (auto& k : versions_) k = {};
    tried_.clear();
    looks_++;
    // Both pictures stay as long as the game is open, for the way back
    for (size_t i = pics_.size(); i-- > 0;) {
        const auto& p = pics_[i];
        if (p == screen_pic_ || p == unit_pic_) continue;
        bool newer = p->art != l.art || p->own != l.own;
        for (size_t j = 0; j < pics_.size(); j++) newer |= j != i && pics_[j]->screen == p->screen && (j > i || pics_[j] == screen_pic_ || pics_[j] == unit_pic_);
        if (newer) { drop(p); pics_.erase(pics_.begin() + std::ptrdiff_t(i)); }
    }
    if (first) first_shown(); else release_all();
    touches_.clear();
    changed();
}

void PlayScreen::on_display(int display, const std::function<void()>& draw) {
    const float w = a_.w, h = a_.h, s = a_.s;
    const int was = a_.drawing;
    a_.drawing = display;
    if (display) { a_.w = float(a_.second.w); a_.h = float(a_.second.h); a_.s = a_.second.scale; }
    draw();
    a_.w = w; a_.h = h; a_.s = s;
    a_.drawing = was;
}

void PlayScreen::game_part(int display) {
    if (kind() >= 2) { if (!display) only_display(); }
    else if ((display == 1) == swapped()) game_display();
    else other_display();
}

int PlayScreen::probe() {
    missing_ = missing_between_ = 0;
    probing_ = true;
    if (Texture t(SDL_CreateTexture(a_.r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 64, 64)); t) {
        SDL_Texture* const before = SDL_GetRenderTarget(a_.r);
        SDL_SetRenderTarget(a_.r, t.get());
        for (int display = 0; display < (kind() < 2 ? 2 : 1); display++) on_display(display, [&] { game_part(display); });
        SDL_SetRenderTarget(a_.r, before);
    }
    probing_ = false;
    return missing_;
}

// Once the game is there, its surfaces for the other ways to hold a phone are made too, so that it has its buttons at once when it is turned.
// True: something was looked at, so the next picture has to be drawn.
bool PlayScreen::get_turned(float dt) {
    if (!a_.handheld() || a_.dual() || kind() < 2 || a_.turned.empty() || !v_ || !error_.empty() || !coming_ || come_ < 1 || fade_ < 1 || around_fade_ < 1 || loading_ || making_ || !(look_now() == shown_)) { turned_wait_ = 0; return false; }
    std::string now = std::to_string(looks_) + "/" + std::to_string(two_) + "/" + std::to_string(v_->data->view);
    for (auto& t : a_.turned) {
        now += " " + std::to_string(int(t.w)) + "x" + std::to_string(int(t.h));
        for (auto& c : t.cuts) for (float f : {c.x, c.y, c.w, c.h}) now += "," + std::to_string(int(std::lround(f)));
    }
    if (now == turned_for_ || (turned_wait_ += std::min(dt, .1f)) < .3f) return false; // not while it has more urgent things to do
    const auto kept = std::make_tuple(chips_, piece_hits_, chips_on_, unit_on_, pad_menu_on_, pad_menu_, menu_spots_, half_box_, face_rest_, face_, around_, fade_, around_fade_);
    const float w = a_.w, h = a_.h, ww = a_.window_w, wh = a_.window_h;
    const auto cuts = a_.cuts;
    bool all = true;
    for (auto& t : a_.turned) {
        a_.w = a_.window_w = t.w; a_.h = a_.window_h = t.h; a_.cuts = t.cuts;
        if (probe() > 0) { all = false; break; } // one at a time
    }
    a_.w = w; a_.h = h; a_.window_w = ww; a_.window_h = wh; a_.cuts = cuts;
    std::tie(chips_, piece_hits_, chips_on_, unit_on_, pad_menu_on_, pad_menu_, menu_spots_, half_box_, face_rest_, face_, around_, fade_, around_fade_) = kept;
    if (all) { turned_for_ = now; a_.mark("ready to be turned"); }
    return true;
}

// The game is drawn in quiet colours on black, or in those of the app; menus always in those of the app
void PlayScreen::in_game(const std::function<void()>& draw) {
    auto& g = *a_.g;
    const Palette keep = theme;
    if (a_.black) { theme = kDark; theme.back = {0, 0, 0}; theme.edge.a = 0; }
    const SDL_FRect all{0, 0, a_.w, a_.h};
    g.fill(all, error_.empty() && !v_ ? keep.back : theme.back); // before the game comes, still that of the menus
    if (v_) v_->edge = theme.edge;
    if (unit_) unit_->edge = theme.edge;
    if (error_.empty() && v_) {
        draw();
        if (come_ < 1) {
            const auto& old = before_[a_.drawing];
            float w = 0, h = 0;
            if (old && SDL_GetTextureSize(old.get(), &w, &h) && w == std::floor(a_.w) && h == std::floor(a_.h)) {
                SDL_SetTextureAlphaModFloat(old.get(), 1 - come_);
                SDL_RenderTexture(g.sdl(), old.get(), nullptr, &all);
            } else g.fill(all, {keep.back.r, keep.back.g, keep.back.b, uint8_t(255 * (1 - come_) + .5f)});
        }
    } else if (!error_.empty() || wait_ > kPatience) {
        if (error_.empty()) theme = keep;
        const auto lines = wrapped(g, !error_.empty() ? error_ : "Loading...", 20 * a_.s, std::min(a_.w - 32 * a_.s, 560 * a_.s));
        for (size_t i = 0; i < lines.size(); i++)
            g.text(lines[i], (a_.w - g.text_width(lines[i], 20 * a_.s)) / 2, a_.h / 2 + (float(i) - float(lines.size() - 1) / 2) * 27 * a_.s, 20 * a_.s, error_.empty() ? theme.soft : theme.alert);
    }
    theme = keep;
}

// The copy that belongs to the loader's thread has to go there.
void PlayScreen::drop(const std::shared_ptr<Pic>& p) {
    if (p->away) a_.loader->post([away = std::move(p->away)] {}); // it goes with the job
    p->away = nullptr;
}

// The system is short of memory: only what is on the display stays. The copies in memory are by far the most; made() reads one again when it needs it.
void PlayScreen::slim(bool pictures) {
    for (auto& p : pics_) if (p->there) drop(p);
    if (!pictures) return;
    for (size_t i = pics_.size(); i-- > 0;) if (pics_[i] != screen_pic_ && pics_[i] != unit_pic_) { drop(pics_[i]); pics_.erase(pics_.begin() + std::ptrdiff_t(i)); }
    for (auto it = made_.begin(); it != made_.end();) it = it->second->face && it->second->face != face_ && it->second->face != around_ ? made_.erase(it) : std::next(it);
}

// --- surfaces --------------------------------------------------------------------

// The surface for this wish, or null while it is being made.
std::shared_ptr<PlayScreen::Made> PlayScreen::made(Face::Want w, const std::string& what, const Lcds* between) {
    const auto& u = unit_pic_;
    const std::string key = u->name + "|" + std::to_string(u->screen) + std::to_string(u->quality) + (between && screen_pic_ ? "|" + screen_pic_->name : "") + "|" + what;
    const std::string mine = u->stamp + "\n" + key;
    if (const auto m = made_.find(key); m != made_.end() && m->second->stamp == u->stamp) { m->second->used = ++uses_; return m->second; }
    if (making_) return nullptr;
    making_ = true;
    struct Again { std::vector<gw::View> views; std::vector<GameView::Opening> openings; }; // for the copy, if it was dropped
    const auto again = u->away ? nullptr : std::make_shared<Again>(Again{views_, u->view->openings()});
    a_.loader->post([this, alive = alive_, app = &a_, info = game_.info, u, again, art = u->art, name = u->name, quality = u->quality, own = u->own, id = std::string(game_.info->id), away = u->away, stamp = u->stamp, key, w, lcds = between ? *between : Lcds{}, on_lcds = between != nullptr]() mutable {
        const std::string dir = app->pref + "faces/", file = file_of(dir, id, key);
        std::string was;
        auto m = read_made(file, stamp, was);
        if (was != key) m.reset();
        const bool kept = bool(m);
        if (!m) {
            m = std::make_shared<Made>();
            auto face = std::make_shared<Face>();
            auto& by = *app->away;
            if (!away) { away = copy_of(info, again->views, art, name, quality, own, nullptr, nullptr); away->openings(again->openings); }
            w.g = by.g();
            m->ok = face->plan(by.r(), *away, w, m->rest);
            if (m->ok || w.open) m->ok = face->paint(by.r(), *away, on_lcds ? lcds.in(m->rest) : w.holes);
            if (m->ok) {
                const std::string facts = face->facts();
                auto shown = std::make_shared<Face>(); // the same as from a file: nothing in it belongs to this thread
                const auto px = face->pixels();
                if ((m->ok = shown->from_facts(facts, px))) {
                    m->face = shown;
                    app->importer->post([dir, file, stamp, key, rest = m->rest, facts, px] { write_made(dir, file, stamp, key, rest, facts, *px); });
                }
            }
        }
        m->stamp = stamp;
        app->finish([this, alive, app, u, away = again ? away : nullptr, m, key, kept, open = w.open]() mutable {
            if (!*alive) { if (away) app->loader->post([away = std::move(away)] {}); return; }
            if (away && !u->away) u->away = std::move(away);
            making_ = false;
            news_++;
            a_.mark(open ? kept ? "surface read" : "surface made" : kept ? "controller read" : "controller made");
            m->used = ++uses_;
            made_[key] = m;
            while (made_.size() > 8) { // the one not used for the longest time
                auto old = made_.begin();
                for (auto i = made_.begin(); i != made_.end(); ++i) if (i->second->used < old->second->used) old = i;
                made_.erase(old);
            }
            changed();
        });
    });
    return nullptr;
}

} // namespace ui
