// The play thread: quick taps, reset, saving, being away, and everything at once.
// gw-runner-test ROMDIR [--clocks | --restart | --press] [game ...]   (uses no sound card; also meant for -fsanitize=thread)
#include "../app/clock.h"
#include "../app/runner.h"
#include <chrono>
#include <cstring>
#include <ctime>
#include <random>
#include <string>
#ifndef _WIN32
#include <unistd.h>
#endif
using namespace ui;
using gw::Action;

static int bad = 0;
static void expect(bool ok, const char* game, const char* what) { if (!ok) { std::printf("%s: FAILED %s\n", game, what); bad++; } }
static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
static int find(const gw::GameInfo& g, Action a) { for (int i = 0; i < g.input_count; i++) if (g.inputs[i].action == a) return i; return -1; }

// Clocks kept at local time, through the play thread. `fresh` makes a machine that has just got its batteries.
template <class F> static void clocks(const gw::GameInfo& g, const F& fresh) {
    const char* id = g.id;
    const int time = find(g, Action::Time), start = find(g, Action::GameA);
    int left = -1;
    for (Action a : {Action::Left, Action::LUp, Action::Up}) if (left < 0) left = find(g, a);
    const auto at = [](int h, int m, int s) { Runner::shift = Runner::shift + h * 3600 + m * 60 + s - Runner::local_time() % 86400; };
    const auto tap = [](Runner& r, int i) { r.set_input(i, true); r.set_input(i, false); };
    const auto shown = [&](Runner& r) { const auto s = r.save(); auto m = fresh(); m->restore({s.begin() + 12, s.end()}); return (clock_minutes(*m) + 120) % 720; };
    const auto off = [&](Runner& r) { const int d = (shown(r) - int(Runner::local_time() % 86400 / 60) % 720 + 1440) % 720; return std::min(d, 720 - d); };
    std::vector<uint8_t> saved;
    {
        at(15, 7, 5);
        Runner r(fresh(), {}, false, nullptr, fresh());
        nap(500); tap(r, time); nap(2600);
        expect(off(r) == 0, id, "clock: the first start");
        at(23, 59, 57); nap(5000); // and on over midnight
        expect(off(r) == 0 && shown(r) == 0, id, "clock: another time zone, midnight");
        at(11, 59, 30); nap(1600);
        expect(off(r) == 0, id, "clock: before noon");
        tap(r, start); nap(1200);
        at(4, 20, 5); nap(1600);
        expect(off(r) <= 1, id, "clock: another time zone in a round");
        r.reset(); nap(500); tap(r, start); nap(2600);
        expect(off(r) <= 1, id, "clock: a game right after a restart");
        r.reset(); nap(500); tap(r, left); nap(500); tap(r, left); nap(500);
        if (const int set = shown(r); off(r) > 0) { tap(r, time); nap(2600); expect(std::abs(shown(r) - set) <= 1, id, "clock: set by hand"); }
        else { tap(r, time); nap(2600); expect(off(r) == 0, id, "clock: not set by hand"); }
        saved = r.save();
    }
    { at(18, 45, 10); Runner r(fresh(), saved, false, nullptr, fresh()); nap(200); expect(off(r) == 0, id, "clock: opened again"); }
    { at(18, 45, 10); Runner r(fresh(), {}, false, nullptr, fresh()); tap(r, time); nap(3500); expect(off(r) == 0, id, "clock: a button at once"); }
    { at(18, 45, 10); Runner r(fresh(), {}, false, nullptr, fresh(), false); nap(500); tap(r, time); nap(1800); expect(shown(r) == 0, id, "clock: left alone when switched off"); }
    Runner::shift = 0;
}

