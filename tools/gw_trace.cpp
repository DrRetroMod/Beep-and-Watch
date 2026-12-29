// Runs a game from an input script and prints one line per executed instruction,
// in the format tests/mame_trace.py asks MAME for. Used for accuracy checks.
//   gw-trace <game> <rom.zip> <script> <seconds> [audio.bin]
// script lines: <tick> <port> <mask> <0|1>   (1 = pressed)
#include "../core/machine.h"
#include "../import/romset.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>

int main(int argc, char** argv) {
    if (argc < 5) { std::fprintf(stderr, "usage: gw-trace game rom.zip script seconds [audio]\n"); return 2; }
    const auto* g = gw::find_game(argv[1]);
    auto zip = gw::Zip::open(argv[2]);
    std::string err = "cannot open zip";
    auto rs = g && zip ? gw::load_romset(*g, *zip, err) : std::nullopt;
    if (!rs) { std::fprintf(stderr, "%s: %s\n", argv[1], err.c_str()); return 1; }
    gw::Machine m(*g);
    if (!m.load(rs->rom, rs->melody)) { std::fprintf(stderr, "bad rom\n"); return 1; }

    struct Ev { uint64_t tick; int port, mask, on; };
    std::vector<Ev> ev;
    std::ifstream f(argv[3]);
    for (Ev e; f >> e.tick >> e.port >> e.mask >> e.on;) ev.push_back(e);

    m.cpu().on_step = [](const gw::Sm5xx::State& s) {
        std::printf("%x %x %x %x %x %x\n", s.pc, s.acc, s.c, s.bm, s.bl, s.w);
    };
    // MAME reads active-low buttons as held until its first input frame (1/60 s).
    // Real hardware does not; copy it here only so that traces line up.
    std::vector<Ev> boot;
    for (int i = 0; i < g->input_count; i++)
        if (g->inputs[i].active_low && g->inputs[i].action != gw::Action::Cheat) { m.set_input(i, true); boot.push_back({546, g->inputs[i].port, g->inputs[i].mask, 0}); }
    ev.insert(ev.begin(), boot.begin(), boot.end());
    const uint64_t end = uint64_t(std::atof(argv[4]) * 32768);
    std::vector<uint8_t> audio;
    size_t n = 0;
    for (uint64_t t = 0; t < end; t++) {
        for (; n < ev.size() && ev[n].tick <= t; n++)
            for (int i = 0; i < g->input_count; i++)
                if (g->inputs[i].port == ev[n].port && g->inputs[i].mask == ev[n].mask) m.set_input(i, ev[n].on);
        m.run(1, &audio);
    }
    if (argc > 5) std::ofstream(argv[5], std::ios::binary).write(reinterpret_cast<char*>(audio.data()), audio.size());
}
