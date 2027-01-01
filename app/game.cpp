#include "game.h"
#include <fstream>
#include <atomic>
#include <future>
#include <thread>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ui {
// The name of a file, for messages. Android may give an address with the slashes written as %2F.
static std::string name_of(const std::string& path) {
    size_t at = 0;
    for (const char* s : {"/", "\\", "%2F", "%2f", "%3A", "%3a"}) if (const auto i = path.rfind(s); i != std::string::npos) at = std::max(at, i + std::strlen(s));
    return path.substr(at);
}

namespace {
#include "hotspots.inc"
#include "shells.inc"
}

// Whether a list as in hotspots.inc names this game; an empty one is for all.
bool named(const char* games, const char* id) {
    const std::string all = " " + std::string(games) + " ";
    return !*games || all.find(" " + std::string(std::strncmp(id, "gnw_", 4) ? id : id + 4) + " ") != std::string::npos;
}

bool is_screen_view(const gw::View& v) {
    if (v.name.rfind("Background Only", 0) == 0 || v.name.rfind("Backgrounds Only", 0) == 0) return true; // as the usual packs name them
    return std::none_of(v.items.begin(), v.items.end(), [](const gw::LayoutItem& i) { return !i.image.empty(); }); // the plain LCD
}

namespace {
struct Words { std::string rest; bool backdrop = false, less = false; }; // less: without shadow, reflection or the frame, which is cut off anyway
Words words_of(std::string n) {
    Words w;
    for (auto& c : n) if (c >= 'A' && c <= 'Z') c += 32;
    const auto cut = [&](const char* what) { const auto at = n.find(what); if (at == std::string::npos) return false; n.replace(at, std::strlen(what), " "); return true; };
    w.less = cut("no shadow") | cut("no reflection") | cut("no frame");
    w.backdrop = cut("unit and backdrop") || cut("full unit") || cut("and backdrop");
    for (const char* what : {"unit only", "backgrounds only", "background only", "background scan", "unit"}) if (cut(what)) break;
    const bool near = cut("partial zoom") || cut("zoomed");
    // what is left, without the signs between
    std::string part;
    const auto end = [&] {
        while (!part.empty() && (part.back() == ' ' || part.back() == '-')) part.pop_back();
        if (!part.empty()) w.rest += (w.rest.empty() ? "" : ", ") + part;
        part.clear();
    };
    for (char c : n) {
        if (c == '(' || c == ')' || (c == '-' && (part.empty() || part.back() == ' '))) end();
        else if (c != ' ' || (!part.empty() && part.back() != ' ')) part += c;
    }
    end();
    if (const auto at = w.rest.find(", fan art"); at != std::string::npos) w.rest.erase(at); // what it changes says more
    if (near) w.rest += w.rest.empty() ? "close-up" : " close-up";
    return w;
}

// A view as it is drawn, very small, with nothing on the LCD or with all of it lit, which shows the colours over it.
constexpr int kPw = 96, kPh = 64;
std::vector<float> print_of(const GameData& d, bool screen, bool lit) {
    const auto& v = d.views[size_t(d.view)];
    gw::RectF b = v.bounds;
    if (screen) { // that is all of it that is shown
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (auto& it : v.items) if (it.screen >= 0) { x0 = std::min(x0, it.bounds.x); y0 = std::min(y0, it.bounds.y); x1 = std::max(x1, it.bounds.x + it.bounds.w); y1 = std::max(y1, it.bounds.y + it.bounds.h); }
        b = {x0, y0, x1 - x0, y1 - y0};
    }
    constexpr int n = 3;
    std::vector<float> out(size_t(kPw * kPh * 3), 0);
    const float k = std::max(b.w / kPw, b.h / kPh), left = b.x + b.w / 2 - k * kPw / 2, top = b.y + b.h / 2 - k * kPh / 2;
    for (int py = 0; py < kPh * n; py++) for (int px = 0; px < kPw * n; px++) {
        const float x = left + (px + .5f) * k / n, y = top + (py + .5f) * k / n;
        if (x < b.x || y < b.y || x >= b.x + b.w || y >= b.y + b.h) continue;
        float c[3] = {0, 0, 0};
        for (auto& it : v.items) {
            float u = (x - it.bounds.x) / it.bounds.w, w = (y - it.bounds.y) / it.bounds.h;
            if ((it.screen >= 0 && !lit) || it.port >= 0 || u < 0 || w < 0 || u >= 1 || w >= 1) continue;
            float s[4] = {it.color[0], it.color[1], it.color[2], it.color[3]};
            if (it.screen >= 0) { for (float& x : c) x = .85f; continue; }
            if (!it.image.empty()) {
                const auto f = d.images.find(it.image);
                if (f == d.images.end()) continue;
                const auto& m = f->second;
                if (it.flip_x) u = 1 - u;
                if (it.flip_y) w = 1 - w;
                const int ix = int(u * m.full_w) - m.x, iy = int(w * m.full_h) - m.y;
                if (ix < 0 || iy < 0 || ix >= m.w || iy >= m.h) continue;
                const uint8_t* p = m.rgba.data() + (size_t(iy) * m.w + ix) * 4;
                for (int i = 0; i < 4; i++) s[i] *= p[i] / 255.f;
            }
            for (int i = 0; i < 3; i++) switch (it.blend) {
            case gw::Blend::None: c[i] = s[i]; break;
            case gw::Blend::Multiply: c[i] *= s[i]; break;
            case gw::Blend::Add: c[i] = std::min(1.f, c[i] + s[i] * s[3]); break;
            default: c[i] = c[i] * (1 - s[3]) + s[i] * s[3];
            }
        }
        for (int i = 0; i < 3; i++) out[size_t((py / n * kPw + px / n) * 3 + i)] += c[i] / (n * n);
    }
    return out;
}

float difference(const std::vector<float>& a, const std::vector<float>& b) { // the part of the picture that anyone would call another one
    int n = 0;
    for (size_t i = 0; i < a.size(); i += 3) n += std::max({std::abs(a[i] - b[i]), std::abs(a[i + 1] - b[i + 1]), std::abs(a[i + 2] - b[i + 2])}) > .12f;
    return float(n) / (kPw * kPh);
}
}

std::string version_name(const std::string& view) {
    const auto w = words_of(view);
    std::string n = w.rest;
    if (n.empty()) return w.backdrop ? "With backdrop" : "Standard";
    if (n[0] >= 'a' && n[0] <= 'z') n[0] -= 32;
    return n + (w.backdrop ? ", with backdrop" : "");
}

std::string unit_view_for(const std::vector<gw::View>& views, const std::string& screen, const std::string& chosen) {
    const auto on_screen = words_of(screen), wish = words_of(chosen);
    const auto rest = [](Words w) { // without what only says how near it is
        for (const char* what : {" close-up", "close-up"}) if (const auto at = w.rest.find(what); at != std::string::npos) w.rest.erase(at);
        return w.rest;
    };
    bool prints = false; // the version chosen for the unit is one of its print, which the LCD's own choice decides here
    for (auto& v : views) prints |= is_screen_view(v) && words_of(v.name).rest == rest(wish);
    const std::string want = !on_screen.rest.empty() ? on_screen.rest : prints ? "" : rest(wish);
    std::string best;
    int most = 0;
    for (auto& v : views) {
        if (is_screen_view(v) || std::none_of(v.items.begin(), v.items.end(), [](auto& i) { return i.screen >= 0; })) continue;
        const auto w = words_of(v.name);
        if (w.backdrop || rest(w) != w.rest) continue;
        const int fits = (w.rest == want ? 4 : w.rest.empty() ? 2 : 0) + (w.less == on_screen.less);
        if (fits > most && fits >= 2) { most = fits; best = v.name; }
    }
    return best.empty() ? chosen : best;
}