// Restart game: back to the time display from anywhere, with the alarm, the high score and the clock kept; then every game starts.
template <class F> static void returns(const gw::GameInfo& g, const F& fresh) {
    const char* id = g.id;
    constexpr int S = gw::Machine::kTickRate;
    const int time = find(g, Action::Time), alarm = find(g, Action::Alarm);
    const auto state = [&](gw::Machine& m) { std::vector<uint8_t> s(12); const long long now = std::time(nullptr); std::memcpy(&s[0], "GWS2", 4); std::memcpy(&s[4], &now, 8); const auto r = m.save(); s.insert(s.end(), r.begin(), r.end()); return s; };
    const auto machine = [&](const std::vector<uint8_t>& s) { auto m = fresh(); m->restore({s.begin() + 12, s.end()}); return m; };
    const auto tap = [&](gw::Machine& m, int i) { m.set_input(i, true); m.run(S * 3 / 10); m.set_input(i, false); m.run(S * 3 / 10); };
    // what is lit without a break while a button is held, or for a moment
    using Lit = std::vector<bool>;
    const auto lit = [&](gw::Machine& m, int button) {
        const auto s = m.save();
        if (button >= 0) { m.set_input(button, true); m.run(S * 4 / 10); }
        Lit all(gw::Machine::kMaxRows * gw::Machine::kMaxCols * 4, true);
        for (int t = 0; t < 12; t++) { m.run(S / 8); size_t n = 0; for (int x = 0; x < gw::Machine::kMaxRows; x++) for (int y = 0; y < gw::Machine::kMaxCols; y++) for (int z = 0; z < 4; z++, n++) all[n] = all[n] && m.segment_on(x, y, z); }
        if (button >= 0) m.set_input(button, false);
        m.restore(s);
        return all;
    };
    const auto start = [&] { auto m = fresh(); m->power_on(); m->run(S * 3); tap(*m, time); m->run(S * 3); set_clock(*m, 10 * 3600 + 27 * 60 + 20); m->run(S * 2); return m; };
    const auto to_start = [&](gw::Machine& from, bool follow, const char* what) {
        Runner r(fresh(), state(from), false, nullptr, fresh(), follow);
        r.to_start();
        int there = 0;
        for (int i = 0; i < 2000 && !there; i++) { nap(5); there = r.arrived(); }
        expect(there == 1, id, what);
        return machine(r.save());
    };
    // The digits of the time: what changes with it, and is the same however long the figures have been moving
    Lit digits;
    {
        std::vector<Lit> each;
        Lit steady;
        for (const int minute : {61, 754, 1000, 1319}) {
            Lit one;
            for (int i = 0; i < 10; i++) {
                auto m = start();
                m->run(S * i * 7 + S * i * i * 13 / 10); // no even steps: the figures repeat
                set_clock(*m, minute * 60 + 5);
                m->run(S * 2);
                const auto l = lit(*m, -1);
                if (steady.empty()) steady.assign(l.size(), true);
                if (one.empty()) one = l;
                for (size_t n = 0; n < l.size(); n++) if (l[n] != one[n]) steady[n] = false;
            }
            each.push_back(one);
        }
        digits.assign(steady.size(), false);
        int n = 0;
        for (size_t i = 0; i < steady.size(); i++) for (auto& e : each) if (steady[i] && e[i] != each[0][i] && !digits[i]) { digits[i] = true; n++; }
        if (n < 8) { std::printf("%s: only %d parts of digits\n", id, n); bad++; }
    }
    const auto day = [&](gw::Machine& m) { return clock_minutes(m); };
    int games = 0;
    for (Action a : {Action::GameA, Action::GameB}) {
        const int b = find(g, a);
        if (b < 0) continue;
        games++;
        auto m = start();
        const int at = day(*m);
        std::mt19937 rng(11 + games);
        tap(*m, b);
        for (int i = 0; i < 60; i++) { const int k = int(rng() % g.input_count); if (g.inputs[k].action < Action::GameA) { m->set_input(k, true); m->run(S / 8); m->set_input(k, false); } m->run(S / 3); }
        const auto n = to_start(*m, false, "restart from a round");
        const int off = (day(*n) - at + 1440) % 1440;
        expect(off <= 2, id, "restart: the clock is kept");
        // no round is running: like a unit that has only ever shown the time, at that time
        for (const int minute = day(*n); day(*n) == minute;) n->run(S); // both a few seconds into a minute
        n->run(S * 5);
        auto idle = start();
        set_clock(*idle, ((day(*n) + 120) % 1440) * 60 + 20);
        idle->run(S * 2);
        n->run(S * 2);
        int less = 1000; // Super Mario Bros. has a scene without the time among those it shows
        const auto at_rest = n->save();
        for (int i = 0; i < 8; i++, idle->run(S * 3), n->run(S * 3)) {
            const auto one = lit(*idle, -1), two = lit(*n, -1);
            int d = 0, on = 0;
            for (size_t x = 0; x < one.size(); x++) if (digits[x]) { d += one[x] != two[x]; on += one[x]; }
            if (on) less = std::min(less, d);
        }
        n->restore(at_rest);
        if (less) { std::printf("%s: %d parts of the time are wrong after %s\n", id, less, a == Action::GameA ? "Game A" : "Game B"); expect(false, id, "restart: the time is shown"); }
        for (Action q : {Action::GameA, Action::GameB}) if (const int w = find(g, q); w >= 0) {
            const auto s = n->save();
            tap(*n, w); n->run(S * 2);
            const auto played = lit(*n, -1);
            n->restore(s);
            n->run(S * 26 / 10);
            const auto waited = lit(*n, -1);
            n->restore(s);
            int d = 0;
            for (size_t i = 0; i < played.size(); i++) d += played[i] != waited[i];
            if (d < 3) { std::printf("%s: %s does nothing after a restart\n", id, q == Action::GameA ? "Game A" : "Game B"); if (std::strcmp(id, "gnw_gcliff") || q == Action::GameA) bad++; } // Gold Cliff's second button continues a round
        }
    }
    { auto m = start(); tap(*m, find(g, Action::GameA)); m->run(S * 5); const auto n = to_start(*m, true, "restart with the clock kept at local time"); // and the clock then says local time
      const int d = (day(*n) + 120 - int(Runner::local_time() % 86400 / 60) + 2880) % 720; expect(d <= 1 || d >= 719, id, "restart: local time"); }
    if (alarm >= 0) { auto m = start(); tap(*m, alarm); m->run(S); to_start(*m, false, "restart while the alarm is set"); }
    { auto m = start(); m->run(S * 100); to_start(*m, false, "restart from the time display"); }
    { auto m = fresh(); m->power_on(); m->run(S * 2); to_start(*m, true, "restart right after a reset"); }
    { // left, reset or saved in the middle of it
        auto m = start(); tap(*m, find(g, Action::GameA)); m->run(S * 4);
        const auto s = state(*m);
        { Runner r(fresh(), s, false, nullptr, fresh(), false); r.to_start(); nap(8); r.save(); }
        { Runner r(fresh(), s, false, nullptr, fresh(), false); r.to_start(); nap(8); r.reset(); nap(400); expect(!r.arrived(), id, "reset during a restart"); }
        { Runner r(fresh(), s, false, nullptr, fresh(), false); r.pause(true); r.to_start(); int there = 0; for (int i = 0; i < 2000 && !there; i++) { nap(5); there = r.arrived(); } expect(there == 1, id, "restart while paused"); }
    }
}

