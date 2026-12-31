// Which keys and controller buttons do what. Standard bindings that follow each unit; the user can change
// them for all games or for one.
#pragma once
#include "../core/machine.h"
#include <SDL3/SDL.h>
#include <map>
#include <string>
#include <vector>

namespace ui {

// A slot is something that can be bound: a game action (gw::Action), or one of the app's own.
// Games for two players at once have separate keys for each: +100 for player 1, +200 for player 2.
constexpr int kSlotMenu = 91, kSlotLayout = 92, kSlotSwap = 93; // 90 was a way straight to the library up to 0.0.1; it opens the menu now
constexpr int kAppSlots[] = {kSlotMenu, kSlotLayout, kSlotSwap};
enum Device { kKeys, kPad };

// Controller sources: SDL_GamepadButton as it is, and each direction of each axis from kAxis on.
constexpr int kAxis = 100;
constexpr int kPress = 16000, kLetGo = 11000; // how far a stick or trigger counts as a button
constexpr int axis_source(int axis, bool positive) { return kAxis + axis * 2 + positive; }

bool two_player(const gw::GameInfo& g);
int slot_of(const gw::GameInfo& g, const gw::InputDef& in);    // -1: not for playing
std::vector<int> slots_of(const gw::GameInfo& g);              // the game's own, in the order to show them
std::vector<int> general_slots();                               // of all games together
std::string pad_name(const gw::GameInfo& g); // what is printed at its direction buttons
std::string slot_name(const gw::GameInfo& g, int slot);

struct Controls {
    std::vector<int> get(const std::string& game, Device d, int slot) const;
    std::vector<int> usual(Device d, int slot) const; // in games without anything of their own
    bool bound(const gw::GameInfo& g, Device d, int slot, int source) const;
    std::map<int, std::vector<int>> all(const gw::GameInfo& g, Device d) const; // slot -> sources, never one source twice
    // `source` becomes the only binding of `slot`. Whatever had it before keeps its others, or gets a free one.
    // Returns the name of that slot, if any. A game without a name (""): all games.
    std::string assign(const gw::GameInfo& g, bool only_this, Device d, int slot, int source);
    void reset(const std::string& game);
    bool changed(const std::string& game) const; // is there anything reset() would take away? // "": all games
    bool own(const std::string& game) const { return table_[0].count(game) || table_[1].count(game); }
    void load(const std::string& file);
    void save(const std::string& file) const;
private:
    static int key(Device d, int slot) { return d == kPad ? slot % 100 : slot; } // both controllers work alike
    std::map<std::string, std::map<int, std::vector<int>>> table_[2]; // game ("": all) -> slot -> sources
};

// What is printed on the four buttons. The user can say so for each controller where SDL has it wrong or does not know.
// Swapped: A on the right as on Right, but the buttons report their letters rather than their places.
enum class Letters { Auto, Below, Right, Swapped, Shapes, None };
Letters letters_of(SDL_Gamepad* pad);
void set_letters(SDL_Gamepad* pad, Letters l);
bool letters_known(SDL_Gamepad* pad);
std::string letters_name(SDL_Gamepad* pad);  // for the setting
// In menus OK is the button with the A on it and Back the one with the B, wherever they are; without them the lower and the
// right one. Returns SDL_GAMEPAD_BUTTON_SOUTH for OK, _EAST for Back, and any other button as it is. Games go by the places.
int menu_button(int button, SDL_JoystickID which);
extern bool (*built_in_pad)(SDL_Gamepad*);   // part of a handheld: often passes for an Xbox controller, so its names are not known
std::map<std::string, int>& all_letters(); // controller -> Letters, to be kept
std::string source_name(Device d, int source, SDL_Gamepad* pad = nullptr);
void back_key_there(bool yes); // the device has a Back key of its own: no button is called that

// Controllers SDL has no layout for get a usual one, so they work at once.
void map_unknown(SDL_JoystickID id);
// Android: some handhelds report L2 and R2 as keys alone, which SDL leaves out of its layout (its joystick buttons 15 and 16).
void map_triggers(SDL_Gamepad* pad);

} // namespace ui
