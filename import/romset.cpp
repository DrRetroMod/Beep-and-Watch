#include "romset.h"
namespace gw {
// Music ROMs that MAME listed from 0.200 on and has replaced since (ROM_LOAD lines of its hh_sm510.cpp)
static constexpr uint32_t kOlderMusic[] = {
    0x2619224e,             // Black Jack
    0x3a281b0f,             // Zelda
    0xc99d7998, 0x7c49a3a3, // Climber, both
    0xaadc22a1,             // Balloon Fight
    0x99fbf76a,             // Donkey Kong Jr. (Panorama Screen)
    0x883931c2,             // Mario's Bombs Away
};

std::optional<RomSet> load_romset(const GameInfo& g, const Zip& zip, std::string& error, const std::string& file) {
    RomSet out;
    auto get = [&](const char* name, uint32_t crc, Bytes& to, size_t alt_size = 0) {
        // match on contents first, so renamed files still work
        auto b = zip.read_crc(crc);
        if (!b && alt_size) { // other dumps of the melody ROM exist; use what is there
            b = zip.read(name);
            if (b) for (const uint32_t old : kOlderMusic) if (const auto o = zip.read_crc(old); o && *o == *b) out.older = true;
            if (b && b->size() == alt_size) out.warning = std::string(name) + (out.older ? " is older than" : " isn't what") + " Beep & Watch expects; music may differ. Check MAME for the latest";
            else b.reset();
        }
        if (!b) {
            error = zip.read(name) ? file + " has the wrong version of " + name + ". Check MAME for the latest"
                                   : std::string(name) + " is missing or damaged in " + file;
            return false;
        }
        to = std::move(*b);
        return true;
    };
    if (!get(g.rom, g.rom_crc, out.rom)) return {};
    if (*g.melody && !get(g.melody, g.melody_crc, out.melody, 0x100)) return {};
    for (int i = 0; i < g.screen_count; i++) {
        Bytes b;
        if (!get(g.screens[i].svg, g.screens[i].crc, b)) return {};
        out.svgs.emplace_back(b.begin(), b.end());
    }
    return out;
}
} // namespace gw
