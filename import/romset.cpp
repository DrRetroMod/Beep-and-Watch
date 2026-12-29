#include "romset.h"
namespace gw {
std::optional<RomSet> load_romset(const GameInfo& g, const Zip& zip, std::string& error) {
    RomSet out;
    auto get = [&](const char* name, uint32_t crc, Bytes& to, size_t alt_size = 0) {
        // match on contents first, so renamed files still work
        auto b = zip.read_crc(crc);
        if (!b && alt_size) { // other dumps of the melody ROM exist; use what is there
            b = zip.read(name);
            if (b && b->size() == alt_size) out.warning = std::string(name) + " is not the dump current MAME expects; the music may differ slightly";
            else b.reset();
        }
        if (!b) {
            error = std::string(zip.read(name) ? "wrong version of " : "missing or damaged ") + name;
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
