#include "splash.h"
#include "app.h"
#include "clock.h"
#include "launch.h"
#include "platform_android.h"
#include "platform_ios.h"
#include "../third_party/stb_image_write.h"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <random>

using namespace ui;

namespace {

bool save_png(SDL_Renderer* r, const std::string& file) {
    SDL_Surface* raw = SDL_RenderReadPixels(r, nullptr);
    SDL_Surface* px = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
    SDL_DestroySurface(raw);
    if (!px) return false;
    const bool ok = stbi_write_png(file.c_str(), px->w, px->h, 4, px->pixels, px->pitch) != 0;
    SDL_DestroySurface(px);
    return ok;
}

uint64_t lcd_hash(const gw::Machine& m) {
    uint64_t h = 1469598103934665603ull;
    for (int g = 0; g < gw::Machine::kMaxRows; g++)
        for (int b = 0; b < gw::Machine::kMaxCols; b++)
            for (int c = 0; c < 4; c++) h = (h ^ uint64_t(m.segment_on(g, b, c))) * 1099511628211ull;
    return h;
}

// What the display and buzzer do over 2 s, optionally with one input tapped.
uint64_t outcome(const std::vector<uint8_t>& state, int input, gw::Machine& m) {
    m.restore(state);
    uint64_t h = 0;
    std::vector<uint8_t> audio;
    for (int i = 0; i < 128; i++) {
        if (input >= 0 && i == 1) m.set_input(input, true);
        if (input >= 0 && i == 12) m.set_input(input, false);
        audio.clear();
        m.run(512, &audio);
        h = h * 31 + lcd_hash(m);
        for (auto a : audio) h = h * 3 + a;
    }
    return h;
}

void put(std::vector<uint8_t>& o, uint32_t v, int n) { while (n--) { o.push_back(uint8_t(v)); v >>= 8; } }

// --render GAME: runs a button script (gw-trace format: tick port mask pressed),
// then writes the last frame and the buzzer's raw output. Fails on any load problem.
int render(App& a, const std::string& id, const std::string& script, float seconds, const std::string& view, const std::string& png, const std::string& wav) {
    auto* e = a.entry(id);
    if (!e) { std::fprintf(stderr, "%s: not in the library\n", id.c_str()); return 1; }
    auto d = load_game(*e->info, e->rom, e->art, view, 4096);
    if (!d->error.empty()) { std::fprintf(stderr, "%s: %s\n", id.c_str(), d->error.c_str()); return 1; }
    int code = 0;
    if (!d->rom_note.empty()) std::fprintf(stderr, "%s: %s\n", id.c_str(), d->rom_note.c_str());
    if (!d->warning.empty()) {
        std::fprintf(stderr, "%s: %s\n", id.c_str(), d->warning.c_str());
        if (d->warning.find("rtwork") != std::string::npos) code = 1;
    }
    if (!view.empty() && d->views[d->view].name != view) {
        std::fprintf(stderr, "%s: no view \"%s\"; it has:\n", id.c_str(), view.c_str());
        for (auto& v : d->views) std::fprintf(stderr, "  %s\n", v.name.c_str());
        return 1;
    }
    struct Press { uint64_t tick; int port, mask, on; };
    std::vector<Press> presses;
    if (!script.empty()) {
        std::ifstream f(script);
        if (!f) { std::fprintf(stderr, "cannot read %s\n", script.c_str()); return 1; }
        for (Press p; f >> p.tick >> p.port >> p.mask >> p.on;) presses.push_back(p);
        std::stable_sort(presses.begin(), presses.end(), [](const Press& l, const Press& r) { return l.tick < r.tick; });
    }
    auto& m = *d->machine;
    const uint64_t end = uint64_t(double(seconds) * gw::Machine::kTickRate);
    std::vector<uint8_t> audio;
    for (auto& p : presses) {
        if (p.tick >= end) break;
        if (p.tick > m.ticks()) m.run(int(p.tick - m.ticks()), &audio);
        for (int i = 0; i < e->info->input_count; i++)
            if (e->info->inputs[i].port == p.port && e->info->inputs[i].mask == p.mask) m.set_input(i, p.on != 0);
    }
    if (end > m.ticks()) m.run(int(end - m.ticks()), &audio);
    if (!png.empty()) {
        GameView v(std::move(d));
        v.upload(a.r);
        SDL_SetRenderDrawColor(a.r, Uint8(a.back >> 16), Uint8(a.back >> 8), Uint8(a.back), 255);
        SDL_RenderClear(a.r);
        v.update(0);
        if (a.back & 0x1000000) { // --back 1RRGGBB: each LCD as it is cut out, one above the other
            v.measure(a.r);
            const int n = e->info->screen_count;
            for (int i = 0; i < n; i++) {
                const auto& o = v.opening(i);
                const float k = std::min(a.w / o.box.w, (a.h - 10) / n / o.box.h), w = std::floor(o.box.w * k), h = std::floor(o.box.h * k);
                v.draw_lcd(*a.g, i, {std::floor((a.w - w) / 2), std::floor(i * (a.h - 10) / n + i * 10), w, h}, {Uint8(a.back >> 16), Uint8(a.back >> 8), Uint8(a.back)});
                std::printf("%s %d  %.0f,%.0f %.0fx%.0f r%.0f of %.0fx%.0f%s\n", id.c_str(), i, o.box.x, o.box.y, o.box.w, o.box.h, o.radius, v.bounds().w, v.bounds().h, o.sides.empty() ? "" : " stepped");
                v.middle(a.r, i);
                std::printf("MID %s %d %.2f %.2f %d box %.2f %.2f %.2f %.2f view %.2f %.2f %.2f %.2f\n", id.c_str(), i, v.opening(i).mid_x, v.opening(i).mid_y, v.opening(i).found, o.box.x, o.box.y, o.box.w, o.box.h, v.bounds().x, v.bounds().y, v.bounds().w, v.bounds().h);
            }
        } else v.draw(a.r, {0, 0, a.w, a.h});
        if (!save_png(a.r, png)) { std::fprintf(stderr, "cannot write %s\n", png.c_str()); code = 1; }
    }
    if (!wav.empty()) {
        std::vector<uint8_t> o;
        const uint32_t bytes = uint32_t(audio.size() * 2);
        for (char c : std::string("RIFF")) o.push_back(uint8_t(c));
        put(o, 36 + bytes, 4);
        for (char c : std::string("WAVEfmt ")) o.push_back(uint8_t(c));
        put(o, 16, 4); put(o, 1, 2); put(o, 1, 2); put(o, 32768, 4); put(o, 65536, 4); put(o, 2, 2); put(o, 16, 2);
        for (char c : std::string("data")) o.push_back(uint8_t(c));
        put(o, bytes, 4);
        for (auto l : audio) put(o, l ? 8192 : 0, 2);
        std::ofstream f(wav, std::ios::binary);
        f.write(reinterpret_cast<const char*>(o.data()), std::streamsize(o.size()));
        if (!f) { std::fprintf(stderr, "cannot write %s\n", wav.c_str()); code = 1; }
    }
    return code;
}

// Clock catch-up against really running the same time, in clock mode and during a game.
std::string check_clock(const gw::GameInfo& g, const gw::RomSet& rs) {
    gw::Machine a(g), b(g);
    a.load(rs.rom, rs.melody);
    b.load(rs.rom, rs.melody);
    a.run(32768 * 3);
    a.press(gw::Action::Time, true); a.run(8192); a.press(gw::Action::Time, false);
    a.run(32768 * 7);
    // Digits hold still for 40 s; animation does not, and may be at a different step. 1 = on, 0 = off, -1 = moving.
    const auto steady = [](gw::Machine& m) {
        std::vector<int> n(gw::Machine::kMaxRows * gw::Machine::kMaxCols * 4);
        for (int i = 0; i < 320; i++) {
            m.run(4096);
            for (size_t k = 0; k < n.size(); k++) n[k] += m.segment_on(int(k) / 64, int(k) / 4 % 16, int(k) % 4);
        }
        for (auto& v : n) v = v == 320 ? 1 : v ? -1 : 0;
        return n;
    };
    // Which segments show the time: those that change with the time and depend on nothing else.
    // Two starting points a few minutes apart are moved to the same 40 times; the demo animation differs between them.
    std::vector<int> digits;
    std::vector<std::vector<int>> seen[2];
    const auto start = a.save();
    for (int from = 0; from < 2; from++) {
        a.restore(start);
        const int later = from ? 3 : 0;
        a.run(32768 * 60 * later);
        const auto st = a.save();
        for (int i = 0; i < 40; i++) {
            b.restore(st);
            const long long minutes = i < 24 ? (i + 1) * 60 : i < 34 ? 60 + (i - 23) : 60 + (i - 33) * 10;
            if (advance_clock(b, (minutes - later) * 60) < 0) return " [clock not found running]";
            std::vector<int> now(gw::Machine::kMaxRows * gw::Machine::kMaxCols * 4);
            for (size_t k = 0; k < now.size(); k++) now[k] = b.segment_on(int(k) / 64, int(k) / 4 % 16, int(k) % 4);
            seen[from].push_back(now);
        }
    }
    a.restore(start);
    digits.resize(seen[0][0].size());
    for (size_t k = 0; k < digits.size(); k++) {
        bool changes = false, same = true;
        for (int i = 0; i < 40; i++) changes |= seen[0][i][k] != seen[0][0][k], same &= seen[0][i][k] == seen[1][i][k];
        digits[k] = changes && same;
    }
    const auto differ = [&digits](const std::vector<int>& x, const std::vector<int>& y) {
        int d = 0;
        for (size_t i = 0; i < x.size(); i++) d += digits[i] && x[i] >= 0 && y[i] >= 0 && x[i] != y[i];
        return d;
    };
    const auto shown = std::count(digits.begin(), digits.end(), 1);
    std::string bad = shown < 16 ? " [only " + std::to_string(shown) + " time segments]" : "";
    const auto idle = a.save();
    for (int gap : {7, 125}) { // minutes
        a.restore(idle);
        b.restore(a.save());
        const int owed = advance_clock(b, gap * 60);
        if (owed < 0) return " [clock not found running]";
        a.run(32768 * (60 * gap - owed));
        if (clock_minutes(a) != clock_minutes(b)) bad += " [clock wrong after " + std::to_string(gap) + " min]";
        if (differ(steady(a), steady(b))) bad += " [clock display differs after " + std::to_string(gap) + " min]";
    }
    // Around the day, an hour at a time: each step must land on an hour the chip itself then carries on from
    a.restore(idle);
    int t = clock_minutes(a);
    for (int h = 0; h < 24; h++) {
        const int owed = advance_clock(a, 3600);
        const int now = clock_minutes(a);
        if (owed < 0 || (now - t + 1440) % 720 != 60) { bad += " [hour step " + std::to_string(h) + " wrong]"; break; }
        t = now;
    }
    a.restore(idle);
    a.press(gw::Action::GameA, true); a.run(8192); a.press(gw::Action::GameA, false);
    a.run(32768 * 4);
    b.restore(a.save());
    const int before = clock_minutes(a);
    if (advance_clock(b, 125 * 60) < 0) return bad + " [clock not running during a game]";
    if ((clock_minutes(b) - before + 1440) % 720 != 125) bad += " [game clock wrong]";
    int cells = 0;
    for (int i = 0; i < 128; i++) cells += a.cpu().state().ram[i] != b.cpu().state().ram[i];
    if (cells > 4 || a.ticks() != b.ticks()) bad += " [catch-up touched the game]";
    return bad;
}

// Headless check of every game: boots, picture, sound, controls, save states.
int check(App& a, const std::string& out, const std::vector<std::string>& only) {
    std::filesystem::create_directories(out);
    int bad = 0, n = 0;
    for (auto& e : a.games) {
        const std::string id = e.info->id;
        if (!only.empty() && std::find(only.begin(), only.end(), id) == only.end()) continue;
        n++;
        auto d = load_game(*e.info, e.rom, e.art, "", 2048);
        if (!d->error.empty()) { std::printf("%-14s FAIL %s\n", id.c_str(), d->error.c_str()); bad++; continue; }
        auto& m = *d->machine;
        std::string problems;
        m.run(32768 * 3);
        gw::Machine twin(*e.info);
        auto rs_zip = gw::Zip::open(e.rom);
        std::string err;
        auto rs = gw::load_romset(*e.info, *rs_zip, err);
        twin.load(rs->rom, rs->melody);

        std::vector<bool> works(e.info->input_count);
        auto probe = [&] {
            const auto st = m.save();
            const uint64_t base = outcome(st, -1, twin);
            for (int i = 0; i < e.info->input_count; i++)
                if (!works[i] && e.info->inputs[i].action != gw::Action::Cheat) works[i] = outcome(st, i, twin) != base;
        };
        probe();
        m.press(gw::Action::GameA, true); m.run(8000);
        m.press(gw::Action::GameA, false);
        std::vector<uint8_t> audio;
        std::mt19937 rng(7);
        size_t edges = 0;
        std::string unclickable;
        std::unique_ptr<GameView> v = std::make_unique<GameView>(std::move(d));
        v->upload(a.r);
        int lit = 0;
        for (int s = 0; s < 40; s++) {
            // play badly but busily
            const int i = int(rng() % e.info->input_count);
            const auto act = e.info->inputs[i].action;
            const bool ok = act < gw::Action::GameA;
            if (ok) m.set_input(i, true);
            m.run(9000, &audio);
            if (ok) m.set_input(i, false);
            m.run(9000, &audio);
            if (s % 4 == 0) probe();
            if (s == 12) {
                SDL_SetRenderDrawColor(a.r, theme.back.r, theme.back.g, theme.back.b, 255);
                SDL_RenderClear(a.r);
                v->update(a.ghost);
                v->draw(a.r, {0, 0, a.w, a.h});
                for (auto& p : v->data->panels) lit += p->lit_count();
                save_png(a.r, out + "/" + id + ".png");
            }
        }
        {
            for (int i = 0; i < e.info->input_count; i++) {
                if (e.info->inputs[i].action == gw::Action::Cheat) continue;
                m.set_input(i, true);
                bool reachable = false;
                v->draw(a.r, {0, 0, a.w, a.h});
                for (float y = 1; y < a.h && !reachable; y += 3) for (float x = 1; x < a.w && !reachable; x += 3) reachable = v->input_at(x, y) == i;
                m.set_input(i, false);
                if (!reachable) unclickable += std::string(" ") + slot_name(*e.info, slot_of(*e.info, e.info->inputs[i]));
            }
            // a second picture with every hit area marked
            SDL_RenderClear(a.r);
            v->draw(a.r, {0, 0, a.w, a.h});
            SDL_SetRenderDrawBlendMode(a.r, SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawColor(a.r, 255, 0, 255, 255);
            for (auto& h : v->hits()) SDL_RenderRect(a.r, &h.box);
            save_png(a.r, out + "/" + id + "-hits.png");
        }
        for (size_t i = 1; i < audio.size(); i++) edges += audio[i] != audio[i - 1];
        // a restored machine must carry on identically
        const auto st = m.save();
        twin.restore(st);
        m.run(50000); twin.run(50000);
        if (m.save() != twin.save()) problems += " [save state differs]";
        problems += check_clock(*e.info, *rs);
        if (!lit) problems += " [blank display]";
        if (!edges) problems += " [no sound]";
        for (int i = 0; i < e.info->input_count; i++)
            if (!works[i] && e.info->inputs[i].action != gw::Action::Cheat) {
                const auto& in = e.info->inputs[i];
                problems += " [no reaction: port " + std::to_string(in.port) + " mask " + std::to_string(in.mask) + " key " + slot_name(*e.info, slot_of(*e.info, in)) + "]";
            }
        if (!v->data->rom_note.empty()) problems += " (" + v->data->rom_note + ")";
        if (!v->data->warning.empty()) problems += " (" + v->data->warning + ")";
        std::printf("%-14s lit %3d  sound edges %6zu  buttons on art %s%s\n", id.c_str(), lit, edges, v->has_button_art() ? "yes" : "no ", ((unclickable.empty() ? "" : " (not on art:" + unclickable + ")") + problems).c_str());
        std::fflush(stdout);
        if (problems.find('[') != std::string::npos) bad++;
    }
    std::printf("%d games checked, %d with problems\n", n, bad);
    return bad ? 1 : 0;
}

} // namespace

#ifdef GW_MOBILE
constexpr SDL_WindowFlags kWindowFlags = SDL_WINDOW_FULLSCREEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#else
constexpr SDL_WindowFlags kWindowFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#endif

// --import PATH..., --import-as GAME, --undo-artwork GAME, --views: the same steps as in the app, without a window.
int artwork(App& a, const std::vector<std::string>& paths, const std::string& game, const std::vector<std::string>& undo, bool views) {
    int code = 0;
    if (!paths.empty()) {
        std::vector<Source> chosen;
        for (auto p : paths) { while (p.size() > 1 && p.back() == '/') p.pop_back(); chosen.push_back({std::filesystem::u8path(p).filename().u8string(), p}); }
        const auto r = import_packs(chosen, a.pref, game, a.stop, [](int, int) {});
        for (auto& i : r.added) std::printf("added    %-14s %s\n", i.game.c_str(), i.path.c_str());
        for (auto& u : r.unknown) std::printf("unknown  %s (use --import-as GAME)\n", u.name.c_str());
        for (auto& s : r.skipped) std::printf("skipped  %s\n", s.c_str());
        a.import_done(r);
        std::printf("%d added, %d unknown, %d skipped\n", int(r.added.size()), int(r.unknown.size()), int(r.skipped.size()));
        if (!r.skipped.empty() || !r.unknown.empty()) code = 2;
    }
    for (auto& id : undo) { const bool ok = a.undo_art(id); std::printf("undo     %-14s %s\n", id.c_str(), ok ? "done" : "nothing imported"); if (!ok) code = 2; }
    if (!views) return code;
    int with_art = 0, total = 0, bad = 0, closed = 0; // closed: views of the shut case, which show no screen
    for (auto& e : a.games) {
        auto d = load_game(*e.info, e.rom, e.art, "", 1024);
        const int n = int(d->views.size());
        with_art += n > 1;
        std::printf("%-14s %d views  %s\n", e.info->id, n, e.art.c_str());
        for (int i = 0; i < n; i++, total++) {
            d->view = i;
            if (i || !d->warning.empty()) { d->warning.clear(); load_view_images(*d, e.art, 1024); }
            bool screen = false, picture = false;
            for (auto& it : d->views[i].items) { screen |= it.screen >= 0; picture |= !it.image.empty(); }
            closed += !screen && picture;
            if (d->warning.empty() && d->error.empty() && (screen || picture)) continue;
            bad++;
            std::printf("    %s: %s\n", d->views[i].name.c_str(), !d->error.empty() ? d->error.c_str() : !d->warning.empty() ? d->warning.c_str() : "nothing to see in this view");
        }
    }
    std::printf("%d games, %d with artwork, %d views (%d of the closed case), %d with problems\n", int(a.games.size()), with_art, total, closed, bad);
    return bad ? 1 : code;
}

const char* const kUsage =
    "BeepWatch [options] [game file]\n"
    "  Starts the game in that file. It can also be a link, beepwatch://play/gnw_dkong\n"
    "\n"
    "  --fullscreen         fill the display\n"
    "  --artwork FOLDER     also look there for artwork, for this run\n"
    "  --game NAME          a game of the library, such as gnw_dkong or dkong\n"
    "  --folder FOLDER      add a folder with games to the library\n"
    "  --data FOLDER        keep settings and saved games there\n"
    "  --theme light|dark|system\n"
    "  --version, --help\n"
    "  --                   what follows is a file, even if it starts with a dash\n"
    "\n"
    "Exit codes: 0 closed as usual, 1 the display or sound could not be opened,\n"
    "2 an option is wrong, 3 the game could not be started. See docs/LAUNCHING.md\n"
    "\n"
    "For tests: --snap FILE --after S --size WxH --scale N --second WxH@N --key S:NAME --touch --back-key --splash --time H:M:S\n"
    "  --check FOLDER [NAME...] --check-idle --render NAME --script FILE --seconds S --view NAME --wav FILE --back RRGGBB\n"
    "  --import PATH --import-as NAME --undo-artwork NAME --views --timing --stall MS --tap FILE\n";

int main(int argc, char** argv) {
    App a;
    std::string frames, snap, start, check_dir, pref, render_id, script, view, wav;
    float seconds = 10;
    std::vector<std::string> only, extra, imports, undo;
    std::string import_as;
    bool all_views = false, show_splash = false, check_idle = false;
    float frames_from = 2;
    int skipped = 0, missed = 0;
    float after = 3;
    int ww = 1180, wh = 800;
    float ui_scale = 0;
    std::vector<std::pair<float, std::string>> typed; // --key SECONDS:NAME, click@X,Y, move@X,Y, tap@X,Y, tap2@X,Y, pad@BUTTON or drop@PATH, for tests
    std::string art_folder, wrong;
    std::vector<std::string> plain; // no option: the game file, or games for --check
    bool fullscreen = false;
    for (int i = 1; i < argc; i++) {
        const std::string o = argv[i];
        const auto next = [&] { if (i + 1 < argc) return std::string(argv[++i]); wrong = o + " needs a value"; return std::string(); };
        if (o == "--") { while (++i < argc) plain.push_back(argv[i]); break; }
        if (o == "--folder") extra.push_back(next());
        else if (o == "--game") start = next();
        else if (o == "--data") pref = next();
        else if (o == "--snap") snap = next();
        else if (o == "--after") after = float(std::atof(next().c_str()));
        else if (o == "--size") std::sscanf(next().c_str(), "%dx%d", &ww, &wh);
        else if (o == "--key") { const auto v = next(); const auto p = v.find(':'); if (p != std::string::npos) typed.push_back({float(std::atof(v.c_str())), v.substr(p + 1)}); }
        else if (o == "--second") { int sw = 0, sh = 0; float k = 1, dpi = 160, own = 160; if (std::sscanf(next().c_str(), "%dx%d@%f/%f/%f", &sw, &sh, &k, &dpi, &own) >= 2) second_fake(sw, sh, k, dpi, own); } // and how fine it is, and the main one
        else if (o == "--scale") ui_scale = float(std::atof(next().c_str())); // as if the display had this one
        else if (o == "--cut") { SDL_FRect c{}; float r = 0; std::sscanf(next().c_str(), "%f,%f,%f,%f/%f", &c.x, &c.y, &c.w, &c.h, &r); a.cuts = {c}; a.corner = r; } // a camera there, and round corners
        else if (o == "--keyboard") { if (!keyboard_test(next())) std::fprintf(stderr, "--keyboard mac|pc,ansi|iso|jis,us|gb|de|fr\n"); }
        else if (o == "--touch") a.as_touch = true, a.show_keys = false;
        else if (o == "--back-key") a.back_key = true;
        else if (o == "--timing") a.timing = true;
        else if (o == "--theme") { const auto v = next(); a.mode_fixed = true; a.mode = v == "light" ? Mode::Light : v == "dark" ? Mode::Dark : Mode::System; }
        else if (o == "--stall") a.stall = std::atoi(next().c_str());
        else if (o == "--time") { int h = 0, m = 0, s = 0; std::sscanf(next().c_str(), "%d:%d:%d", &h, &m, &s); a.test_time = h * 3600 + m * 60 + s; }
        else if (o == "--tap") a.tap = std::fopen(next().c_str(), "wb");
        else if (o == "--import") imports.push_back(next());
        else if (o == "--import-as") import_as = next();
        else if (o == "--undo-artwork") undo.push_back(next());
        else if (o == "--views") all_views = true;
        else if (o == "--splash") show_splash = true;
        else if (o == "--frames-from" && i + 1 < argc) frames_from = float(std::atof(argv[++i]));
        else if (o == "--check-idle") check_idle = true;
        else if (o == "--frames") frames = next(); // for tests: a folder for every picture drawn, with its time
        else if (o == "--check") check_dir = next();
        else if (o == "--render") render_id = next();
        else if (o == "--script") script = next();
        else if (o == "--seconds") seconds = float(std::atof(next().c_str()));
        else if (o == "--back") a.back = Uint32(std::strtoul(next().c_str(), nullptr, 16));
        else if (o == "--view") view = next();
        else if (o == "--wav") wav = next();
        else if (o == "--fullscreen") fullscreen = true;
        else if (o == "--artwork") art_folder = next();
        else if (o == "--help" || o == "-h") { launch::print(stdout, kUsage); return launch::kDone; }
        else if (o == "--version") { launch::print(stdout, std::string("Beep & Watch ") + kVersion + "\n"); return launch::kDone; }
        else if (o.rfind("-psn_", 0) == 0) {} // from the Finder of older Macs
        else if (o.size() > 1 && o[0] == '-') wrong = "unknown option " + o;
        else plain.push_back(o);
    }
    if (!check_dir.empty()) only.swap(plain);
    if (plain.size() > 1 || (!plain.empty() && !start.empty())) wrong = "only one game can be started at a time";
    if (!wrong.empty()) { launch::print(stderr, "BeepWatch: " + wrong + "\n\n" + kUsage); return launch::kUsage; }
    if (!plain.empty()) start = plain[0].empty() ? " " : plain[0]; // an empty name is a mistake of the front end, not a wish for the library
    if (!start.empty()) launch::request(start);
#ifndef __ANDROID__ // there the display may be known already, with its own size
    if (const auto two = second_info(); two.w > 0) second_sizes({ww, wh, 0, 0, ui_scale > 0 ? ui_scale : 1}, {two.w, two.h, 0, 0, two.scale}, "AYN Thor"); // simulated: the real sizes of a Thor if the resolutions are its own
#endif
    const bool art_job = !imports.empty() || !undo.empty() || all_views;
    back_key_there(a.back_key);
    a.in_test = !snap.empty();
    if (a.test_time >= 0) Runner::shift = a.test_time - Runner::local_time() % 86400;
    const bool hidden = art_job || !snap.empty() || !check_dir.empty() || !render_id.empty();
    if (hidden) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy"), SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0"); // fingers are handled as fingers
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2"); // a stray swipe does not leave the game
    SDL_SetAppMetadata("Beep & Watch", kVersion, "app.beepwatch");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) { std::fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    if (SDL_Rect room; !hidden && SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &room)) { // small screens: leave space for the title bar and frame
        ww = std::min(ww, std::max(480, room.w - 24));
        wh = std::min(wh, std::max(420, room.h - 48));
    }
    if (!SDL_CreateWindowAndRenderer("Beep & Watch", ww, wh, kWindowFlags | (fullscreen && !hidden ? SDL_WINDOW_FULLSCREEN : SDL_WindowFlags(0)), &a.window, &a.r)) {
        std::fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    set_window_icon(a.window);
    SDL_SetWindowMinimumSize(a.window, 480, 420);
    SDL_SetRenderVSync(a.r, 1);
    a.g = std::make_unique<Gfx>(a.r);
    a.logo = std::make_shared<Logo>(a.r);
    if (pref.empty()) {
        char* p = SDL_GetPrefPath(nullptr, "BeepWatch");
        a.pref = p ? p : "./";
        SDL_free(p);
#ifndef GW_MOBILE
        if (!hidden && !adopt_old_data(a.pref)) a.say("Your settings and saves of Crystal32, the old name of this app, could not be copied.");
#endif
    } else a.pref = pref + "/";
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(a.pref + "thumbs"), ec);
    std::filesystem::create_directories(std::filesystem::u8path(a.pref + "states"), ec);
    a.load_settings();
    if (a.tour == ui::App::Tour::Art) a.save_settings(); // closed in between, the first start goes on with it
    a.controls.load(a.pref + "controls.txt");
    a.apply_mode();