std::vector<Version> versions_of(const GameData& d, bool screen, const std::string& art_zip, std::string* report) {
    std::vector<Version> r;
    for (size_t i = 0; i < d.views.size(); i++) {
        const auto& v = d.views[i];
        if (is_screen_view(v) != screen || std::none_of(v.items.begin(), v.items.end(), [](auto& it) { return it.screen >= 0; }) || std::none_of(v.items.begin(), v.items.end(), [](auto& it) { return !it.image.empty(); })) continue; // a closed lid, the plain LCD
        const Version x{int(i), version_name(v.name)};
        const auto same = std::find_if(r.begin(), r.end(), [&](auto& o) { return o.name == x.name; });
        if (same == r.end()) r.push_back(x);
        else if (words_of(d.views[size_t(same->view)].name).less && !words_of(v.name).less) same->view = x.view;
    }
    if (!screen) r.erase(std::remove_if(r.begin(), r.end(), [&](auto& x) { // a scan of what is behind the LCD
        if (x.name == "Standard" || x.name == "With backdrop") return false;
        const auto& v = d.views[size_t(x.view)];
        float area = 0;
        for (auto& it : v.items) if (it.screen >= 0) area += it.bounds.w * it.bounds.h;
        return area > v.bounds.w * v.bounds.h * .6f;
    }), r.end());
    // Other colours without a backdrop, where there is such a view
    constexpr const char* with = ", with backdrop";
    for (size_t i = r.size(); i-- > 0;) if (const auto at = r[i].name.find(with); at != std::string::npos) {
        const std::string plain = r[i].name.substr(0, at);
        if (std::any_of(r.begin(), r.end(), [&](auto& o) { return o.name == plain; })) r.erase(r.begin() + long(i)); else r[i].name = plain;
    }
    // The backdrop is only a sheet behind the same device, which makes it smaller
    if (std::any_of(r.begin(), r.end(), [](auto& o) { return o.name == "Standard"; })) r.erase(std::remove_if(r.begin(), r.end(), [](auto& o) { return o.name == "With backdrop"; }), r.end());
    const auto rank = [](const Version& v) { return v.name != "Standard"; };
    std::stable_sort(r.begin(), r.end(), [&](auto& a, auto& b) { return rank(a) < rank(b); });
    if (r.size() < 2) return r;
    GameData one;
    one.info = d.info;
    one.views = d.views;
    std::vector<std::vector<float>> prints;
    std::vector<Version> out;
    for (auto& x : r) {
        one.view = x.view;
        load_view_images(one, art_zip, 500);
        auto p = print_of(one, screen, false);
        const auto on = print_of(one, screen, true);
        p.insert(p.end(), on.begin(), on.end());
        float least = 1;
        for (auto& o : prints) least = std::min(least, difference(o, p));
        const bool other = least > .003f;
        if (report) *report += " [" + x.name + (prints.empty() ? "" : " " + std::to_string(int(least * 1000))) + (other ? "" : " SAME") + "]";
        if (other) { prints.push_back(p); out.push_back(x); }
    }
    return out;
}

void load_view_images(GameData& d, const std::string& art_zip, int quality, const std::atomic<bool>* stop) {
    d.images.clear();
    if (d.view < 0 || d.view >= int(d.views.size())) return;
    struct One { std::string name; gw::Image img; bool ok = false; };
    std::vector<One> all;
    for (auto& it : d.views[d.view].items) if (!it.image.empty() && std::none_of(all.begin(), all.end(), [&](const One& o) { return o.name == it.image; })) all.push_back({it.image, {}, false});
    if (all.empty()) return;
    // Decoding takes most of the time a game needs to open: a few at once
    std::atomic<size_t> next{0};
    const auto work = [&] {
        const auto zip = gw::Zip::open(art_zip);
        for (size_t i; (i = next++) < all.size() && !(stop && *stop);) {
            const auto file = zip ? zip->read(all[i].name) : std::nullopt;
            all[i].ok = file && gw::decode_image(*file, all[i].img, quality);
            if (all[i].ok && !d.own_labels) translate_labels(*d.info, all[i].name, all[i].img);
        }
    };
    std::vector<std::future<void>> more;
    for (size_t i = 1; i < std::min<size_t>(all.size(), std::clamp(std::thread::hardware_concurrency(), 1u, 3u)); i++) more.push_back(std::async(std::launch::async, work));
    work();
    for (auto& m : more) m.get();
    if (stop && *stop) return;
    for (auto& o : all) {
        if (o.ok) d.images[o.name] = std::move(o.img);
        else if (d.warning.empty()) d.warning = "Artwork file " + o.name + " in " + name_of(art_zip) + " could not be read";
    }
}

void load_views(GameData& d, const std::string& art_zip) {
    const auto& g = *d.info;
    d.views.clear();
    if (!art_zip.empty()) {
        if (auto art = gw::Zip::open(art_zip)) {
            std::string err;
            d.views = gw::read_pack(*art, err);
            if (d.views.empty()) d.warning = "Artwork " + name_of(art_zip) + " not used: " + err;
        } else d.warning = "Artwork " + name_of(art_zip) + " could not be opened";
    }
    // drop items for screens that do not exist
    for (auto& v : d.views)
        v.items.erase(std::remove_if(v.items.begin(), v.items.end(), [&](const gw::LayoutItem& i) { return i.screen >= g.screen_count; }), v.items.end());
    // The pack for Squish has Game A and Game B the wrong way round: its first picture is of the upper button, Game A, but shown for the other one
    if (std::string(g.id) == "gnw_squish") for (auto& v : d.views) {
        const auto is = [&](const gw::LayoutItem& i, const char* n, int mask) { return i.port == 1 && i.mask == mask && i.image.find(n) != std::string::npos; };
        if (std::none_of(v.items.begin(), v.items.end(), [&](const auto& i) { return is(i, "Grey-Flat-1", 4); })) continue; // a pack that has it right
        for (auto& i : v.items) if (is(i, "Grey-Flat-1", 4)) i.mask = 2; else if (is(i, "Grey-Flat-2", 2)) i.mask = 4;
    }
    d.views.push_back(gw::plain_view(g));
}

int pick_view(const std::vector<gw::View>& views, const std::string& name, bool screen_only) {
    const std::vector<gw::View> pack(views.begin(), views.end() - 1); // the last one is the plain LCD
    int r = gw::default_view(pack);
    if (screen_only) for (size_t i = pack.size(); i-- > 0;) if (is_screen_view(pack[i])) r = int(i); // the first one
    for (size_t i = 0; i < views.size(); i++) if (views[i].name == name) r = int(i);
    return std::clamp(r, 0, int(views.size()) - 1);
}

void load_art(GameData& d, const std::string& art_zip, const std::string& view_name, int quality, bool screen_only, bool still) {
    load_views(d, art_zip);
    d.view = pick_view(d.views, view_name, screen_only);
    if (still) { auto& all = d.views[size_t(d.view)].items; all.erase(std::remove_if(all.begin(), all.end(), [](const gw::LayoutItem& i) { return i.port >= 0; }), all.end()); }
    load_view_images(d, art_zip, quality);
}

std::unique_ptr<GameData> load_rom(const gw::GameInfo& g, const std::string& rom_zip, const std::atomic<bool>* stop) {
    auto d = std::make_unique<GameData>();
    d->info = &g;
    const std::string file = name_of(rom_zip);
    auto zip = gw::Zip::open(rom_zip);
    if (!zip) { d->error = file + " could not be opened"; return d; }
    auto rs = gw::load_romset(g, *zip, d->error, file);
    if (!rs) return d;
    d->rom_note = rs->warning;
    d->rom_older = rs->older;
    d->machine = std::make_unique<gw::Machine>(g);
    if (!d->machine->load(rs->rom, rs->melody)) { d->error = std::string(g.rom) + " in " + file + " is the wrong size"; return d; }
    d->twin = std::make_unique<gw::Machine>(g);
    d->twin->load(rs->rom, rs->melody);
    d->trial = std::make_unique<gw::Machine>(g);
    d->trial->load(rs->rom, rs->melody);
    for (int i = 0; i < g.screen_count; i++) {
        if (stop && *stop) { d->error = "stopped"; return d; }
        // two-screen games are half size in MAME; draw them at full detail
        const int k = g.screens[i].h < 800 && g.screen_count > 1 ? 2 : 1;
        d->panels.push_back(gw::LcdPanel::build(rs->svgs[i], g.screens[i].w * k, g.screens[i].h * k));
        if (!d->panels.back() || !d->panels.back()->segment_count()) { d->error = std::string(g.screens[i].svg) + " in " + file + " could not be read"; return d; }
    }
    return d;
}

std::unique_ptr<GameData> load_game(const gw::GameInfo& g, const std::string& rom_zip, const std::string& art_zip, const std::string& view_name, int quality, bool screen_only, bool still, bool own_labels) {
    auto d = load_rom(g, rom_zip);
    d->own_labels = own_labels;
    if (d->error.empty()) load_art(*d, art_zip, view_name, quality, screen_only, still);
    return d;
}