// Time and Alarm from the menu: what try_press() says has to be what the unit then does, and asking changes nothing.
template <class F> static void presses(const gw::GameInfo& g, const F& fresh) {
    const char* id = g.id;
    constexpr int S = gw::Machine::kTickRate;
    static const char* const names[] = {"free", "nothing", "ends"};
    const int time = find(g, Action::Time), alarm = find(g, Action::Alarm), start = find(g, Action::GameA);
    auto m = fresh(), spare = fresh();
    const auto tap = [&](int i) { m->set_input(i, true); m->run(S * 3 / 10); m->set_input(i, false); m->run(S * 2); };
    const auto lit = [&] { std::vector<bool> r; for (int x = 0; x < gw::Machine::kMaxRows; x++) for (int y = 0; y < gw::Machine::kMaxCols; y++) for (int z = 0; z < 4; z++) r.push_back(m->segment_on(x, y, z)); return r; };
    const auto on_display = [&] { const auto k = m->save(); const bool r = set_clock(*m, 7 * 3600 + 11 * 60).what == ClockFix::Shown; m->restore(k); return r; };
    bool may_ask = false; // the scenery moves in their alarm display, so that it cannot be told from a round
    for (const char* x : {"gnw_smb", "gnw_smbn", "gnw_climber", "gnw_climbern", "gnw_dkjr", "gnw_fireatk", "gnw_squish"}) may_ask |= !std::strcmp(id, x);
    std::string said;
    const auto ask = [&](Action a, const char* where, bool round) {
        if (find(g, a) < 0) return;
        const auto was = m->save();
        spare->restore(was);
        const auto what = try_press(*spare, a);
        expect(spare->save() == was, id, "asking changes nothing");
        said += std::string(" ") + (a == Action::Time ? "T" : "A") + where + "=" + names[int(what)];
        if (!round) { expect(what == Press::Free || (may_ask && !std::strcmp(where, "alarm")), id, (std::string("no question or message: ") + where).c_str()); return; }
        // and now for real
        m->run(S * 43 / 10); const auto p0 = lit(); m->restore(was);
        m->set_input(find(g, a), true); m->run(S * 3 / 10); m->set_input(find(g, a), false); m->run(S * 4);
        const bool other = lit() != p0, clock = a == Action::Time && on_display();
        m->restore(was);
        if (what == Press::Free) { // only right if the round was lost meanwhile: then nothing happens any more
            bool moves = false;
            for (int i = 0; i < 240; i++) { m->run(S / 8); moves |= lit() != p0; }
            m->restore(was);
            expect(!moves, id, (std::string("a round is running: ") + where).c_str());
        }
        if (what == Press::Nothing) expect((a == Action::Time || !other) && !clock, id, "said to do nothing");
        if (what == Press::EndsRound) expect(clock || a == Action::Alarm, id, "said to end the round");
    };
    m->run(S * 4);
    ask(Action::Time, "new", false); ask(Action::Alarm, "new", false);
    tap(time); m->run(S * 3);
    ask(Action::Time, "clock", false); ask(Action::Alarm, "clock", false);
    if (alarm >= 0) { const auto k = m->save(); tap(alarm); ask(Action::Time, "alarm", false); ask(Action::Alarm, "alarm", false); m->restore(k); }
    tap(start);
    int at = 2;
    for (int s : {3, 5, 8, 11, 15, 20, 25, 31, 38, 45}) { m->run(S * (s - at)); at = s; const auto w = std::to_string(s); ask(Action::Time, w.c_str(), true); ask(Action::Alarm, w.c_str(), true); }
    std::printf("%s:%s\n", id, said.c_str());
    std::fflush(stdout);
}

