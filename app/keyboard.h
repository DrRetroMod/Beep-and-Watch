// The keyboard guide: a drawing of a keyboard on which only the keys a game uses are coloured, with what they do below it.
// It is made from the controls in force and from the keyboard as the system describes it. docs/CONTROLLER_HELPER.md
#pragma once
#include "helper.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ui {

struct Keyboard {
    enum class Shape { Ansi, Iso, Jis }; // the flat Enter; the tall one with a key more beside the left Shift; the tall one alone
    bool mac = false;                     // the names of its keys, and the arrows in the block
    Shape shape = Shape::Ansi;
    std::string layout;                   // for tests: us, gb, de or fr; empty: the one in force
};
Keyboard keyboard_now();                  // asks the system each time; keeps nothing
bool keyboard_test(const std::string& what); // --keyboard mac,iso,gb: instead of the real one. False: not understood
std::string key_label(const Keyboard& k, int scancode); // what is printed on it, as short as it is there; an arrow is Up, Down, Left or Right

struct KeyHelper {
    Keyboard board;
    std::map<int, Helper::Use> uses;      // by scancode
    struct Item { std::vector<int> keys; std::string text; int colour; };
    std::vector<Item> game, app;          // what is said below the keyboard: the game's own, then the app's
    std::string key() const;              // the same for two that look the same
};
KeyHelper key_helper_for(const gw::GameInfo& g, const Controls& c, const Keyboard& k, bool dual);
void draw_key_helper(Gfx& g, const KeyHelper& h, SDL_FRect area, float least, const std::set<int>& down = {}, HelperCheck* check = nullptr);
// For tests, as those of the controller guide
std::string key_helper_problems(const KeyHelper& h, const Controls& c, const gw::GameInfo& g, const HelperCheck& k, SDL_FRect display, float least);
void mix_keys(Controls& c, const gw::GameInfo& g, int round);

} // namespace ui