void GameView::upload(SDL_Renderer* r) {
    if (!data->images.empty()) tex_.clear(); // otherwise they are here already
    for (auto& [name, img] : data->images) {
        Tex t{Texture(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, img.w, img.h)), img.full_w, img.full_h, img.x, img.y, img.w, img.h};
        if (!t.t) continue;
        SDL_UpdateTexture(t.t.get(), nullptr, img.rgba.data(), img.w * 4);
        SDL_SetTextureScaleMode(t.t.get(), SDL_SCALEMODE_LINEAR);
        tex_[name] = std::move(t);
    }
    if (screens_.empty())
        for (auto& p : data->panels) {
            screens_.emplace_back(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, p->width(), p->height()));
            SDL_UpdateTexture(screens_.back().get(), nullptr, p->pixels(), p->width() * 4);
            SDL_SetTextureScaleMode(screens_.back().get(), SDL_SCALEMODE_LINEAR);
        }
    if (!data->images.empty()) { trim_pressed(r); make_shades(r); }
    data->images.clear(); // the GPU has them now
}

void GameView::work() {
    kept_ = std::make_shared<Images>(std::move(data->images));
    data->images.clear();
    for (auto& [name, img] : *kept_) tex_[name] = Tex{{}, img.full_w, img.full_h, img.x, img.y, img.w, img.h};
    trim_pressed(nullptr);
    make_shades(nullptr);
    measure(nullptr);
    if (!is_screen_view(data->views[size_t(data->view)])) for (int i = 0; i < int(openings_.size()); i++) middle(nullptr, i);
    make_edge(nullptr);
    find_body();
}

// The first and the last row and column with something of the unit itself, round ends and feet too: a shadow is not opaque.
void GameView::find_body() {
    body_ = {};
    if (data->info->screen_count > 1 || is_screen_view(data->views[size_t(data->view)])) return;
    const auto b = bounds();
    const float k = 1600 / std::max(b.w, b.h);
    const int w = std::max(1, int(b.w * k)), h = std::max(1, int(b.h * k));
    const auto px = compose(b, w, h, false, true);
    std::vector<int> rows(size_t(h), 0), columns(size_t(w), 0);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (px[(size_t(y) * w + x) * 4 + 3] >= 250) { rows[size_t(y)]++; columns[size_t(x)]++; }
    const auto ends = [](const std::vector<int>& n) {
        const int most = *std::max_element(n.begin(), n.end());
        int a = 0, z = int(n.size());
        while (a < z && n[size_t(a)] * 40 < most) a++;
        while (z > a && n[size_t(z - 1)] * 40 < most) z--;
        return std::make_pair(a, z);
    };
    const auto [top, bottom] = ends(rows);
    const auto [left, right] = ends(columns);
    if (bottom - top < h / 2 || right - left < w / 2) return; // no such picture
    const float s = std::min(w / b.w, h / b.h), ox = (w - b.w * s) / 2, oy = (h - b.h * s) / 2;
    body_ = {b.x + (left - ox) / s, b.y + (top - oy) / s, (right - left) / s, (bottom - top) / s};
}

std::unique_ptr<GameView> GameView::handed() {
    auto d = std::make_unique<GameData>();
    d->info = data->info;
    d->views = data->views;
    d->view = data->view;
    auto v = std::make_unique<GameView>(std::move(d));
    v->kept_ = kept_;
    v->shade_px_ = std::move(shade_px_);
    v->halo_px_ = std::move(halo_px_);
    v->alike_ = alike_;
    v->openings_ = openings_;
    v->body_ = body_;
    return v;
}

bool GameView::upload_some(SDL_Renderer* r, uint64_t ns) {
    const uint64_t start = SDL_GetTicksNS();
    for (auto it = std::next(kept_->begin(), std::ptrdiff_t(copied_)); it != kept_->end(); ++it) {
        const auto& img = it->second;
        Tex t{Texture(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, img.w, img.h)), img.full_w, img.full_h, img.x, img.y, img.w, img.h};
        if (t.t) {
            SDL_UpdateTexture(t.t.get(), nullptr, img.rgba.data(), img.w * 4);
            SDL_SetTextureScaleMode(t.t.get(), SDL_SCALEMODE_LINEAR);
            tex_[it->first] = std::move(t);
        }
        copied_++;
        if (SDL_GetTicksNS() - start > ns) return false;
    }
    for (auto& [input, f] : shade_px_) shades_[input] = texture_of(r, f, SDL_BLENDMODE_BLEND);
    shade_px_.clear();
    if (!halo_px_.f.px.empty()) halo_ = Halo::from(r, halo_px_);
    halo_px_ = {};
    kept_.reset();
    return true;
}

// Only the pixels asked for, each between its four neighbours in the picture, as the graphics chip does it.
std::vector<uint8_t> GameView::compose(const gw::RectF& b, int w, int h, bool fill, bool see_through) const {
    const auto& v = data->views[size_t(data->view)];
    const float k = fill ? std::max(w / b.w, h / b.h) : std::min(w / b.w, h / b.h), ox = (w - b.w * k) / 2 - b.x * k, oy = (h - b.h * k) / 2 - b.y * k;
    std::vector<float> px(size_t(w) * size_t(h) * 4, 0.f);
    if (!see_through) for (size_t i = 3; i < px.size(); i += 4) px[i] = 1;
    // What draw() clips to
    const int cx0 = fill ? 0 : std::max(0, int(std::floor(ox + b.x * k))), cy0 = fill ? 0 : std::max(0, int(std::floor(oy + b.y * k)));
    const int cx1 = fill ? w : std::min(w, int(std::floor(ox + b.x * k)) + int(std::ceil(b.w * k)) + 1), cy1 = fill ? h : std::min(h, int(std::floor(oy + b.y * k)) + int(std::ceil(b.h * k)) + 1);
    const auto blend = [&](float* d, const float* c, gw::Blend mode) {
        const float a = c[3];
        switch (mode) {
        case gw::Blend::None: for (int i = 0; i < 4; i++) d[i] = c[i]; break;
        case gw::Blend::Multiply: for (int i = 0; i < 3; i++) d[i] *= c[i]; break;
        case gw::Blend::Add: for (int i = 0; i < 3; i++) d[i] = std::min(1.f, d[i] + c[i] * a); break;
        default: for (int i = 0; i < 3; i++) d[i] = c[i] * a + d[i] * (1 - a); d[3] = a + d[3] * (1 - a);
        }
    };
    const auto spans = [&](float x, float y, float bw, float bh, int& x0, int& y0, int& x1, int& y1) { // pixels whose middle is inside
        x0 = std::max(cx0, int(std::ceil(x - .5f))); y0 = std::max(cy0, int(std::ceil(y - .5f)));
        x1 = std::min(cx1, int(std::ceil(x + bw - .5f))); y1 = std::min(cy1, int(std::ceil(y + bh - .5f)));
        return x1 > x0 && y1 > y0;
    };
    const auto flat = [&](float x, float y, float bw, float bh, const float* c, gw::Blend mode) {
        int x0, y0, x1, y1;
        if (spans(x, y, bw, bh, x0, y0, x1, y1)) for (int q = y0; q < y1; q++) for (int p = x0; p < x1; p++) blend(&px[(size_t(q) * size_t(w) + size_t(p)) * 4], c, mode);
    };
    bool pictures = false;
    for (auto& it : v.items) pictures |= !it.image.empty();
    const float black[4] = {0, 0, 0, 1};
    for (auto& it : v.items) if (it.screen >= 0 && pictures) {
        const float m = std::max(it.bounds.w, it.bounds.h) * .02f;
        flat(ox + (it.bounds.x - m) * k, oy + (it.bounds.y - m) * k, (it.bounds.w + 2 * m) * k, (it.bounds.h + 2 * m) * k, black, gw::Blend::None);
    }
    for (auto& it : v.items) {
        if (it.port >= 0 && forced_ != &it) continue; // nothing is pressed
        float X = ox + it.bounds.x * k, Y = oy + it.bounds.y * k, W = it.bounds.w * k, H = it.bounds.h * k;
        const gw::Image* img = nullptr;
        if (it.screen < 0 && !it.image.empty()) {
            const auto f = kept_->find(it.image);
            if (f == kept_->end()) continue;
            img = &f->second;
            const int cx = it.flip_x ? img->full_w - img->x - img->w : img->x, cy = it.flip_y ? img->full_h - img->y - img->h : img->y;
            X += W * cx / img->full_w; Y += H * cy / img->full_h;
            W = W * img->w / img->full_w; H = H * img->h / img->full_h;
        }
        if (!img) { flat(X, Y, W, H, it.color, it.blend); continue; } // an LCD is a plain light area
        int x0, y0, x1, y1;
        if (img->w < 1 || img->h < 1 || !spans(X, Y, W, H, x0, y0, x1, y1)) continue;
        struct Step { size_t a, b; float t; };
        const auto step = [](float at, int n) { const float f = std::clamp(at, 0.f, float(n - 1)); const int i = std::min(int(f), n - 1); return Step{size_t(i), size_t(std::min(i + 1, n - 1)), f - float(i)}; };
        std::vector<Step> across;
        for (int p = x0; p < x1; p++) { const float u = (p + .5f - X) / W; across.push_back(step((it.flip_x ? 1 - u : u) * img->w - .5f, img->w)); }
        for (int q = y0; q < y1; q++) {
            const float t = (q + .5f - Y) / H;
            const Step d = step((it.flip_y ? 1 - t : t) * img->h - .5f, img->h);
            const uint8_t *r0 = &img->rgba[d.a * size_t(img->w) * 4], *r1 = &img->rgba[d.b * size_t(img->w) * 4];
            float* to = &px[(size_t(q) * size_t(w) + size_t(x0)) * 4];
            for (auto& s : across) {
                float c[4];
                for (size_t i = 0; i < 4; i++) {
                    const float a = r0[s.a * 4 + i] + (r0[s.b * 4 + i] - r0[s.a * 4 + i]) * s.t, z = r1[s.a * 4 + i] + (r1[s.b * 4 + i] - r1[s.a * 4 + i]) * s.t;
                    c[i] = (a + (z - a) * d.t) / 255 * it.color[i];
                }
                blend(to, c, it.blend);
                to += 4;
            }
        }
    }
    std::vector<uint8_t> out(px.size());
    for (size_t i = 0; i < px.size(); i++) out[i] = uint8_t(std::clamp(px[i], 0.f, 1.f) * 255 + .5f);
    return out;
}

