// The play thread: quick taps, reset, saving, being away, and everything at once.
// gw-runner-test ROMDIR [game ...]   (uses no sound card; also meant for -fsanitize=thread)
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

int main(int argc, char** argv) {
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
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
                if (i) length &= c[i].tick - c[i - 1].tick >= uint64_t(Runner::kMinPress);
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
            const auto s1 = r.sound_state();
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
