// Finds which RAM cells hold the time of day, by running a handheld and watching.
// gw-clock ROMDIR [game ...] : prints app/clocks.inc entries; anything odd goes to stderr.
#include "../core/machine.h"
#include "../import/romset.h"
#include <cstdio>
#include <string>
#include <vector>
using namespace gw;

struct Group { int m1, dir, hour = 2; }; // `hour`: how many cells on the hours start
static int cell(const Group& g, int i) { return g.m1 + g.dir * i; }

int main(int argc, char** argv) {
    int bad = 0;
    for (auto* g : all_games()) {
        bool want = argc < 3;
        for (int i = 2; i < argc; i++) want |= std::string(argv[i]) == g->id;
        if (!want) continue;
        auto zip = Zip::open(std::string(argv[1]) + "/" + g->id + ".zip");
        std::string err;
        auto rs = zip ? load_romset(*g, *zip, err) : std::nullopt;
        if (!rs) continue;
        Machine m(*g);
        m.load(rs->rom, rs->melody);
        auto& ram = m.cpu().state().ram;
        const auto minute = [&] { m.run(32768 * 60); };
        const auto fail = [&](const char* why) { std::fprintf(stderr, "%s: %s\n", g->id, why); bad++; };
        m.run(32768 * 3);
        m.press(Action::Time, true); m.run(8192); m.press(Action::Time, false);
        m.run(32768 * 5);

        // minutes: a cell counting 0-9 once a minute, next to one counting 0-5 every ten
        const int n = 72;
        std::vector<std::vector<uint8_t>> log;
        for (int i = 0; i < n; i++) { log.emplace_back(ram, ram + 128); minute(); }
        std::vector<Group> found;
        for (int c = 0; c < 128; c++) {
            bool ones = true;
            for (int i = 0; i + 1 < n && ones; i++) ones = log[i][c] < 10 && log[i + 1][c] == (log[i][c] + 1) % 10;
            for (int dir : {-1, 1}) {
                if (!ones || c + dir * 5 < 0 || c + dir * 5 > 127) continue;
                bool tens = true;
                for (int i = 0; i + 1 < n && tens; i++) tens = log[i + 1][c + dir] == (log[i][c + dir] + (log[i][c] == 9)) % 6;
                if (tens) found.push_back({c, dir});
            }
        }
        if (found.empty()) { fail("no clock found"); continue; }

        // master: the copy that keeps counting during a game
        const auto idle = m.save();
        m.press(Action::GameA, true); m.run(8192); m.press(Action::GameA, false); m.run(32768 * 2);
        std::vector<int> t0, t1;
        for (auto& f : found) t0.push_back(ram[cell(f, 1)] * 10 + ram[f.m1]);
        std::vector<uint8_t> before(ram, ram + 128);
        minute();
        int master = -1, running = 0;
        for (size_t i = 0; i < found.size(); i++)
            if (ram[cell(found[i], 1)] * 10 + ram[found[i].m1] == (t0[i] + 1) % 60) { running++; if (master < 0) master = int(i); }
        if (master < 0) { fail("no copy runs during a game"); continue; }
        m.restore(idle);

        // which copy drives which: change one and see whether the other follows at the next minute
        if (running > 1) {
            for (size_t i = 0; i < found.size(); i++) {
                m.restore(idle);
                ram[cell(found[i], 1)] = (ram[cell(found[i], 1)] + 2) % 5;
                const int want_tens = ram[cell(found[i], 1)] + (ram[found[i].m1] == 9);
                minute();
                bool all = true;
                for (auto& f : found) all &= ram[cell(f, 1)] == want_tens;
                if (all) { master = int(i); break; }
            }
            m.restore(idle);
        }

        // hours: jump to :59 again and again, and note what the hour cells become
        const auto learn = [&](const Group& mg) {
            std::string hours;
            const char* hex = "0123456789abcdef";
            m.restore(idle);
            for (int h = 0; h < 25; h++) {
                for (auto& f : found) { ram[cell(f, 1)] = 5; ram[f.m1] = 9; }
                minute();
                const std::string now{hex[ram[cell(mg, mg.hour + 1)]], hex[ram[cell(mg, mg.hour)]]};
                if (ram[mg.m1] || ram[cell(mg, 1)]) return std::string();
                if (h == 24) return now == hours.substr(0, 2) ? hours : std::string();
                if (h > 0 && now == hours.substr(hours.size() - 2)) return std::string(); // the hour must move
                hours += now;
            }
            return hours;
        };
        std::string hours = learn(found[master]);
        for (size_t i = 0; i < found.size() && hours.empty(); i++) if (!(hours = learn(found[i])).empty()) master = int(i);
        if (hours.empty()) { found[master].hour = 4; hours = learn(found[master]); }
        for (size_t i = 0; i < found.size() && hours.empty(); i++) {
            found[i].hour = 4;
            if (!(hours = learn(found[i])).empty()) master = int(i);
        }
        if (hours.empty()) { fail("no copy with hours"); continue; }
        const Group mg = found[master];
        std::printf("    {\"%s\", %d, %d, %d, \"%s\"},\n", g->id, mg.m1, mg.dir, mg.hour, hours.c_str());
        std::fflush(stdout);
    }
    return bad != 0;
}
