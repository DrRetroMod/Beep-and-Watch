// Adding artwork packs chosen by the user. Nothing here touches the user's own files.
#pragma once
#include "../import/artwork.h"
#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace ui {

struct Source { std::string name, path; bool in_place = false; }; // as the user knows it; how to open it

struct ImportReport {
    struct Added { std::string game, path; };  // path: "@art/..." for a copy the app owns
    std::vector<Added> added;
    std::vector<std::string> skipped;           // "name: reason"
    std::vector<Source> unknown;                // sound packs whose game could not be told
};

// The game a pack is for: by its name, then by what the layout says. Null when unclear.
const gw::GameInfo* recognise(const std::string& name, const gw::Zip* pack);

// "" when every file the pack needs is sound; otherwise what is wrong with it.
std::string check_pack(const std::string& path);

// Slow; runs on a background thread. `game`: use every pack for this game instead of recognising it.
ImportReport import_packs(const std::vector<Source>& chosen, const std::string& pref, const std::string& game,
    const std::atomic<bool>& stop, const std::function<void(int, int)>& progress);

} // namespace ui