#ifdef __ANDROID__
    android_start(a);
#endif
#ifdef GW_IOS
    ios_start(a);
#endif
    a.worker = std::make_unique<Worker>(false, SDL_GetSystemRAM() >= 3000 && SDL_GetNumLogicalCPUCores() >= 4 ? 2 : 1);
    a.importer = std::make_unique<Worker>(false);
    a.away = std::make_unique<Away>();
    a.loader = std::make_unique<Worker>(true);
    a.load_packs();
    if (!art_folder.empty()) for (auto& [id, z] : App::scan({art_folder})) if (!z.second.empty()) a.extra_art[id] = z.second;
    int iw = 0, ih = 0;
    SDL_GetRenderOutputSize(a.r, &iw, &ih);
    a.w = float(iw); a.h = float(ih); a.window_w = a.w; a.window_h = a.h;
    a.load_index();
    if (!extra.empty()) { // command line: scan now
        for (auto& f : extra) if (std::find(a.folders.begin(), a.folders.end(), f) == a.folders.end()) a.folders.push_back(f);
        a.rescan();
    } else if (!a.folders.empty()) a.rescan_later(0, false);

    int code = 0;
    if (art_job) code = artwork(a, imports, import_as, undo, all_views);
    if (art_job && snap.empty() && check_dir.empty() && render_id.empty()) {}
    else if (!render_id.empty()) code = render(a, render_id, script, seconds, view, snap, wav);
    else if (!check_dir.empty()) code = check(a, check_dir, only);
    else {
        LibraryScreen lib(a);
        if (!hidden) a.updates_start();
        std::unique_ptr<PlayScreen> play;
        a.mark((std::string("ready to draw, ") + (SDL_GetRendererName(a.r) ? SDL_GetRendererName(a.r) : "?")).c_str());
        std::vector<SDL_Gamepad*> pads;
        int stick[2] = {};
#ifndef GW_MOBILE
        SDL_StartTextInput(a.window);
#endif
        bool finding = false;  // a file from outside is being looked at
        bool used = false;     // something was opened already, so the app is more than the player of one game
        float left_at = -9;    // Android: when the app went back to the one that had started the game
        float t = 0;
        int asked = 0;         // counts what came in, as a later one replaces an earlier one
        if (!show_splash) show_splash = start.empty() && !hidden;
        auto splash = show_splash ? std::make_unique<Splash>() : nullptr;
        if (splash) a.page_in = -1;
        a.where = [&] { return splash && !splash->gone() ? "splash" : play ? play->page() : lib.page(); };
        uint64_t last = SDL_GetTicksNS();
        const uint64_t begun = last;
        // SDL tells only watchers about going to and coming from the background and about little memory; these events are never in the queue.
        // Android may also end the app any time after the first, so the game is saved right then.
        static App* app = &a;
        static std::atomic<bool> away{false}; // iOS: nothing may be drawn, and the app is stopped soon
        away = false;
        static std::atomic<bool> low{false}; // little memory: for the next round, as this may come in the middle of a picture
        low = false;
        struct Watch { static bool SDLCALL saved(void* p, SDL_Event* e) {
            auto& play = *static_cast<std::unique_ptr<PlayScreen>*>(p);
            if ((e->type == SDL_EVENT_WILL_ENTER_BACKGROUND || e->type == SDL_EVENT_DID_ENTER_FOREGROUND) && play) play->event(*e);
            else if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND) { PlayScreen::forget(*app); }
            if (e->type == SDL_EVENT_LOW_MEMORY) low = true;
            if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND) app->redraw(60); // the system may still be replacing the window
#ifdef GW_IOS
            if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND) { away = true; app->save_settings(); }
            if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND) {
                if (away && !play && !app->scanning) app->rescan_later(0, false); // files may have been added meanwhile
                away = false;
            }