// The packs cut these pictures out as large diamonds, with some of the surface and of the names next to the button. That fits the
// unit they were made for only. What differs between the unit with and without one is the button itself: only that stays.
void GameView::trim_pressed(SDL_Renderer* r) {
    alike_.clear();
    std::map<std::string, std::vector<float>> masks;
    for (auto& it : data->views[data->view].items) {
        auto& images = kept_ ? *kept_ : data->images;
        const auto img = images.find(it.image);
        const auto f = tex_.find(it.image);
        if (it.port < 0 || it.screen >= 0 || it.image.empty() || it.blend != gw::Blend::Alpha || img == images.end() || f == tex_.end()) continue;
        const Tex& x = f->second;
        const int w = x.w, h = x.h, cx = it.flip_x ? x.fw - x.x - x.w : x.x, cy = it.flip_y ? x.fh - x.y - x.h : x.y;
        const gw::RectF at{it.bounds.x + it.bounds.w * cx / x.fw, it.bounds.y + it.bounds.h * cy / x.fh, it.bounds.w * x.w / x.fw, it.bounds.h * x.h / x.fh};
        const auto up = read(r, at, w, h);
        forced_ = &it;
        const auto down = read(r, at, w, h);
        forced_ = nullptr;
        if (up.empty() || down.empty()) continue;
        const size_t n = size_t(w) * h;
        std::vector<char> in(n, 0); // over 3x3, so that single pixels do not count
        size_t count = 0;
        for (int y = 1; y + 1 < h; y++) for (int a = 1; a + 1 < w; a++) {
            int most = 0;
            for (int c = 0; c < 3; c++) {
                int sum = 0;
                for (int b = -1; b <= 1; b++) for (int e = -1; e <= 1; e++) { const size_t q = (size_t(y + b) * w + a + e) * 4 + c; sum += std::abs(up[q] - down[q]); }
                most = std::max(most, sum / 9);
            }
            if (most > 9) { in[size_t(y) * w + a] = 1; count++; }
        }
        auto& mask = masks[it.image];
        if (mask.empty()) mask.assign(n, 0);
        if (count) { // the largest piece, and others that are not just specks
            std::vector<int> id(n, 0);
            std::vector<size_t> sizes{0}, todo;
            for (size_t i = 0; i < n; i++) {
                if (!in[i] || id[i]) continue;
                sizes.push_back(0);
                id[i] = int(sizes.size()) - 1;
                todo.push_back(i);
                while (!todo.empty()) { // nothing is at the very edge, so all neighbours exist
                    const size_t j = todo.back();
                    todo.pop_back();
                    sizes.back()++;
                    for (const size_t q : {j - 1, j + 1, j - w, j + w}) if (in[q] && !id[q]) { id[q] = id[i]; todo.push_back(q); }
                }
            }
            const size_t most = *std::max_element(sizes.begin(), sizes.end());
            for (size_t i = 0; i < n; i++) if (in[i] && sizes[size_t(id[i])] * 12 < most) in[i] = 0;
        }
        if (count < n / 200) { alike_.insert(it.image); continue; }
        // Its rim and its face may hardly differ in places, so take the outline around all that does. What this adds beside the
        // button is alike in both pictures.
        std::vector<std::pair<int, int>> ends; // by rows, the leftmost and rightmost
        for (int y = 0; y < h; y++) {
            const auto line = in.begin() + std::ptrdiff_t(size_t(y) * w);
            int l = 0, e = w - 1;
            while (l < w && !line[l]) l++;
            if (l == w) continue;
            while (!line[e]) e--;
            ends.push_back({l, y}); ends.push_back({e, y});
        }
        const auto turn = [](const std::pair<int, int>& o, const std::pair<int, int>& p, const std::pair<int, int>& q) { return (p.first - o.first) * (q.second - o.second) - (p.second - o.second) * (q.first - o.first); };
        std::vector<int> from(size_t(h), w), to(size_t(h), -1);
        for (const int side : {1, -1}) { // the left and the right half of the outline, from top to bottom
            std::vector<std::pair<int, int>> chain;
            for (size_t i = side > 0 ? 0 : 1; i < ends.size(); i += 2) {
                while (chain.size() > 1 && turn(chain[chain.size() - 2], chain.back(), ends[i]) * side >= 0) chain.pop_back();
                chain.push_back(ends[i]);
            }
            for (size_t i = 0; i + 1 < chain.size(); i++) for (int y = chain[i].second; y <= chain[i + 1].second; y++) {
                const float x = chain[i].first + float(chain[i + 1].first - chain[i].first) * float(y - chain[i].second) / float(chain[i + 1].second - chain[i].second);
                if (side > 0) from[size_t(y)] = std::min(from[size_t(y)], int(std::floor(x))); else to[size_t(y)] = std::max(to[size_t(y)], int(std::ceil(x)));
            }
        }
        for (int y = 0; y < h; y++) for (int e = from[size_t(y)]; e <= std::min(w - 1, to[size_t(y)]); e++) in[size_t(y) * w + e] = 1;
        // and all that is inside of it
        std::vector<char> out(n, 0);
        std::vector<size_t> todo;
        const auto visit = [&](size_t i) { if (!out[i] && !in[i]) { out[i] = 1; todo.push_back(i); } };
        for (int a = 0; a < w; a++) { visit(size_t(a)); visit(n - 1 - size_t(a)); }
        for (int y = 0; y < h; y++) { visit(size_t(y) * w); visit(size_t(y) * w + w - 1); }
        while (!todo.empty()) {
            const size_t j = todo.back();
            todo.pop_back();
            const int a = int(j % size_t(w)), y = int(j / size_t(w));
            if (a > 0) visit(j - 1);
            if (a + 1 < w) visit(j + 1);
            if (y > 0) visit(j - w);
            if (y + 1 < h) visit(j + w);
        }
        for (int y = 0; y < h; y++) for (int a = 0; a < w; a++) { // a soft edge of two pixels
            float near = 9;
            for (int b = std::max(0, y - 3); b <= std::min(h - 1, y + 3); b++) for (int e = std::max(0, a - 3); e <= std::min(w - 1, a + 3); e++) if (!out[size_t(b) * w + e]) near = std::min(near, std::hypot(float(b - y), float(e - a)));
            const size_t q = it.flip_y ? size_t(h - 1 - y) * w : size_t(y) * w;
            float& m = mask[q + size_t(it.flip_x ? w - 1 - a : a)];
            m = std::max(m, std::clamp((3 - near) / 2, 0.f, 1.f));
        }
        alike_.erase(it.image);
    }
    for (auto& [name, mask] : masks) {
        auto& img = (kept_ ? *kept_ : data->images)[name];
        for (size_t i = 0; i < mask.size(); i++) img.rgba[i * 4 + 3] = uint8_t(img.rgba[i * 4 + 3] * mask[i] + .5f);
        if (auto* t = tex_[name].t.get()) SDL_UpdateTexture(t, nullptr, img.rgba.data(), img.w * 4);
        if (SDL_getenv("GW_ALIKE") && alike_.count(name)) SDL_Log("alike %s %s", data->info->id, name.c_str());
    }
}

