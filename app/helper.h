// The controller helper: a drawing of a controller on which only the buttons a game uses are coloured and named.
// It is made from the controls in force, never from a list of its own. docs/CONTROLLER_HELPER.md
#pragma once
#include "controls.h"
#include "gfx.h"
#include <array>
#include <set>

namespace ui {

struct Helper {
    struct Use { int colour = -1; std::string text, group; bool operator==(const Use& o) const { return colour == o.colour && text == o.text; } }; // group: the one name of all directions together; colour -1: one of the app's own
    std::map<int, Use> uses;                  // by source, see controls.h
    std::map<int, std::string> letters;       // of the face buttons, where known
    std::map<int, std::string> names;         // of the shoulders, Start, Select and the pressed sticks
    std::array<int, 4> faces{SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_EAST}; // which one is at the top, bottom, left and right
    std::string key() const;                  // the same for two that look the same
};
struct HelperCheck { // what was drawn, for tests
    struct Text { std::string what; SDL_FRect box; };
    std::vector<Text> text;
    float smallest = 1e9f;                    // size of the smallest text
    SDL_FRect body{}, picture{};
};
Helper helper_for(const gw::GameInfo& g, const Controls& c, SDL_Gamepad* pad, bool back_key);
// Draws it in `area`: names at its sides, or a list of them below it where there is little width. In the same area the
// controller always has the same place and size. least: size of the smallest text. down: buttons that light up.
void draw_helper(Gfx& g, const Helper& h, SDL_FRect area, float least, const std::set<int>& down = {}, HelperCheck* check = nullptr);
// For tests. Problems: what is wrong with a drawing, if anything. Mix: controls as somebody may have changed them.
std::string helper_problems(const Helper& h, const Controls& c, const gw::GameInfo& g, const HelperCheck& k, SDL_FRect display, float least);
void mix_controls(Controls& c, const gw::GameInfo& g, int round);
bool helper_wide(SDL_FRect area);             // names at its sides?
float helper_text(float dpi);                 // the size at which capitals are 2 mm high

} // namespace ui