#endif
            return true;
        } };
        SDL_AddEventWatch(Watch::saved, &play);
        bool run = true, visible = true, lifted = false, idle = false;
        int drawn = 0, shown = 0; // --timing: pictures in the last 10 s
        float counted = 0;
        SDL_Surface* before = nullptr; // --check-idle: the picture on the screen
        std::vector<std::pair<float, SDL_Event>> held;
        std::vector<std::pair<float, Touch>> lifts;
        std::vector<std::pair<float, int>> pad_ups;
        SDL_Joystick* vpad = nullptr;
        std::vector<std::string> drops; // several files dropped together arrive one by one
        SDL_Rect room{0, 0, iw, ih}; // the part of the window that is free of rounded corners and the camera
        const auto open = [&](const Entry& g) {
            a.notice.clear();
            if (play && play->is(g.info) && !play->broken()) return; // asked for again: just carry on
            play.reset();      // saves it
            used = true;
            a.last_game = g.info->id;
            a.worker->hold(true); // library pictures can wait
            a.mark("game opening");
            play = std::make_unique<PlayScreen>(a, g);
            lib.rested();
            SDL_SetWindowTitle(a.window, g.info->title);
            a.second_dirty = true;
            a.redraw();
#ifdef __ANDROID__
            SDL_StopTextInput(a.window);
#endif
        };
        const auto close = [&] { play.reset(); a.handed = false; a.worker->hold(false); a.save_settings(); a.second_dirty = true; a.redraw(); };
        // A game from outside: first by its name in the library, which needs no access to the file, then by what is in the file.
        const auto begin = [&](const std::string& what) {
            splash.reset();
            a.page_in = App::kPageIn;
            a.panel.reset();
            a.message.clear();
            left_at = -9;
#if defined(__ANDROID__)
            a.handed = true;
#elif !defined(GW_IOS) // which has no way to close an app
            a.handed = a.handed || (!used && t < 3);
#endif
            const auto w = launch::parse(what);
            const auto* info = launch::game_named(w.name);
            const int mine = ++asked;
            finding = false;
            code = 0;
            if (const auto* g = info ? a.entry(info->id) : nullptr) { open(*g); return; }
            finding = true;
            a.loader->post([&, w, info, mine] {
                const auto* g = launch::identify(w.path, info);
                const auto* named = info;
#ifdef __ANDROID__ // some addresses hold a number instead of the name
                if (!g && !info && w.path.rfind("content://", 0) == 0) named = launch::game_named(launch::parse("/" + android_name(w.path)).name);
#endif
                const std::string art = g ? launch::art_beside(w.path, g->id) : "";
                a.finish([&, w, g, named, art, mine] {
                    if (mine != asked) return;
                    finding = false;
                    a.redraw();
                    if (const auto* own = g ? a.entry(g->id) : named ? a.entry(named->id) : nullptr) { open(*own); return; }
                    if (g) { Entry e; e.info = g; e.rom = w.path; e.art = a.art_for(g->id, art); open(e); return; }
                    if (play || a.handed) close();
                    code = launch::kNoGame;
                    App::Panel p;
                    p.title = "This game could not be started";
                    if (named) p.lines = {std::string(named->title) + " is not in your library, and " + (w.path.empty() ? "a link cannot bring the file." : w.shown + " could not be read as this game."),
                        "Choose the folder with your games once, then start it again."};
                    else p.lines = {w.shown.empty() || w.shown == " " ? "No game was named." : w.shown + " is not a game that Beep & Watch knows, or it could not be read.",
                        "Game files have names like gnw_ball.zip. If yours is one, choose the folder it is in once, then start it again."};
                    p.choices = {{"Choose folder", [&a] { open_folder_dialog(a); }}, {"Close", [] {}}};
                    a.open_panel(std::move(p));
                });
            }, true);
        };
        // A file or link opened with the app. Artwork is imported as if dropped on the window.
        const auto opened_with = [&](const std::string& what) {
            const auto w = launch::parse(what);
            std::error_code e;
            const bool folder = std::filesystem::is_directory(std::filesystem::u8path(w.path), e);
            const auto zip = folder || !launch::may_open(w.path) ? std::nullopt : gw::Zip::open(w.path);
            if (folder || (zip && !gw::layout_name(*zip).empty())) drops.push_back(w.path); else launch::request(what);
        };
        auto handle = [&](SDL_Event e) {
#ifdef GW_IOS
            switch (e.type) { // positions within that part
            case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED:
                e.tfinger.x = (e.tfinger.x * iw - room.x) / room.w; e.tfinger.y = (e.tfinger.y * ih - room.y) / room.h;
                e.tfinger.dx *= float(iw) / room.w; e.tfinger.dy *= float(ih) / room.h;
                break;
            case SDL_EVENT_MOUSE_MOTION: e.motion.x -= room.x / SDL_GetWindowPixelDensity(a.window); e.motion.y -= room.y / SDL_GetWindowPixelDensity(a.window); break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: e.button.x -= room.x / SDL_GetWindowPixelDensity(a.window); e.button.y -= room.y / SDL_GetWindowPixelDensity(a.window); break;
            }
#endif
            switch (e.type) { // sticks never lie quite still: only when they count as pressed
            case SDL_EVENT_JOYSTICK_AXIS_MOTION: case SDL_EVENT_GAMEPAD_AXIS_MOTION: case SDL_EVENT_JOYSTICK_UPDATE_COMPLETE: case SDL_EVENT_GAMEPAD_UPDATE_COMPLETE:
            case SDL_EVENT_GAMEPAD_SENSOR_UPDATE: case SDL_EVENT_SENSOR_UPDATE: case SDL_EVENT_JOYSTICK_BATTERY_UPDATED: break;
            case SDL_EVENT_WINDOW_SHOWN: case SDL_EVENT_WINDOW_RESTORED: case SDL_EVENT_WINDOW_EXPOSED: case SDL_EVENT_WINDOW_FOCUS_GAINED: case SDL_EVENT_RENDER_TARGETS_RESET: case SDL_EVENT_RENDER_DEVICE_RESET: a.redraw(60); break;
            default: a.redraw();
            }
            switch (e.type) {
            case SDL_EVENT_QUIT: run = false; return;
            case SDL_EVENT_SYSTEM_THEME_CHANGED: a.apply_mode(); set_window_icon(a.window); return;
            case SDL_EVENT_JOYSTICK_ADDED: map_unknown(e.jdevice.which); return;
            case SDL_EVENT_GAMEPAD_ADDED: if (!SDL_GetGamepadFromID(e.gdevice.which)) if (auto* pad = SDL_OpenGamepad(e.gdevice.which)) {
                pads.push_back(pad);
#ifdef __ANDROID__
                map_triggers(pad);
                static std::string own;
                own = android_built_in_pad();
                built_in_pad = [](SDL_Gamepad* p) { return !own.empty() && own == std::to_string(SDL_GetGamepadVendor(p)) + ":" + std::to_string(SDL_GetGamepadProduct(p)); };
#endif
#ifndef GW_IOS // it may report one that nobody holds: wait until it is used
                if (!App::real_pad(e.gdevice.which)) return;
                a.last_pad = e.gdevice.which;
                a.keys_last = false;
#endif
                if (a.started) a.say(std::string(SDL_GetGamepadName(pad) ? SDL_GetGamepadName(pad) : "Controller") + " connected.");
            } return;
            case SDL_EVENT_GAMEPAD_REMOVED: if (auto* pad = SDL_GetGamepadFromID(e.gdevice.which)) {
                const bool real = App::real_pad(e.gdevice.which);
                pads.erase(std::remove(pads.begin(), pads.end(), pad), pads.end());
                SDL_CloseGamepad(pad);
                if (a.last_pad == e.gdevice.which) a.last_pad = 0;
                if (real) a.say("Controller disconnected.");
            } break;
            case SDL_EVENT_GAMEPAD_AXIS_MOTION: { // in menus the stick works like the D-pad
                if (std::abs(int(e.gaxis.value)) > kPress) a.keys_last = false;
                if ((play || lib.editing()) && !a.panel) break;
                const bool x = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX;
                if (!x && e.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTY) return;
                const int now = e.gaxis.value > 16000 ? 1 : e.gaxis.value < -16000 ? -1 : 0;
                if (now == stick[x]) return;
                stick[x] = now;
                if (!now) return;
                a.redraw();
                SDL_Event b{};
                b.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
                b.gbutton.which = e.gaxis.which; b.gbutton.down = true;
                b.gbutton.button = uint8_t(x ? (now > 0 ? SDL_GAMEPAD_BUTTON_DPAD_RIGHT : SDL_GAMEPAD_BUTTON_DPAD_LEFT) : (now > 0 ? SDL_GAMEPAD_BUTTON_DPAD_DOWN : SDL_GAMEPAD_BUTTON_DPAD_UP));
                if (!a.panel_event(b)) lib.event(b);
                return;
            }
            case SDL_EVENT_DROP_FILE: if (e.drop.data) { if (e.drop.windowID) drops.push_back(e.drop.data); else opened_with(e.drop.data); } return;
            case SDL_EVENT_WINDOW_MINIMIZED: case SDL_EVENT_WINDOW_OCCLUDED: visible = false; break;
            case SDL_EVENT_WINDOW_RESTORED: case SDL_EVENT_WINDOW_EXPOSED: visible = true; break;
            case SDL_EVENT_MOUSE_MOTION: case SDL_EVENT_MOUSE_BUTTON_DOWN: {
                const float k = SDL_GetWindowPixelDensity(a.window);
                a.mx = (e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.x : e.button.x) * k;
                a.my = (e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.y : e.button.y) * k;
                if (e.type == SDL_EVENT_MOUSE_MOTION) a.drag(1, a.mx, a.my, 0, e.common.timestamp, true);
                if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
                    const int of = a.arrives(0, 0, 0, a.mx, a.my);
                    if (of == a.page()) { a.clicked = a.pressed = true; a.click_page_ = of; a.lead_[0] = 0; a.press_begins(); a.drag(0, a.mx, a.my, of, e.common.timestamp, true); }
                }
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_UP: {
                const float k = SDL_GetWindowPixelDensity(a.window);
                a.mx = e.button.x * k; a.my = e.button.y * k;
                if (e.button.button == SDL_BUTTON_LEFT) {
                    const bool good = a.arrives(0, 0, 2, a.mx, a.my) == a.page() && a.lead_[0] == 0;
                    a.drag(2, a.mx, a.my, 0, e.common.timestamp, true);
                    if (a.lead_[0] == 0) { a.pressed = false; a.lead_[0] = -1; }
                    if (good) a.press_ends(); else a.outside_[0] = 0;
                }
                break;
            }
            case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED: {
                const int phase = e.type == SDL_EVENT_FINGER_DOWN ? 0 : e.type == SDL_EVENT_FINGER_MOTION ? 1 : 2, id = 1 + int(e.tfinger.fingerID % 500);
                const float x = e.tfinger.x * a.w, y = e.tfinger.y * a.h;
                if (phase == 0 && a.last_pad && !App::real_pad(a.last_pad)) a.last_pad = 0;
                const int of = a.arrives(0, id, phase, x, y);
                a.touch(id, phase, x, y, e.type == SDL_EVENT_FINGER_CANCELED ? -1 : of, e.common.timestamp);
                lifted |= phase == 2;
                break;
            }
            case SDL_EVENT_KEYMAP_CHANGED: a.second_dirty = true; break; // the letters in the keyboard guide
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN: a.keys_last = false; break;
            case SDL_EVENT_KEY_DOWN:
                a.keys_last = true;
                if (!play && !a.panel && !a.asks.empty() && e.key.scancode == SDL_SCANCODE_AC_BACK) { a.answer(""); return; }
                if (!play && !a.panel && a.asks.empty() && !lib.settings_open() && !lib.tour_back() && e.key.scancode == SDL_SCANCODE_AC_BACK) { SDL_MinimizeWindow(a.window); return; }
                if (e.key.scancode == SDL_SCANCODE_F2 && !e.key.repeat) { a.next_mode(); return; }
                if (e.key.scancode == SDL_SCANCODE_F11) { SDL_SetWindowFullscreen(a.window, !(SDL_GetWindowFlags(a.window) & SDL_WINDOW_FULLSCREEN)); return; }
                break;
            }
            if (e.type == SDL_EVENT_WILL_ENTER_BACKGROUND || e.type == SDL_EVENT_DID_ENTER_FOREGROUND) return; // see the watch
            if (splash && !splash->gone() && (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_FINGER_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)) { splash->skip(); a.clicked = false; return; }
            if (play && a.panel && play->panel_key(e)) return;
            if (a.panel_event(e)) return;
            if (play) play->event(e); else lib.event(e);
        };
        while (run) {
            a.clicked = false;
            if (lifted) { if (a.lead_[0] < 0) a.mx = a.my = -1; lifted = false; a.redraw(); }
            SDL_Event e;
            // Nothing new in the last round: wait for something to happen. A game is looked at often, so that its LCD never lags.
            if (idle && !hidden && SDL_WaitEventTimeout(&e, play ? 8 : 33)) handle(e);
            while (run && SDL_PollEvent(&e)) handle(e);
            if (!run) break; // on Android there is nothing left to draw on
            if (low.exchange(false)) { PlayScreen::forget(a); if (play) play->slim(); } // not loaded ahead again until another game is highlighted
            if (a.dismissed && a.dismissed == a.modal.id) { if (a.panel) a.leave_panel(); else if (play) play->leave(); else lib.leave(); }
            a.dismissed = 0;
            if (!a.panel && !(play ? play->in_menu() : lib.settings_open())) a.modal.id = 0;
            if (!drops.empty()) { a.dropped(drops); drops.clear(); }
            t = (SDL_GetTicksNS() - begun) / 1e9f;
            if (std::string what; launch::take(what)) begin(what);
            a.started = t > 2; // controllers found at the start are nothing new
            for (auto& [when, what] : typed) {
                if (when < 0 || t < when) continue;
                const bool longer = what.rfind("hold:", 0) == 0; // hold:NAME keeps it down for a second
                const std::string name = longer ? what.substr(5) : what;
                const float down = longer ? 1.f : .2f;
                SDL_Event k{};
                float cx = 0, cy = 0;
                if (std::sscanf(name.c_str(), "click@%f,%f", &cx, &cy) == 2) {
                    k.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                    k.button.button = SDL_BUTTON_LEFT;
                    k.button.down = true;
                    k.button.x = cx; k.button.y = cy;
                    handle(k);
                    held.push_back({t + down, k});
                    when = -1;
                    continue;
                }
                if (std::sscanf(name.c_str(), "move@%f,%f", &cx, &cy) == 2) { k.type = SDL_EVENT_MOUSE_MOTION; k.motion.x = cx; k.motion.y = cy; handle(k); when = -1; continue; }
                if (std::sscanf(name.c_str(), "tap@%f,%f", &cx, &cy) == 2) { // a finger on the window
                    k.type = SDL_EVENT_FINGER_DOWN; k.tfinger.fingerID = 7; k.tfinger.x = cx / a.w; k.tfinger.y = cy / a.h;
                    handle(k);
                    held.push_back({t + down, k});
                    when = -1;
                    continue;
                }
                if (name == "away" || name == "back" || name == "low") { // as SDL reports it on Android
                    SDL_Event l{};
                    l.type = name == "away" ? SDL_EVENT_WILL_ENTER_BACKGROUND : name == "low" ? SDL_EVENT_LOW_MEMORY : SDL_EVENT_DID_ENTER_FOREGROUND;
                    Watch::saved(&play, &l);
                    when = -1;
                    continue;
                }
                if (name == "spots") { std::printf("SPOTS %s:%s\n", start.c_str(), play ? play->spots().c_str() : ""); std::fflush(stdout); when = -1; continue; }
                if (name == "menuopen" && play) { std::printf("%s\n", play->menu_where().c_str()); when = -1; continue; }
                if (name == "tour") { std::printf("%s\n", lib.tour_test().c_str()); when = -1; continue; }
                if (name.rfind("helpertest", 0) == 0) { std::printf("%s: %s\n", play ? start.c_str() : "list", (play ? play->helper_test() : lib.helper_test(name.size() > 11 ? name.substr(11) : "")).c_str()); std::fflush(stdout); when = -1; continue; }
                if (name == "bodies") { std::printf("%s: %s\n", start.c_str(), play ? play->bodies().c_str() : "no game"); std::fflush(stdout); when = -1; continue; }
                if (name == "sizes") { std::printf("%s: %s\n", start.c_str(), play ? play->sizes().c_str() : "no game"); std::fflush(stdout); when = -1; continue; }
                if (name == "heldtest") { std::printf("%s: %s\n", start.c_str(), play ? play->held_test().c_str() : "no game"); std::fflush(stdout); when = -1; continue; }
                if (name == "where") { std::printf("%s%s\n", (play ? play->where() : lib.where()).c_str(), a.panel ? (" panel:" + a.panel->title).c_str() : ""); std::fflush(stdout); when = -1; continue; }
                if (name == "scrolled") { std::printf("%.3f %.1f\n", double(t), double(play ? play->scrolled() : lib.scrolled())); std::fflush(stdout); when = -1; continue; }
                if (name == "versions" && play) { std::printf("%s %s\n", start.c_str(), play->versions_test().c_str()); std::fflush(stdout); when = -1; continue; }
                if (name == "aroundtest" && play) { std::printf("%s %s\n", start.c_str(), play->around_test().c_str()); std::fflush(stdout); when = -1; continue; }
                if (name == "menutest") { std::printf("%s: %s\n", start.empty() ? "library" : start.c_str(), (play ? play->menu_test() : lib.menu_test()).c_str()); std::fflush(stdout); when = -1; continue; }
                if (std::sscanf(name.c_str(), "drag@%f,%f", &cx, &cy) == 2) { // drag@X,Y>X,Y: press at the first, let go at the second
                    float ex = cx, ey = cy;
                    if (const auto at = name.find('>'); at != std::string::npos) std::sscanf(name.c_str() + at, ">%f,%f", &ex, &ey);
                    k.type = SDL_EVENT_MOUSE_BUTTON_DOWN; k.button.button = SDL_BUTTON_LEFT; k.button.down = true; k.button.x = cx; k.button.y = cy;
                    handle(k);
                    k.type = SDL_EVENT_MOUSE_MOTION; k.motion.x = ex; k.motion.y = ey;
                    handle(k);
                    k = {}; k.type = SDL_EVENT_MOUSE_BUTTON_DOWN; k.button.button = SDL_BUTTON_LEFT; k.button.x = ex; k.button.y = ey;
                    held.push_back({t + down, k});
                    when = -1;
                    continue;
                }
                if (int h = 0, m = 0, s = 0; std::sscanf(name.c_str(), "time@%d:%d:%d", &h, &m, &s) == 3) { Runner::shift = Runner::shift + h * 3600 + m * 60 + s - Runner::local_time() % 86400; when = -1; continue; } // as in another time zone
                if (name == "inputtest") { std::printf("%s: %s\n", start.c_str(), play ? play->input_test().c_str() : "no game"); std::fflush(stdout); when = -1; continue; }
                if (name == "touchtest") { std::printf("%s: %s\n", start.c_str(), play ? play->touch_test().c_str() : "no game"); std::fflush(stdout); when = -1; continue; }
                if (name.rfind("drop@", 0) == 0) {
                    drops.push_back(name.substr(5));
                    when = -1;
                    continue;
                }
                if (name.rfind("pad@", 0) == 0) { // a virtual controller, through SDL's own path
                    if (!vpad) {
                        SDL_VirtualJoystickDesc desc;
                        SDL_INIT_INTERFACE(&desc);
                        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
                        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
                        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
                        if (name == "pad@xbox") desc.vendor_id = 0x045e, desc.product_id = 0x028e;
                        else if (name == "pad@xboxone") desc.vendor_id = 0x045e, desc.product_id = 0x02ea;
                        else if (name == "pad@ps4") desc.vendor_id = 0x054c, desc.product_id = 0x09cc;
                        else if (name == "pad@playstation") desc.vendor_id = 0x054c, desc.product_id = 0x0ce6;
                        else if (name == "pad@switch") desc.vendor_id = 0x057e, desc.product_id = 0x2009;
                        vpad = SDL_OpenJoystick(SDL_AttachVirtualJoystick(&desc));
                        if (!vpad) SDL_Log("virtual controller: %s", SDL_GetError());
                    }
                    const std::string b = name.substr(4);
                    if (b == "connect" || b == "xbox" || b == "xboxone" || b == "ps4" || b == "playstation" || b == "switch") {}
                    else if (b == "remove") { const auto id = SDL_GetJoystickID(vpad); SDL_CloseJoystick(vpad); vpad = nullptr; SDL_DetachVirtualJoystick(id); }
                    else if (b.size() > 1 && (b.back() == '+' || b.back() == '-')) { // an axis, such as lefttrigger+
                        const int axis = SDL_GetGamepadAxisFromString(b.substr(0, b.size() - 1).c_str());
                        static int n = 0; // never twice the same, like a real one
                        const int v = 32000 - n++ % 8 * 64;
                        SDL_SetJoystickVirtualAxis(vpad, axis, Sint16(b.back() == '+' ? v : -v));
                        pad_ups.push_back({t + down, -1 - axis});
                    } else if (b == "stickright") { SDL_SetJoystickVirtualAxis(vpad, SDL_GAMEPAD_AXIS_LEFTX, 32000); pad_ups.push_back({t + down, -1 - SDL_GAMEPAD_AXIS_LEFTX}); }
                    else {
                        const int id = SDL_GetGamepadButtonFromString(b.c_str());
                        SDL_SetJoystickVirtualButton(vpad, id, true);
                        pad_ups.push_back({t + down, id});
                    }
                    when = -1;
                    continue;
                }
                if (int d = 0, phase = 0, id = 0; std::sscanf(name.c_str(), "touch@%d,%d,%d,%f,%f", &d, &phase, &id, &cx, &cy) == 5) { // touch@DISPLAY,PHASE,FINGER,X,Y: 0 the window, 1 the other; 0 down, 1 move, 2 up
                    const uint64_t then = begun + uint64_t(double(when) * 1e9); // not when this round came to it
                    if (d == 1) second_fake_touch({phase, id, cx, cy, -1, then});
                    else { k.common.timestamp = then; k.type = phase == 0 ? SDL_EVENT_FINGER_DOWN : phase == 1 ? SDL_EVENT_FINGER_MOTION : cx < 0 ? SDL_EVENT_FINGER_CANCELED : SDL_EVENT_FINGER_UP; k.tfinger.fingerID = SDL_FingerID(id + 1); k.tfinger.x = cx / a.w; k.tfinger.y = cy / a.h; handle(k); }
                    when = -1;
                    continue;
                }
                if (std::sscanf(name.c_str(), "tap2@%f,%f", &cx, &cy) == 2) { // second display
                    second_fake_touch({0, 0, cx, cy});
                    lifts.push_back({t + down, {2, 0, cx, cy}});
                    when = -1;
                    continue;
                }
                k.type = SDL_EVENT_KEY_DOWN;
                k.key.scancode = SDL_GetScancodeFromName(name.c_str());
                k.key.key = SDL_GetKeyFromScancode(k.key.scancode, 0, false);
                k.key.down = true;
                handle(k);
                when = -1;
                held.push_back({t + down, k});
            }
            for (auto& [until, id] : pad_ups) if (until >= 0 && t >= until) {
                if (id < 0) SDL_SetJoystickVirtualAxis(vpad, -1 - id, 0); else SDL_SetJoystickVirtualButton(vpad, id, false);
                until = -1;
            }
            for (auto& [until, l] : lifts) if (until >= 0 && t >= until) { second_fake_touch(l); until = -1; }
            for (auto& [until, k] : held) {
                if (until < 0 || t < until) continue;
                if (k.type == SDL_EVENT_MOUSE_BUTTON_DOWN) { k.type = SDL_EVENT_MOUSE_BUTTON_UP; k.button.down = false; }
                else if (k.type == SDL_EVENT_FINGER_DOWN) k.type = SDL_EVENT_FINGER_UP;
                else { k.type = SDL_EVENT_KEY_UP; k.key.down = false; }
                handle(k);
                until = -1;
            }
            const uint64_t now = SDL_GetTicksNS();
            const float dt = (now - last) / 1e9f;
            last = now;
            a.run_finished();
            const uint64_t t_jobs = SDL_GetTicksNS();
            if (a.stall && play && int(t / 2) != int((t - dt) / 2)) SDL_Delay(uint32_t(a.stall));
            SDL_GetRenderOutputSize(a.r, &iw, &ih);
            const float scale = ui_scale > 0 ? ui_scale : std::max(.5f, SDL_GetWindowDisplayScale(a.window));
            SDL_Rect now_room{0, 0, iw, ih};
#ifdef __ANDROID__
            if (android_cuts(a.cuts, a.corner)) a.redraw();
#endif
#ifdef GW_IOS
            if (away) { SDL_Delay(16); continue; }
            SDL_SetRenderViewport(a.r, nullptr);
            SDL_FRect safe_part{0, 0, float(iw), float(ih)};
            if (SDL_Rect safe; SDL_GetRenderSafeArea(a.r, &safe) && safe.w > 0 && safe.h > 0) {
                now_room = safe;
                SDL_RectToFRect(&safe, &safe_part);
                if (play && play->full_height()) now_room.y = 0, now_room.h = ih;
            }
            SDL_SetRenderViewport(a.r, &now_room);
#endif
            if (a.handheld()) {
#ifdef GW_IOS
                a.turned = App::turns(float(iw), float(ih), safe_part, {}, scale);
#else
                a.turned = App::turns(float(iw), float(ih), {0, 0, float(iw), float(ih)}, a.cuts, scale);
#endif
            }
            if (std::memcmp(&room, &now_room, sizeof room) || a.w != float(room.w) || a.h != float(room.h) || a.s != scale) a.redraw();
            room = now_room;
            a.w = float(room.w); a.h = float(room.h);
            a.window_w = a.w; a.window_h = a.h;
            a.s = scale; a.window_s = scale;
            a.leave_second(play ? play->lets_go() : a.usual[0].beside == App::Beside::Apps && a.usual[1].beside == App::Beside::Apps);
            a.poll_second();
            a.settle();
            if (a.page_waits()) a.redraw();
            if (splash && !splash->tick(a, dt)) splash.reset();
            if (!splash && a.page_in < App::kPageIn) { a.page_in = play ? App::kPageIn : std::min(a.page_in + std::min(dt, .05f), App::kPageIn); a.second_dirty = true; a.redraw(); }
            if (!play && !splash && !finding) a.updates_tick();
            const bool news = play ? play->tick(dt) : lib.tick(dt), last_picture = !snap.empty() && t > after;
            idle = !news && !splash && !last_picture && !a.stall && a.redraws <= 0;
            if (a.redraws > 0) a.redraws--;
            if (a.timing && t >= counted + 10) { SDL_Log("drew %d pictures in %.0f s", drawn - shown, t - counted); shown = drawn; counted = t; }
            if (finding || t < left_at + 1.5f) { SDL_Delay(8); continue; } // leave the last picture, rather than show the library for a moment
            if (idle && !check_idle) { if (hidden) SDL_Delay(16); continue; }
            drawn += !idle;
            const Color around = play ? play->surround() : theme.back;
            SDL_SetRenderDrawColor(a.r, around.r, around.g, around.b, 255);
            SDL_RenderClear(a.r);
            const int drawn_page = a.page();
            if (play) play->frame(); else { a.with_panel([&] { lib.frame(dt); }); lib.second_frame(); } // already loads pictures behind the start screen
            if (splash) splash->draw(a);
            if (play && play->closed) {
                const bool back = play->left && a.handed;
                if (play->broken()) code = launch::kNoGame;
                close();
#ifdef __ANDROID__
                if (back) { left_at = t; android_leave(); continue; }
#else
                if (back) { run = false; continue; }
#endif
            }
            if (!lib.opened.empty() && !a.asks.empty() && !play) { a.answer(lib.opened); lib.opened.clear(); }
            if (!lib.opened.empty()) {
                a.handed = false;
                code = 0;
                if (const auto* g = a.entry(lib.opened)) open(*g);
                lib.opened.clear();
            }
            if (!play) SDL_SetWindowTitle(a.window, "Beep & Watch");
            if (!snap.empty() && t > after) { if (!save_png(a.r, snap)) code = 1; if (a.dual() && !second_fake_save(snap + ".second.png")) code = 1; run = false; }
            if (!frames.empty() && t > frames_from) {
                static int number = 0;
                char name[40];
                std::snprintf(name, sizeof name, "/%05d-%06.3f.png", number++, double(t));
                if (!save_png(a.r, frames + name) || (a.dual() && !second_fake_save(frames + name + ".second.png"))) code = 1;
            }
            if (check_idle) { // draw although nothing is new, and compare
                SDL_Surface* px = SDL_RenderReadPixels(a.r, nullptr);
                if (idle && before && px) {
                    int wrong = px->w != before->w || px->h != before->h || (a.dual() && a.second_dirty);
                    for (int y = 0; !wrong && y < px->h; y++) wrong = std::memcmp(static_cast<char*>(px->pixels) + y * px->pitch, static_cast<char*>(before->pixels) + y * before->pitch, size_t(px->w) * 4) != 0;
                    skipped++;
                    if (wrong) { missed++; std::printf("missed a change at %.2f s\n", t); }
                }
                SDL_DestroySurface(before);
                before = px;
            }
            const uint64_t t_draw = SDL_GetTicksNS();
            SDL_RenderPresent(a.r);
#ifdef __ANDROID__
            if (drawn == 1) android_shown();
#endif
            a.page_drawn_at(drawn_page);
            if (const uint64_t t_end = SDL_GetTicksNS(); a.timing && play && t_end - now > 50000000)
                SDL_Log("slow frame at %.2f s: background results %.0f ms, drawing %.0f ms, display %.0f ms", t, (t_jobs - now) / 1e6, (t_draw - t_jobs) / 1e6, (t_end - t_draw) / 1e6);
            if (!visible || hidden) SDL_Delay(16);
        }
        SDL_DestroySurface(before);
        if (check_idle) { std::printf("%d pictures drawn, %d left out, %d changes missed\n", drawn, skipped, missed); if (missed) code = 1; }
        a.where = nullptr;
        SDL_RemoveEventWatch(Watch::saved, &play);
        if (play && play->broken()) code = launch::kNoGame;
        play.reset();
        if (!hidden) a.save_settings();
        for (auto* p : pads) SDL_CloseGamepad(p);
        if (vpad) SDL_CloseJoystick(vpad);
    }
    a.stop = true;
    a.updates_stop();
    PlayScreen::forget(a);
    a.loader.reset(); // hands things to the importer
    a.importer.reset();
    a.worker.reset();
#ifdef __ANDROID__
    android_stop();
#endif
    a.done.clear();
    a.away.reset();
    a.games.clear();
    a.logo.reset();
    a.g.reset();
    SDL_DestroyRenderer(a.r);
    SDL_DestroyWindow(a.window);
    SDL_Quit();
    return code;
}