int main(int argc, char** argv) {
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    const bool only_clocks = argc > 2 && !std::strcmp(argv[2], "--clocks"), only_returns = argc > 2 && !std::strcmp(argv[2], "--restart"), only_presses = argc > 2 && !std::strcmp(argv[2], "--press");
    if (only_clocks || only_returns || only_presses) { argv[2] = argv[1]; argv++; argc--; }
    if (argc < 2 || !SDL_Init(SDL_INIT_AUDIO)) return 2;
    std::vector<std::string> games(argv + 2, argv + argc);
    if (games.empty()) games = {"gnw_ball", "gnw_dkong", "gnw_zelda"};
    for (auto& id : games) {
        const auto* g = gw::find_game(id);
        auto zip = gw::Zip::open(std::string(argv[1]) + "/" + id + ".zip");
        std::string err;
        const auto rs = g && zip ? gw::load_romset(*g, *zip, err) : std::nullopt;
        if (!rs) { std::printf("%s: cannot load\n", id.c_str()); return 2; }
        const auto fresh = [&] { auto m = std::make_unique<gw::Machine>(*g); m->load(rs->rom, rs->melody); return m; };
        const auto machine = [&](const std::vector<uint8_t>& saved) { auto m = fresh(); expect(m->restore({saved.begin() + 12, saved.end()}), id.c_str(), "restore"); return m; };
        presses(*g, fresh);
        if (only_presses) continue;
        returns(*g, fresh);
        if (only_returns) { std::printf("%s: restart done\n", id.c_str()); std::fflush(stdout); continue; }
        clocks(*g, fresh);
        if (only_clocks) { std::printf("%s: clocks done\n", id.c_str()); std::fflush(stdout); continue; }
        const auto stamp = [](const std::vector<uint8_t>& s) { long long t; std::memcpy(&t, &s[4], 8); return t; };
        const int start = find(*g, Action::GameA), time = find(*g, Action::Time);
        const auto& in = g->inputs[start];

        // An idle handheld with its clock running
        auto idle = fresh();
        idle->run(32768 * 3);
        idle->press(Action::Time, true); idle->run(8192); idle->press(Action::Time, false);
        idle->run(32768 * 5);
        std::vector<uint8_t> state(12);
        const long long now = std::time(nullptr), before = now - 2 * 3600;
        std::memcpy(&state[0], "GWS2", 4);
        std::memcpy(&state[4], &before, 8);
        const auto raw = idle->save();
        state.insert(state.end(), raw.begin(), raw.end());

        // The shortest press must start a game, whenever it comes: just switched on, and showing the time
        auto on = fresh();
        on->run(32768 * 4);
        for (const auto* from : {on.get(), idle.get()}) for (Action a : {Action::GameA, Action::GameB}) {
            const int button = find(*g, a);
            if (button < 0) continue;
            const auto play = [&](int length, int wait) { // the LCD every 1/32 s
                auto m = fresh();
                m->restore(from->save());
                m->run(wait);
                std::vector<bool> lcd;
                m->set_input(button, length > 0);
                m->run(length); m->set_input(button, false); m->run(8192 * 2 - length);
                for (int t = 0; t < 64; t++) {
                    m->run(1024);
                    for (int x = 0; x < gw::Machine::kMaxRows; x++) for (int y = 0; y < gw::Machine::kMaxCols; y++) for (int z = 0; z < 4; z++) lcd.push_back(m->segment_on(x, z, y) || m->segment_on(x, y % 4, z));
                }
                return lcd;
            };
            for (int i = 0; i < 8; i++) {
                const int wait = i * 4233;
                const auto nothing = play(0, wait);
                if (play(16384, wait) != nothing) expect(play(Runner::min_press(a), wait) != nothing, id.c_str(), a == Action::GameA ? "a quick tap on Game A" : "a quick tap on Game B");
            }
        }

        std::vector<uint8_t> saved;
        {
            Runner r(fresh(), state, false, nullptr);
            const auto s = r.save();
            const int gone = (clock_minutes(*machine(s)) - clock_minutes(*idle) + 1440) % 720;
            expect(std::abs(gone - (stamp(s) - before) / 60) <= 1, id.c_str(), "clock after two hours closed");

            // Pressed and released before the thread can have looked: must still count, and start the game
            expect(advance_clock(*machine(s), 0) >= 0, id.c_str(), "clock running");
            // (measured in the machine's own time, so a busy computer cannot upset it)
            r.changes();
            r.set_input(start, true); r.set_input(start, false);
            r.set_input(start, true); r.set_input(start, false);
            for (int i = 0; i < 1000 && r.changes().size() < 4; i++) nap(10);
            nap(100); // anything beyond the four would be wrong too
            const auto c = r.changes();
            bool order = c.size() == 4, length = order;
            for (size_t i = 0; i < c.size(); i++) {
                order &= c[i].input == start && c[i].down == (i % 2 == 0);
                if (i) length &= c[i].tick - c[i - 1].tick >= uint64_t(c[i - 1].down ? Runner::min_press(Action::GameA) : Runner::kMinRelease);
            }
            expect(order, id.c_str(), "two quick taps stay two");
            expect(length, id.c_str(), "each press and each release lasts long enough");
            expect(!r.look().pressed(in.port, in.mask), id.c_str(), "released afterwards");
            auto game = machine(r.save());
            auto same = machine(s);
            same->run(int(game->ticks() - same->ticks()));
            expect(std::memcmp(game->cpu().state().ram, same->cpu().state().ram, 128) != 0, id.c_str(), "Game A reached the game");

            // A held button is dropped by release_all, at once
            r.set_input(time, true); nap(60);
            r.release_all();
            const auto& t = g->inputs[time];
            expect(!r.look().pressed(t.port, t.mask), id.c_str(), "release_all");

            // Away for a while: nothing runs, then the clock catches up
            r.pause(true); nap(20);
            const auto p0 = r.save(); nap(4200);
            const auto p1 = r.save();
            expect(p0 == p1, id.c_str(), "nothing moves while paused");
            r.pause(false); nap(100);
            const auto p2 = r.save();
            expect(stamp(p2) >= stamp(p1) , id.c_str(), "time stamp goes forward");
            const int m1 = clock_minutes(*machine(p1)), m2 = clock_minutes(*machine(p2));
            expect(std::abs((m2 - m1 + 1440) % 720 - (stamp(p2) - stamp(p1)) / 60) <= 1, id.c_str(), "clock after being away");

            // Coming and going must not count as a sound card running dry, nor make the sound lag
            nap(300);
            const auto s0 = r.sound_state();
            for (int i = 0; i < 6; i++) { r.pause(true); nap(i == 5 ? 4200 : 250); r.pause(false); nap(250); }
            auto s1 = r.sound_state();
            for (int i = 0; i < 40; i++) { nap(10); s1.reserve += r.sound_state().reserve; } // it goes up and down with every block the card takes
            s1.reserve /= 41;
            std::printf("%s: reserve %.0f -> %.0f ms, wanted %.0f -> %.0f ms, starved %d -> %d\n", id.c_str(), s0.reserve * 1000, s1.reserve * 1000, s0.target * 1000, s1.target * 1000, s0.starved, s1.starved);
            expect(s1.starved == s0.starved && s1.target == s0.target, id.c_str(), "pauses are not starvation");
            expect(s1.reserve > .01 && s1.reserve < s1.target + .04, id.c_str(), "sound reserve after pauses");
            const uint64_t t0 = machine(r.save())->ticks(); nap(200);
            expect(machine(r.save())->ticks() > t0, id.c_str(), "running after pauses");

            // Everything at once
            std::mt19937 rng(5);
            for (int i = 0; i < 1500; i++) {
                r.set_input(int(rng() % g->input_count), rng() & 1);
                r.look();
                r.volume = (rng() % 10) / 10.f;
                if (i % 50 == 0) saved = r.save();
                if (i % 200 == 0) r.release_all();
                if (i % 300 == 0) { r.pause(true); r.pause(false); }
                nap(1);
            }
        }
#ifndef _WIN32
        { // Really running dry must still be noticed: a full pipe on the sound copy holds the thread up
            int fd[2];
            if (pipe(fd)) return 2;
            std::FILE* tap = fdopen(fd[1], "wb");
            std::atomic<bool> drain{true}, stop{false};
            std::thread reader([&] { char b[4096]; while (!stop) { if (!drain) nap(5); else if (read(fd[0], b, sizeof b) <= 0) break; } });
            {
                Runner r(fresh(), {}, false, tap);
                nap(400);
                const auto s0 = r.sound_state();
                drain = false; nap(1500); drain = true; nap(400);
                const auto s1 = r.sound_state();
                std::printf("%s: held up: wanted %.0f -> %.0f ms, starved %d -> %d\n", id.c_str(), s0.target * 1000, s1.target * 1000, s0.starved, s1.starved);
                expect(s1.starved > s0.starved && s1.target > s0.target, id.c_str(), "real starvation raises the reserve");
            }
            std::fclose(tap); // lets the reader finish
            stop = true;
            reader.join();
            close(fd[0]);
        }
#endif
        for (int i = 0; i < 10; i++) { Runner quick(fresh(), saved, false, nullptr); if (i & 1) nap(5); } // opened and closed at once
        std::printf("%s: done\n", id.c_str());
    }
    std::printf("%s\n", bad ? "FAILED" : "all passed");
    SDL_Quit();
    return bad != 0;
}
