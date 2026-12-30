// Starting a game from outside: by a front end, a link or the command line. docs/LAUNCHING.md is the promise this keeps.
// Whatever comes in was written by another program: it is only ever a name to look up or one file to read.
#pragma once
#include <cstdio>
#include <string>

namespace gw { struct GameInfo; }

namespace ui::launch {

enum Exit { kDone = 0, kBroken = 1, kUsage = 2, kNoGame = 3 }; // promised, like the rest

struct Wanted {
    std::string name;  // of the file, without folder and extension, in lower case; or of the game in a link
    std::string path;  // how to open it; empty for a link
    std::string shown; // for messages
};
// A path, a content:// or file:// address, beepwatch://play/ID, or the name of a game.
Wanted parse(const std::string& what);
const gw::GameInfo* game_named(const std::string& name); // "gnw_dkong" or "dkong"; null: no such game
bool may_open(const std::string& path); // false: a folder, a device, or on Android a file of an app
// The game in a file, by what is in it. `hint` is tried first.
const gw::GameInfo* identify(const std::string& path, const gw::GameInfo* hint);
// The artwork folder beside a game file, or "".
std::string art_beside(const std::string& path, const std::string& id);

// The system hands these over at any time and on any thread; the main loop takes the newest.
void request(const std::string& what);
bool take(std::string& what);

void print(std::FILE* to, const std::string& text);

} // namespace ui::launch

namespace ui {
// Up to 0.0.4 the app was called Crystal32. At the first start under the new name everything in its folder beside `folder` is copied,
// and stays there too. False if there was something and it could not be copied; the next start tries again.
bool adopt_old_data(const std::string& folder);
} // namespace ui