// For the others the shape is found by its colour, in the box that kPressed gives. Arms of a cross and halves of a rocker fade towards
// the middle, as if they went down on that side.
void GameView::make_shades(SDL_Renderer* r) {
    shades_.clear();
    const gw::RectF* unit = unit_box();
    for (auto& s : places()) {
        if (!s.printed || shades_.count(s.input) || shade_px_.count(s.input) || s.shade.w <= 0 || s.shade.h <= 0) continue;
        const float k = std::max(.05f, unit ? detail({s.shade.x, s.shade.y, s.shade.w, s.shade.h}) : 1);
        const int w = std::clamp(int(s.shade.w * k), 12, 400), h = std::clamp(int(s.shade.h * k), 12, 400);
        const auto px = read(r, {s.shade.x, s.shade.y, s.shade.w, s.shade.h}, w, h);
        if (px.empty()) continue;
        const size_t n = size_t(w) * h;
        int usual[3];
        for (size_t c = 0; c < 3; c++) {
            std::vector<uint8_t> v;
            for (int y = h / 4; y < h * 3 / 4; y++) for (int x = w / 4; x < w * 3 / 4; x++) v.push_back(px[(size_t(y) * w + x) * 4 + c]);
            std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
            usual[c] = v[v.size() / 2];
        }
        std::vector<char> out(n, 0);
        std::vector<size_t> todo;
        const auto other = [&](size_t i) { // not of the button
            int d = 0;
            for (size_t c = 0; c < 3; c++) d = std::max(d, std::abs(px[i * 4 + c] - usual[c]));
            return s.line ? d < 60 : d > 62;
        };
        const auto visit = [&](size_t i) { if (!out[i] && other(i)) { out[i] = 1; todo.push_back(i); } };
        for (int a = 0; a < w; a++) { visit(size_t(a)); visit(n - 1 - size_t(a)); }
        for (int y = 0; y < h; y++) { visit(size_t(y) * w); visit(size_t(y) * w + w - 1); }
        size_t gone = 0;
        while (!todo.empty()) {
            const size_t j = todo.back();
            todo.pop_back();
            gone++;
            const int a = int(j % size_t(w)), y = int(j / size_t(w));
            if (a > 0) visit(j - 1);
            if (a + 1 < w) visit(j + 1);
            if (y > 0) visit(j - w);
            if (y + 1 < h) visit(j + w);
        }
        const bool plain = s.round || gone > n * 7 / 10; // no clear shape: a round box
        const auto act = data->info->inputs[s.input].action;
        const auto is = [&](gw::Action a, gw::Action l, gw::Action q) { return act == a || act == l || act == q; };
        const float radius = std::min(w, h) * (act <= gw::Action::RRight && !s.round ? .12f : .5f);
        std::vector<uint8_t> to(n * 4, 255);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            float a = 0;
            const float px_ = x + .5f, py = y + .5f, qx = std::fabs(px_ - w / 2.f) - w / 2.f + radius, qy = std::fabs(py - h / 2.f) - h / 2.f + radius;
            if (plain) a = std::clamp(.5f - (std::hypot(std::max(qx, 0.f), std::max(qy, 0.f)) + std::min(std::max(qx, qy), 0.f) - radius), 0.f, 1.f);
            else {
                int in = 0, all = 0;
                for (int b = -2; b <= 2; b++) for (int e = -2; e <= 2; e++) { const int xx = x + e, yy = y + b; all++; in += xx >= 0 && yy >= 0 && xx < w && yy < h && !out[size_t(yy) * w + xx]; }
                a = float(in) / float(all);
                if (radius > std::min(w, h) * .4f) a = std::min(a, std::clamp(.5f - (std::hypot(std::max(qx, 0.f), std::max(qy, 0.f)) + std::min(std::max(qx, qy), 0.f) - radius), 0.f, 1.f));
            }
            const float deep = is(gw::Action::Up, gw::Action::LUp, gw::Action::RUp) ? 1 - py / h : is(gw::Action::Down, gw::Action::LDown, gw::Action::RDown) ? py / h
                             : is(gw::Action::Left, gw::Action::LLeft, gw::Action::RLeft) ? 1 - px_ / w : is(gw::Action::Right, gw::Action::LRight, gw::Action::RRight) ? px_ / w : 1;
            if (!s.line && !s.round) a *= std::clamp(deep / .45f, 0.f, 1.f);
            to[(size_t(y) * w + x) * 4 + 3] = uint8_t(a * 255 + .5f);
        }
        Flat f{w, h, std::move(to)};
        if (kept_) shade_px_[s.input] = std::move(f);
        else if (auto t = texture_of(r, f, SDL_BLENDMODE_BLEND)) shades_[s.input] = std::move(t);
    }
}

bool GameView::update(const gw::Snapshot& now, float ghost) {
    bool changed = std::memcmp(shown_.held, now.held, sizeof now.held) != 0; // the pictures of the buttons
    shown_ = now;
    for (size_t i = 0; i < data->panels.size(); i++) {
        auto& p = *data->panels[i];
        const gw::Rect d = p.update(now, ghost);
        if (d.empty()) continue;
        changed = true;
        const SDL_Rect sr{d.x0, d.y0, d.x1 - d.x0, d.y1 - d.y0};
        SDL_UpdateTexture(screens_[i].get(), &sr, p.pixels() + (size_t(d.y0) * p.width() + d.x0) * 4, p.width() * 4);
    }

    return changed;
}

void GameView::make_edge(SDL_Renderer* r) {
    halo_ = {};
    const auto b = bounds();
    const float k = 300 / std::max(b.w, b.h);
    const int w = std::max(1, int(b.w * k)), h = std::max(1, int(b.h * k));
    if (kept_) { halo_px_ = Halo::shape(compose(b, w, h, false, true).data(), w, h, w * 4); return; }
    Texture target(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h));
    if (!target) return;
    SDL_SetRenderTarget(r, target.get());
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    draw(r, {0, 0, float(w), float(h)}, nullptr, false);
    SDL_Surface* raw = SDL_RenderReadPixels(r, nullptr);
    SDL_SetRenderTarget(r, nullptr);
    SDL_Surface* px = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
    if (px) halo_ = Halo::make(r, static_cast<const uint8_t*>(px->pixels), px->w, px->h, px->pitch);
    SDL_DestroySurface(px);
    SDL_DestroySurface(raw);
}

gw::RectF GameView::lcd_bounds(int screen) const {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (auto& i : data->views[data->view].items) {
        if (i.screen < 0 || (screen >= 0 && i.screen != screen)) continue;
        x0 = std::min(x0, i.bounds.x); y0 = std::min(y0, i.bounds.y);
        x1 = std::max(x1, i.bounds.x + i.bounds.w); y1 = std::max(y1, i.bounds.y + i.bounds.h);
    }
    return x1 > x0 ? gw::RectF{x0, y0, x1 - x0, y1 - y0} : bounds();
}

void GameView::openings_from(SDL_Renderer* r, const GameView& from) {
    openings_ = from.openings_;
    for (size_t i = 0; i < openings_.size(); i++) {
        const auto a = from.lcd_bounds(int(i)), b = lcd_bounds(int(i));
        auto& o = openings_[i];
        const float x = b.w / a.w, y = b.h / a.h;
        o.box = {b.x + (o.box.x - a.x) * x, b.y + (o.box.y - a.y) * y, o.box.w * x, o.box.h * y};
        o.radius *= x;
        for (auto& s : o.sides) s *= x;
        // The frame of the unit may reach in a little further than that of the other pictures
        const int w = 400, h = std::max(8, int(w * o.box.h / o.box.w));
        const auto px = read(r, o.box, w, h);
        if (px.empty()) continue;
        const auto dark = [&](int n, bool row) { // most of this row or column is as black as a frame
            int d = 0;
            const int all = row ? w : h;
            for (int j = all / 8; j < all * 7 / 8; j++) { const uint8_t* p = &px[(row ? size_t(n) * w + j : size_t(j) * w + n) * 4]; d += p[0] + p[1] + p[2] < 105; }
            return d > all * 3 / 5;
        };
        const auto in = [&](bool row, bool far) { // how far
            const int all = row ? h : w, most = all / 14;
            int n = 0;
            for (int j = 0; j < most; j++) if (dark(far ? all - 1 - j : j, row)) n = j + 1;
            return n < most ? float(n) / all : 0.f;
        };
        const float x0 = in(false, false), x1 = in(false, true), y0 = in(true, false), y1 = in(true, true);
        o.box = {o.box.x + x0 * o.box.w, o.box.y + y0 * o.box.h, o.box.w * (1 - x0 - x1), o.box.h * (1 - y0 - y1)};
    }
    for (int i = 0; i < int(openings_.size()); i++) middle(r, i);
}

