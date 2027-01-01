// The controller helper: a drawing of a controller on which only the buttons a game uses are coloured and named.
// It is made from the controls in force, never from a list of its own. docs/CONTROLLER_HELPER.md
#pragma once
#include "controls.h"
#include "gfx.h"
#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ui {

struct Helper {
    struct Use { int colour = -1; std::string text, group; bool operator==(const Use& o) const { return colour == o.colour && text == o.text; } }; // group: the one name of all directions together; colour -1: one of the app's own
    std::map<int, Use> uses;                  // by source, see controls.h
    std::map<int, std::string> letters;       // of the face buttons, where known
    std::map<int, std::string> names;         // of the shoulders, Start, Select and the pressed sticks
    std::array<int, 4> faces{SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_EAST}; // which one is at the top, bottom, left and right
    struct Own { std::string key, text; int src; };
    std::vector<Own> row;                     // the app's own, for the row at the bottom: Back: Menu. src 0: not a button of the controller
    std::string key() const;                  // the same for two that look the same
};
constexpr int kGuideQuiet = 99; // Game A, Game B and Time: the same colour as the app's own buttons
struct GuideLook { Color body, edge, off, off_ink, stick, quiet; };
const GuideLook& guide_look();
Color guide_colour(int colour, bool down); // see Helper::Use
std::map<int, Helper::Use> guide_uses(const gw::GameInfo& g, const std::vector<int>& slots, const std::map<int, std::vector<int>>& bound, bool players);
struct HelperCheck { // what was drawn, for tests
    struct Text { std::string what; SDL_FRect box; bool on; };  // on: on a button
    struct Part { std::string what; SDL_FRect box; float radius; };
    std::vector<Text> text;
    std::vector<Part> parts;                  // everything drawn that is a button or a stick
    std::vector<std::pair<SDL_FPoint, SDL_FPoint>> lines;
    float unit = 0;                           // a hundredth of the width of the controller
    bool below = false;                       // in the list: the buttons are below the names
    int bent = 0;                             // lines that are not straight
    bool row = false;                         // with the app's own buttons at the bottom
    float letters = 1e9f;                     // size of the smallest letter in a button
    float smallest = 1e9f;                    // size of the smallest text
    SDL_FRect body{}, picture{};
};
Helper helper_for(const gw::GameInfo& g, const Controls& c, SDL_Gamepad* pad, bool back_key);
// Draws it in `area`: names at its sides, or a list of them below it where there is little width. In the same area the
// controller always has the same place and size. least: size of the smallest text; the letters in the buttons may be a quarter
// smaller. down: buttons that light up. row: with the app's own buttons along the bottom.
void draw_helper(Gfx& g, const Helper& h, SDL_FRect area, float least, const std::set<int>& down = {}, HelperCheck* check = nullptr, bool row = true);
// For tests. Problems: what is wrong with a drawing, if anything. Mix: controls as somebody may have changed them.
std::string helper_problems(const Helper& h, const Controls& c, const gw::GameInfo& g, const HelperCheck& k, SDL_FRect display, float least);
void mix_controls(Controls& c, const gw::GameInfo& g, int round);
bool helper_wide(SDL_FRect area);             // names at its sides?
float helper_text(float dpi);                 // the size at which capitals are 2 mm high

} // namespace ui
