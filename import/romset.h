#pragma once
#include "../core/machine.h"
#include "zip.h"
namespace gw {
struct RomSet { Bytes rom, melody; std::vector<std::string> svgs; std::string warning; };
// Loads and CRC-checks a game's files. `error` explains a failure.
std::optional<RomSet> load_romset(const GameInfo& g, const Zip& zip, std::string& error);
} // namespace gw