void GameView::measure(SDL_Renderer* r) {
    openings_.clear();
    const auto view = bounds();
    const int n = data->info->screen_count;
    for (int i = 0; i < n; i++) {
        // Where to look: around this LCD, only where there are pictures, and not beyond the middle between it and the other one
        const auto b = lcd_bounds(i);
        const bool even = is_screen_view(data->views[data->view]); // the pictures of these views end with the frame, and two meet in the middle
        gw::RectF p = b;
        float px0 = 1e9f, py0 = 1e9f, px1 = -1e9f, py1 = -1e9f;
        for (auto& it : data->views[data->view].items) if (!it.image.empty()) {
            px0 = std::min(px0, it.bounds.x); py0 = std::min(py0, it.bounds.y);
            px1 = std::max(px1, it.bounds.x + it.bounds.w); py1 = std::max(py1, it.bounds.y + it.bounds.h);
        }
        if (px1 > px0) p = {px0, py0, px1 - px0, py1 - py0};
        const auto both = [](gw::RectF a, gw::RectF b) {
            const float x = std::max(a.x, b.x), y = std::max(a.y, b.y);
            return gw::RectF{x, y, std::min(a.x + a.w, b.x + b.w) - x, std::min(a.y + a.h, b.y + b.h) - y};
        };
        const auto seen_lcd = both(b, view);
        const bool cuts = n == 1 && seen_lcd.w * seen_lcd.h < b.w * b.h * .85f; // a view that leaves parts of the LCD out
        const auto look = even ? cuts ? both(p, b) : both(p, view) : both(p, b);
        float x0 = look.x, y0 = look.y, x1 = look.x + look.w, y1 = look.y + look.h;
        for (int o = 0; o < n; o++) if (o != i) {
            const auto c = lcd_bounds(o);
            if (data->info->layout == gw::Layout::Vertical) {
                const float mid = even ? view.y + view.h / 2 : o > i ? (b.y + b.h + c.y) / 2 : (c.y + c.h + b.y) / 2;
                if (o > i) y1 = std::min(y1, mid); else y0 = std::max(y0, mid);
            } else {
                const float mid = even ? view.x + view.w / 2 : o > i ? (b.x + b.w + c.x) / 2 : (c.x + c.w + b.x) / 2;
                if (o > i) x1 = std::min(x1, mid); else x0 = std::max(x0, mid);
            }
        }
        const gw::RectF all{x0, y0, x1 - x0, y1 - y0};
        openings_.push_back({both(all, b), 0, {}});
        if (all.w < 1 || all.h < 1) { openings_.back().box = b; continue; }
        const float k = 1000 / std::max(all.w, all.h);
        const int w = std::max(8, int(std::lround(all.w * k))), h = std::max(8, int(std::lround(all.h * k)));
        std::vector<uint8_t> pixels;
        if (kept_) pixels = compose(all, w, h, false, false);
        else {
            Texture target(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h));
            if (!target) continue;
            SDL_SetRenderTarget(r, target.get());
            SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
            SDL_RenderClear(r);
            const Color rim = edge;
            edge.a = 0;
            blank_ = true;
            draw(r, {0, 0, float(w), float(h)}, &all, false);
            blank_ = false;
            edge = rim;
            SDL_Surface* raw = SDL_RenderReadPixels(r, nullptr);
            SDL_SetRenderTarget(r, nullptr);
            SDL_Surface* px = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
            SDL_DestroySurface(raw);
            if (!px) continue;
            pixels.resize(size_t(w) * h * 4);
            for (int y = 0; y < h; y++) std::memcpy(&pixels[size_t(y) * w * 4], static_cast<const uint8_t*>(px->pixels) + y * px->pitch, size_t(w) * 4);
            SDL_DestroySurface(px);
        }
        const auto at = [&](int x, int y) { return &pixels[(size_t(y) * w + x) * 4]; };
        // The frames are much darker than the glass. Only the see-through units have a white one.
        bool white = true;
        for (int q = 1; q < 8; q++) for (const uint8_t* c : {at(1, h * q / 8), at(w - 2, h * q / 8)}) white &= std::min({c[0], c[1], c[2]}) > 226;
        const auto dark = [&](int x, int y) { const uint8_t* c = at(x, y); return white ? std::min({c[0], c[1], c[2]}) > 226 : std::max({c[0], c[1], c[2]}) < 48; };
        // How far the frame reaches in from each side: where the lines across it first meet something light. Dark parts of the
        // printed background make some lines longer and the round corners as well, so the shorter lines tell.
        const auto reach = [&](bool across, bool far) {
            const int lines = across ? h : w, deep = across ? w : h;
            std::vector<int> d;
            for (int l = lines / 6; l < lines * 5 / 6; l++) {
                int i = 0;
                if (white) while (i < deep / 50 && !(across ? dark(far ? deep - 1 - i : i, l) : dark(l, far ? deep - 1 - i : i))) i++; // the very edge of the picture
                if (white && i == deep / 50) i = 0;
                while (i < deep / 5 && (across ? dark(far ? deep - 1 - i : i, l) : dark(l, far ? deep - 1 - i : i))) i++;
                d.push_back(i);
            }
            std::sort(d.begin(), d.end());
            return d[d.size() / 4] < deep / 5 ? d[d.size() / 4] : 0;
        };
        int l = reach(true, false), t = reach(false, false), rr = reach(true, true), bb = reach(false, true);
        if (even && n == 1 && l && rr && std::max(l, rr) * 2 > std::min(l, rr) * 3) l = rr = std::min(l, rr); // a black drawing all along one side is not the frame
        // Bright drawings on black have no frame of their own
        int black = 0, seen = 0;
        for (int y = h / 6; y < h * 5 / 6; y += 5) for (int x = w / 6; x < w * 5 / 6; x += 5) { seen++; black += dark(x, y); }
        if (black * 2 < seen) {
            const auto cut = [](int v) { return v ? v + 3 : 0; }; // the edge itself is a little soft
            const int X0 = cut(l), Y0 = cut(t), X1 = w - cut(rr), Y1 = h - cut(bb);
            // How round the corners are: along the diagonal from each; a dark drawing in one of them does not count
            std::vector<int> c;
            for (int q = 0; q < 4; q++) {
                int i = 0;
                while (i < h / 6 && dark(q & 1 ? X1 - 1 - i : X0 + i, q & 2 ? Y1 - 1 - i : Y0 + i)) i++;
                c.push_back(i);
            }
            std::sort(c.begin(), c.end());
            const float round = c[1] && l && t && rr && bb ? c[white ? 2 : 1] / .293f + (white ? 9 : 4) : 0;
            openings_.back() = {{all.x + X0 / k, all.y + Y0 / k, (X1 - X0) / k, (Y1 - Y0) / k}, std::min(round, (X1 - X0) * (white ? .07f : .019f)) / k, {}};
            // A frame that is wider further down on both sides alike (Ball)
            std::vector<int> in(size_t(Y1 - Y0));
            for (int y = Y0; y < Y1; y++) {
                int a = 0, z = 0;
                while (a < w / 8 && dark(X0 + a, y)) a++;
                while (z < w / 8 && dark(X1 - 1 - z, y)) z++;
                if (a > 1 && z > 1 && std::abs(a - z) <= 4 + std::max(a, z) / 8 && std::max(a, z) < w / 8) in[size_t(y - Y0)] = std::max(a, z) + 2;
            }
            int run = 0, longest = 0;
            for (int v : in) { run = v > w / 50 ? run + 1 : 0; longest = std::max(longest, run); }
            if (longest > h / 4) for (int v : in) openings_.back().sides.push_back(v / k);
        }
    }
}

