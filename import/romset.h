#pragma once
#include "../core/machine.h"
#include "zip.h"
namespace gw {
struct RomSet { Bytes rom, melody; std::vector<std::string> svgs; std::string warning; bool older = false; }; // older: the music is a version from before the one expected
// Loads and CRC-checks a game's files. `error` explains a failure.
std::optional<RomSet> load_romset(const GameInfo& g, const Zip& zip, std::string& error, const std::string& file = "the zip"); // file: the name of the zip, for messages
} // namespace gw