// On the unit the glass lies in a dark frame (a white one on the see-through units), and that is what looks centred or not: the LCD
// itself may sit to one side in it. Every line across tells the middle between its two ends, however the frame is stepped or rounded.
void GameView::middle(SDL_Renderer* r, int screen) {
    auto& o = openings_[size_t(screen)];
    o.mid_x = o.box.x + o.box.w / 2;
    o.mid_y = o.box.y + o.box.h / 2;
    o.found = 0;
    o.wide = o.box.w;
    o.high = o.box.h;
    const auto all = bounds();
    const float x0 = std::max(all.x, o.box.x - o.box.w * .3f), y0 = std::max(all.y, o.box.y - o.box.h * .3f);
    const gw::RectF look{x0, y0, std::min(all.x + all.w, o.box.x + o.box.w * 1.3f) - x0, std::min(all.y + all.h, o.box.y + o.box.h * 1.3f) - y0};
    if (look.w < 1 || look.h < 1) return;
    const float k = 1400 / look.w;
    const int w = 1400, h = std::max(8, int(std::lround(look.h * k)));
    const auto px = read(r, look, w, h);
    if (px.empty()) return;
    const int l = int((o.box.x - look.x) * k), rr = int((o.box.x + o.box.w - look.x) * k), t = int((o.box.y - look.y) * k), b = int((o.box.y + o.box.h - look.y) * k);
    for (int way = 0; way < 2; way++) { // sideways, then up and down
        const int from = way ? l : t, to = way ? rr : b, near = way ? t : l, far = way ? b : rr, deep = way ? h : w, size = far - near;
        for (const bool white : {false, true}) {
            const auto dark = [&](int i, int line) {
                if (i < 0 || i >= deep) return false;
                const uint8_t* c = &px[(way ? size_t(i) * w + size_t(line) : size_t(line) * w + size_t(i)) * 4];
                return white ? std::min({c[0], c[1], c[2]}) > 226 : std::max({c[0], c[1], c[2]}) < 60;
            };
            // The outer end of the last dark band near the edge of the opening, which may be measured a little too large or too small; or -1
            const auto out = [&](int line, int at, int step) {
                int run = 0, light = 0, end = -1;
                for (int n = -size / 8; n < size / 6; n++) {
                    const int i = at + n * step;
                    if (i < 1 || i >= deep - 1) break;
                    if (dark(i, line)) { run++; light = 0; continue; }
                    if (++light < 4) continue;
                    if (run > size / 90) end = i - 3 * step;
                    run = 0;
                }
                return end;
            };
            std::vector<float> mid, wide;
            for (int line = from + (to - from) / 8; line < to - (to - from) / 8; line++) if (const int a = out(line, near, -1), z = out(line, far, 1); a >= 0 && z >= 0) mid.push_back((a + z + 1) / 2.f), wide.push_back(float(z - a));
            if (int(mid.size()) * 3 < to - from) continue;
            std::nth_element(mid.begin(), mid.begin() + std::ptrdiff_t(mid.size() / 2), mid.end());
            std::nth_element(wide.begin(), wide.begin() + std::ptrdiff_t(wide.size() / 2), wide.end());
            (way ? o.high : o.wide) = wide[wide.size() / 2] / k;
            (way ? o.mid_y : o.mid_x) = (way ? look.y : look.x) + mid[mid.size() / 2] / k;
            o.found |= 1 << way;
            break;
        }
    }
}

void GameView::draw_part(SDL_Renderer* r, SDL_FRect box, const gw::RectF& region, bool buttons) {
    exact_ = true;
    draw(r, box, &region, buttons);
    exact_ = false;
}

void GameView::draw_lcd(Gfx& g, int screen, SDL_FRect box, Color around) {
    const auto& o = openings_[size_t(screen)];
    const Color rim = edge;
    edge.a = 0;
    draw_part(g.sdl(), box, o.box, false);
    edge = rim;
    const float k = box.w / o.box.w;
    if (o.radius > 0) g.corners(box, o.radius * k, around);
    if (!o.sides.empty()) {
        const float step = box.h / o.sides.size();
        for (size_t a = 0; a < o.sides.size();) { // rows alike in one piece
            size_t z = a + 1;
            while (z < o.sides.size() && o.sides[z] == o.sides[a]) z++;
            if (const float in = o.sides[a] * k; in > 0) {
                const float y = std::round(box.y + a * step), h = std::round(box.y + z * step) - y;
                g.fill({box.x, y, in, h}, around);
                g.fill({box.x + box.w - in, y, in + 1, h}, around);
            }
            a = z;
        }
    }
}

void GameView::draw(SDL_Renderer* r, SDL_FRect area, const gw::RectF* region, bool buttons) {
    const auto& v = data->views[data->view];
    const gw::RectF b = region ? *region : v.bounds;
    const float k = exact_ ? std::max(area.w / b.w, area.h / b.h) : std::min(area.w / b.w, area.h / b.h);
    const float ox = area.x + (area.w - b.w * k) / 2 - b.x * k;
    const float oy = area.y + (area.h - b.h * k) / 2 - b.y * k;
    SDL_Rect clip{int(std::floor(ox + b.x * k)), int(std::floor(oy + b.y * k)), int(std::ceil(b.w * k)) + 1, int(std::ceil(b.h * k)) + 1};
    if (exact_) clip = {int(area.x), int(area.y), int(area.w), int(area.h)};
    if (edge.a && halo_.t) {
        // Only past the unit's own outside edges, not where a region cuts through it
        const auto& u = v.bounds;
        const float far = 1e4f, x0 = b.x <= u.x + .5f ? -far : float(clip.x), y0 = b.y <= u.y + .5f ? -far : float(clip.y);
        const float x1 = b.x + b.w >= u.x + u.w - .5f ? far : float(clip.x + clip.w), y1 = b.y + b.h >= u.y + u.h - .5f ? far : float(clip.y + clip.h);
        const SDL_Rect wide{int(x0), int(y0), int(x1 - x0), int(y1 - y0)};
        SDL_SetRenderClipRect(r, &wide);
        halo_.draw(r, {ox + u.x * k, oy + u.y * k, u.w * k, u.h * k}, edge);
    }
    SDL_SetRenderClipRect(r, &clip);
    // Black behind the LCDs, a little past their edges: no hairline of background between LCD and case, as in MAME
    bool pictures = false;
    for (auto& it : v.items) pictures |= !it.image.empty();
    for (auto& it : v.items) {
        if (it.screen < 0 || !pictures || only_) continue;
        const float m = std::max(it.bounds.w, it.bounds.h) * .02f;
        const SDL_FRect box{ox + (it.bounds.x - m) * k, oy + (it.bounds.y - m) * k, (it.bounds.w + 2 * m) * k, (it.bounds.h + 2 * m) * k};
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderFillRect(r, &box);
    }
    for (auto& it : v.items) {
        SDL_FRect dst{ox + it.bounds.x * k, oy + it.bounds.y * k, it.bounds.w * k, it.bounds.h * k};
        SDL_Texture* t = nullptr;
        if (it.screen >= 0) t = size_t(it.screen) < from_->screens_.size() ? from_->screens_[size_t(it.screen)].get() : nullptr;
        else if (!it.image.empty()) {
            const auto f = tex_.find(it.image);
            if (f == tex_.end()) continue;
            const Tex& x = f->second;
            t = x.t.get();
            // place the cropped part where it was in the full picture
            const int cx = it.flip_x ? x.fw - x.x - x.w : x.x, cy = it.flip_y ? x.fh - x.y - x.h : x.y;
            dst = {dst.x + dst.w * cx / x.fw, dst.y + dst.h * cy / x.fh, dst.w * x.w / x.fw, dst.h * x.h / x.fh};
        }
        if (only_ && it.port < 0) continue; // just what is held
        if (blank_ && it.screen >= 0) t = nullptr;
        if (it.port >= 0) {
            if (forced_ ? forced_ != &it : still_ || !from_->shown_.pressed(it.port, it.mask)) continue;
        }
        const SDL_BlendMode mode = it.blend == gw::Blend::None ? SDL_BLENDMODE_NONE : it.blend == gw::Blend::Multiply ? SDL_BLENDMODE_MOD
                                 : it.blend == gw::Blend::Add ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND;
        if (!t) {
            SDL_SetRenderDrawBlendMode(r, mode);
            SDL_SetRenderDrawColorFloat(r, it.color[0], it.color[1], it.color[2], it.color[3]);
            SDL_RenderFillRect(r, &dst);
            continue;
        }
        SDL_SetTextureBlendMode(t, mode);
        SDL_SetTextureColorModFloat(t, it.color[0], it.color[1], it.color[2]);
        SDL_SetTextureAlphaModFloat(t, it.color[3]);
        SDL_RenderTextureRotated(r, t, nullptr, &dst, 0, nullptr, SDL_FlipMode((it.flip_x ? SDL_FLIP_HORIZONTAL : 0) | (it.flip_y ? SDL_FLIP_VERTICAL : 0)));
    }
    // Units without pressed-button images: use the printed positions and darken what is held
    if (buttons) {
        hits_ = places();
        for (auto& h : hits_) {
            for (SDL_FRect* b : {&h.box, &h.shade}) *b = {ox + b->x * k, oy + b->y * k, b->w * k, b->h * k};
            const auto& info = *data->info;
            const auto& in = info.inputs[h.input];
            if (!h.printed || !from_->shown_.pressed(in.port, in.mask)) continue;
            const auto shade = shades_.find(h.input);
            if (shade == shades_.end()) continue;
            const Uint8 c = h.light ? 255 : 0;
            SDL_SetTextureColorMod(shade->second.get(), c, c, c);
            SDL_SetTextureAlphaMod(shade->second.get(), h.line ? 200 : h.light ? 95 : 150);
            SDL_RenderTexture(r, shade->second.get(), nullptr, &h.shade);
        }
    }
    SDL_SetRenderClipRect(r, nullptr);
}

std::vector<HitArea> GameView::places() const {
    std::vector<HitArea> r;
    const auto& info = *data->info;
    const auto& items = data->views[data->view].items;
    std::vector<bool> has(info.input_count);
    for (auto& it : items) {
        if (it.port < 0) continue;
        SDL_FRect b{it.bounds.x, it.bounds.y, it.bounds.w, it.bounds.h};
        if (it.screen < 0 && !it.image.empty()) {
            const auto f = tex_.find(it.image);
            if (f == tex_.end()) continue;
            const Tex& x = f->second; // the picture often is as large as the unit, with only the button on it
            const int cx = it.flip_x ? x.fw - x.x - x.w : x.x, cy = it.flip_y ? x.fh - x.y - x.h : x.y;
            b = {b.x + b.w * cx / x.fw, b.y + b.h * cy / x.fh, b.w * x.w / x.fw, b.h * x.h / x.fh};
        }
        for (int i = 0; i < info.input_count; i++) if (info.inputs[i].port == it.port && info.inputs[i].mask == it.mask) {
            HitArea h{b, i};
            if (alike_.count(it.image)) { h.printed = true; h.light = true; h.shade = {b.x + b.w * .19f, b.y + b.h * .32f, b.w * .62f, b.h * .36f}; } // its picture shows the button as it always is
            r.push_back(h);
            has[i] = true;
        }
    }
    for (auto& spot : kHotspots) {
        if (std::strcmp(spot.game, info.id)) continue;
        for (auto& it : items) {
            if (it.image != spot.image) continue;
            const SDL_FRect b{it.bounds.x + it.bounds.w * spot.x0, it.bounds.y + it.bounds.h * spot.y0, it.bounds.w * (spot.x1 - spot.x0), it.bounds.h * (spot.y1 - spot.y0)};
            for (int i = 0; i < info.input_count; i++) if (info.inputs[i].action == spot.act && !has[i]) {
                HitArea h{b, i, true, false, false, false, b};
                if (spot.act >= gw::Action::Alarm) h.shade = {b.x + b.w * .2f, b.y + b.h * .2f, b.w * .6f, b.h * .6f}; // the dot, not what is around it
                for (auto& p : kPressed) if (p.act == spot.act && named(p.games, info.id)) { h.shade = {it.bounds.x + it.bounds.w * p.x0, it.bounds.y + it.bounds.h * p.y0, it.bounds.w * (p.x1 - p.x0), it.bounds.h * (p.y1 - p.y0)}; h.light = p.light; h.line = p.line; h.round = p.round; }
                r.push_back(h);
            }
            break;
        }
    }
    return r;
}

const gw::RectF* GameView::unit_box() const {
    for (auto& spot : kHotspots) {
        if (std::strcmp(spot.game, data->info->id)) continue;
        for (auto& it : data->views[data->view].items) if (it.image == spot.image && tex_.count(it.image)) return &it.bounds;
    }
    return nullptr;
}

float GameView::detail(const gw::RectF& where) const {
    float most = 0;
    for (auto& it : data->views[data->view].items) {
        const auto f = it.image.empty() || it.port >= 0 ? tex_.end() : tex_.find(it.image);
        if (f == tex_.end() || it.bounds.w <= 0 || where.x + where.w / 2 < it.bounds.x || where.x + where.w / 2 > it.bounds.x + it.bounds.w || where.y + where.h / 2 < it.bounds.y || where.y + where.h / 2 > it.bounds.y + it.bounds.h) continue;
        most = std::max(most, f->second.fw / it.bounds.w);
    }
    return most;
}

std::vector<uint8_t> GameView::read(SDL_Renderer* r, const gw::RectF& region, int w, int h) {
    if (kept_) return w > 0 && h > 0 ? compose(region, w, h, true, false) : std::vector<uint8_t>{};
    Texture target(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h));
    if (!target) return {};
    SDL_Texture* before = SDL_GetRenderTarget(r);
    SDL_SetRenderTarget(r, target.get());
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    const Color rim = edge;
    edge.a = 0;
    still_ = true;
    draw_part(r, {0, 0, float(w), float(h)}, region, false);
    still_ = false;
    edge = rim;
    SDL_Surface* raw = SDL_RenderReadPixels(r, nullptr);
    SDL_SetRenderTarget(r, before);
    SDL_Surface* px = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
    SDL_DestroySurface(raw);
    std::vector<uint8_t> out;
    if (px && px->w == w && px->h == h) {
        out.resize(size_t(w) * h * 4);
        for (int y = 0; y < h; y++) std::memcpy(&out[size_t(y) * w * 4], static_cast<const uint8_t*>(px->pixels) + y * px->pitch, size_t(w) * 4);
    }
    SDL_DestroySurface(px);
    return out;
}

void GameView::draw_pressed(Gfx& g, SDL_FRect box, const gw::RectF& cut) {
    const auto keep = hits_;
    const Color rim = edge;
    edge.a = 0;
    only_ = true;
    draw_part(g.sdl(), box, cut, true);
    only_ = false;
    edge = rim;
    hits_ = keep;
}

// True when everything needed to play can be pressed on the unit itself (ACL and Alarm aside).
bool GameView::has_button_art() const {
    const auto& items = data->views[data->view].items;
    for (int i = 0; i < data->info->input_count; i++) {
        const auto& in = data->info->inputs[i];
        if (in.action >= gw::Action::Alarm) continue;
        const bool found = std::any_of(items.begin(), items.end(), [&](const gw::LayoutItem& it) {
            if (it.port == in.port && it.mask == in.mask) return true;
            return std::any_of(std::begin(kHotspots), std::end(kHotspots), [&](const Hotspot& h) { return h.act == in.action && it.image == h.image && !std::strcmp(h.game, data->info->id); });
        });
        if (!found) return false;
    }
    return true;
}

int GameView::input_at(float x, float y) const { return pick(hits_, *data->info, x, y); }

int GameView::pick(const std::vector<HitArea>& hits, const gw::GameInfo& info, float x, float y) {
    auto inside = [&](const HitArea& h, float grow) {
        const float gx = h.box.w * grow, gy = h.box.h * grow;
        return x >= h.box.x - gx && x < h.box.x + h.box.w + gx && y >= h.box.y - gy && y < h.box.y + h.box.h + gy;
    };
    const HitArea* best = nullptr;
    float dist = 1e18f;
    for (auto& h : hits) {
        if (!inside(h, .25f)) continue;
        const float dx = x - h.box.x - h.box.w / 2, dy = y - h.box.y - h.box.h / 2, d = dx * dx + dy * dy;
        if (d < dist - 1) { dist = d; best = &h; }
    }
    if (!best) return -1;
    // Cross pads often use one full-size picture per direction: pick by angle instead.
    const auto dir = [&](const HitArea& h) { return int(info.inputs[h.input].action); };
    if (dir(*best) > int(gw::Action::Right)) return best->input;
    const float cx = best->box.x + best->box.w / 2, cy = best->box.y + best->box.h / 2;
    int stacked = 0;
    for (auto& h : hits)
        if (dir(h) <= int(gw::Action::Right) && std::fabs(h.box.x + h.box.w / 2 - cx) < h.box.w * .2f && std::fabs(h.box.y + h.box.h / 2 - cy) < h.box.h * .2f) stacked++;
    if (stacked < 2) return best->input;
    const float dx = x - cx, dy = y - cy;
    const auto want = std::fabs(dx) > std::fabs(dy) ? (dx < 0 ? gw::Action::Left : gw::Action::Right) : (dy < 0 ? gw::Action::Up : gw::Action::Down);
    for (auto& h : hits) if (dir(h) == int(want)) return h.input;
    return best->input;
}

} // namespace ui
