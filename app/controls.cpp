#include "controls.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace ui {
using gw::Action;

bool two_player(const gw::GameInfo& g) {
    for (int i = 0; i < g.input_count; i++) if (g.inputs[i].player && g.inputs[i].action == Action::Left) return true;
    return false;
}

int slot_of(const gw::GameInfo& g, const gw::InputDef& in) {
    if (in.action == Action::Cheat) return -1;
    const bool system = in.action >= Action::GameA && in.action <= Action::Acl;
    return int(in.action) + (!system && two_player(g) ? 100 * (in.player + 1) : 0);
}

std::vector<int> slots_of(const gw::GameInfo& g) {
    std::vector<int> s;
    for (int i = 0; i < g.input_count; i++)
        if (const int n = slot_of(g, g.inputs[i]); n >= 0 && std::find(s.begin(), s.end(), n) == s.end()) s.push_back(n);
    std::sort(s.begin(), s.end(), [](int a, int b) { // players first, then Game A and so on
        const auto rank = [](int n) { return n % 100 >= int(Action::GameA) ? 1000 + n : n; };
        return rank(a) < rank(b);
    });
    return s;
}

std::string slot_name(const gw::GameInfo& g, int slot) {
    if (slot == kSlotMenu) return "Menu";
    if (slot == kSlotLayout) return "Next layout";
    if (slot == kSlotSwap) return "Swap screens";
    std::string own;
    for (int i = 0; i < g.input_count; i++) if (slot_of(g, g.inputs[i]) == slot && g.inputs[i].label) { own = g.inputs[i].label; break; }
    const std::string id = g.id;
    if (id == "gnw_flagman" && own.size() == 1) return own; // numbered on the unit
    // What is printed on the unit, where it is more than the standard names below. Judge's is Japanese: hit, and run away.
    static const std::map<std::pair<std::string, Action>, const char*> printed = {
        {{"gnw_mickdon", Action::Up}, "Mickey Mouse up"}, {{"gnw_mickdon", Action::Down}, "Mickey Mouse down"}, // a rocker for each of them
        {{"gnw_mickdon", Action::Left}, "Donald Duck left"}, {{"gnw_mickdon", Action::Right}, "Donald Duck right"},
        {{"gnw_mario", Action::LUp}, "Luigi up"}, {{"gnw_mario", Action::LDown}, "Luigi down"},
        {{"gnw_mario", Action::RUp}, "Mario up"}, {{"gnw_mario", Action::RDown}, "Mario down"},
        {{"gnw_fireatk", Action::LUp}, "Hit left up"}, {{"gnw_fireatk", Action::LDown}, "Hit left down"},
        {{"gnw_fireatk", Action::RUp}, "Hit right up"}, {{"gnw_fireatk", Action::RDown}, "Hit right down"},
        {{"gnw_bfight", Action::Up}, "Warp up"}, {{"gnw_bfight", Action::Down}, "Warp down"},
        {{"gnw_zelda", Action::Down}, "Water of life"}, // where the other three have an arrow
        {{"gnw_rshower", Action::Button1}, "Move L/R"},
        {{"gnw_dkong", Action::Button1}, "Start / Jump"},
        {{"gnw_boxing", Action::Button1}, "Punch"}, {{"gnw_dkong3", Action::Button1}, "Spray"}, {{"gnw_dkhockey", Action::Button1}, "Hit"},
    };
    if (id == "gnw_boxing" && (slot % 100 == int(Action::Left) || slot % 100 == int(Action::Right))) return (slot % 100 == int(Action::Left)) == (slot / 100 < 2) ? "Return" : "Sway"; // the two boxers face each other
    if (const auto p = printed.find({id, Action(slot % 100)}); p != printed.end()) return p->second;
    std::string t;
    switch (Action(slot % 100)) {
    case Action::Up: t = "Up"; break;
    case Action::Down: t = "Down"; break;
    case Action::Left: t = "Left"; break;
    case Action::Right: t = "Right"; break;
    case Action::LUp: t = "Left up"; break;
    case Action::LDown: t = "Left down"; break;
    case Action::LLeft: t = "Left left"; break;
    case Action::LRight: t = "Left right"; break;
    case Action::RUp: t = "Right up"; break;
    case Action::RDown: t = "Right down"; break;
    case Action::RLeft: t = "Right left"; break;
    case Action::RRight: t = "Right right"; break;
    case Action::Button1: case Action::Button2: case Action::Button3: t = "Action"; break;
    case Action::GameA: return own.empty() ? "Game A" : own; // "Game" on some units
    case Action::GameB: return own.empty() ? "Game B" : own; // or "Continue"
    case Action::Time: return "Time";
    case Action::Alarm: return "Alarm";
    case Action::Acl: return "ACL";
    default: return "";
    }
    if (own.size() < 3) return t;
    return slot < 100 ? own : own.rfind("P1 ", 0) == 0 || own.rfind("P2 ", 0) == 0 ? own.substr(3) : own;
}

std::string pad_name(const gw::GameInfo& g) {
    const std::string id = g.id;
    if (id == "gnw_dkjr" || id == "gnw_mariocm") return "Control";
    for (const char* n : {"gnw_bfightn", "gnw_bsweep", "gnw_climbern", "gnw_dkjrp", "gnw_dkong", "gnw_dkong2", "gnw_gcliff", "gnw_ghouse", "gnw_mbaway", "gnw_popeyep", "gnw_rshower", "gnw_smbn", "gnw_snoopyp"})
        if (id == n) return "Controller";
    std::string t; // the names of the single buttons
    for (int s : slots_of(g)) if (const std::string n = slot_name(g, s); n == "Up" || n == "Down" || n == "Left" || n == "Right") if (s < 100) t += (t.empty() ? "" : " / ") + n;
    return t.empty() || id == "gnw_zelda" ? "Move" : t; // only arrows, or nothing to read on the unit
}

// The standard controls follow the unit itself, so that each thumb does what it did there.
enum class Kind { Other, Pair, Cross, Corners, Four, Donald, Hit, Cards };
static Kind kind_of(const gw::GameInfo& g) {
    const std::string id = g.id;
    const auto has = [&](Action a) { for (int i = 0; i < g.input_count; i++) if (g.inputs[i].action == a) return true; return false; };
    if (id == "gnw_bjack") return Kind::Cards;
    if (id == "gnw_stennis") return Kind::Hit;     // hit at the left thumb, up/down at the right one
    if (id == "gnw_mickdon") return Kind::Donald;  // Mickey at the left thumb, Donald at the right one
    if (has(Action::LUp)) return Kind::Corners;
    if (has(Action::Left) && has(Action::Button1)) return Kind::Cross; // or just left and right, and a button
    if (has(Action::Left) && has(Action::Up)) return Kind::Four;       // two rockers or a cross, nothing else
    return has(Action::Left) ? Kind::Pair : Kind::Other;               // one button for each thumb
}

constexpr int kL2 = axis_source(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true), kR2 = axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true);

// The shoulders, all in one place: L1 is left, R1 is right, the triggers are the action. Always besides other buttons.
static std::vector<int> shoulders(Kind k, Action a) {
    constexpr int L1 = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, R1 = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
    switch (k) {
    case Kind::Pair: return a == Action::Left ? std::vector<int>{L1, kL2} : a == Action::Right ? std::vector<int>{R1, kR2} : std::vector<int>{};
    case Kind::Hit: return a == Action::Button1 ? std::vector<int>{L1, R1, kL2, kR2} : std::vector<int>{};
    case Kind::Corners: return a == Action::LUp ? std::vector<int>{L1} : a == Action::LDown ? std::vector<int>{kL2} : a == Action::RUp ? std::vector<int>{R1} : a == Action::RDown ? std::vector<int>{kR2} : std::vector<int>{};
    case Kind::Cards: return a == Action::LUp ? std::vector<int>{L1} : a == Action::LDown ? std::vector<int>{kL2} : a == Action::RUp ? std::vector<int>{R1} : a == Action::RDown ? std::vector<int>{kR2} : std::vector<int>{}; // double down, hit, enter, stand
    default: return a == Action::Left ? std::vector<int>{L1} : a == Action::Right ? std::vector<int>{R1} : a == Action::Button1 ? std::vector<int>{kL2, kR2} : std::vector<int>{};
    }
}

// The first of them is the one shown among the names of the buttons.
static std::vector<int> standard_pad(const gw::GameInfo& g, int slot) {
    switch (slot) {
    case kSlotMenu: return {SDL_GAMEPAD_BUTTON_LEFT_STICK};
    case kSlotLayout: return {SDL_GAMEPAD_BUTTON_RIGHT_STICK}; // held: swaps the screens
    case int(Action::GameA): return {SDL_GAMEPAD_BUTTON_START};
    case int(Action::GameB): return {SDL_GAMEPAD_BUTTON_BACK};
    default: break; // Time and Alarm are in the game's menu
    }
    const Kind k = kind_of(g);
    const Action a = Action(slot % 100);
    const auto stick = [](int axis, bool positive) { return axis_source(axis, positive); };
    constexpr int south = SDL_GAMEPAD_BUTTON_SOUTH, east = SDL_GAMEPAD_BUTTON_EAST, west = SDL_GAMEPAD_BUTTON_WEST, north = SDL_GAMEPAD_BUTTON_NORTH;
    // the left thumb's and the right thumb's way to point somewhere: 0 up, 1 down, 2 left, 3 right
    const std::vector<int> left[] = {{SDL_GAMEPAD_BUTTON_DPAD_UP, stick(SDL_GAMEPAD_AXIS_LEFTY, false)}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, stick(SDL_GAMEPAD_AXIS_LEFTY, true)},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, stick(SDL_GAMEPAD_AXIS_LEFTX, false)}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, stick(SDL_GAMEPAD_AXIS_LEFTX, true)}};
    const int face[] = {north, south, west, east}, right[] = {stick(SDL_GAMEPAD_AXIS_RIGHTY, false), stick(SDL_GAMEPAD_AXIS_RIGHTY, true), stick(SDL_GAMEPAD_AXIS_RIGHTX, false), stick(SDL_GAMEPAD_AXIS_RIGHTX, true)};
    std::vector<int> v;
    const auto add = [&](const std::vector<int>& more) { v.insert(v.end(), more.begin(), more.end()); };
    if (k == Kind::Cards) switch (a) {
    case Action::LUp: v = {west, SDL_GAMEPAD_BUTTON_DPAD_LEFT}; break;     // double down
    case Action::LDown: v = {south, SDL_GAMEPAD_BUTTON_DPAD_DOWN}; break;  // hit
    case Action::RUp: v = {north, SDL_GAMEPAD_BUTTON_DPAD_UP}; break;      // enter
    case Action::RDown: v = {east, SDL_GAMEPAD_BUTTON_DPAD_RIGHT}; break;  // stand
    default: return {};
    }
    else switch (a) {
    case Action::Up: case Action::Down: case Action::Left: case Action::Right: {
        const int way = int(a) - int(Action::Up);
        const bool donald = k == Kind::Donald && way > 1;
        if (!donald) add(left[way]);
        if (donald || k == Kind::Four) add({face[way], right[way]});
        if (k == Kind::Hit) add({right[way]});
        if (k == Kind::Pair) add(way == 2 ? std::vector<int>{west, north} : std::vector<int>{east, south});
        break;
    }
    case Action::LUp: case Action::LDown: case Action::LLeft: case Action::LRight: add(left[int(a) - int(Action::LUp)]); break;
    case Action::RUp: v = {north, west, right[0]}; break; // the neighbour is closer than the one across
    case Action::RDown: v = {south, east, right[1]}; break;
    case Action::RLeft: v = {west, right[2]}; break; // no unit has them
    case Action::RRight: v = {east, right[3]}; break;
    case Action::Button1: v = {south, east, west, north}; break; // no unit has a second one
    default: return {};
    }
    add(shoulders(k, a));
    return v;
}

// One player: arrows or WASD. Left/right pairs: WASD and the arrows.
// Two players at one keyboard: WASD + Space, and arrows + Return.
static std::vector<int> standard_keys(const gw::GameInfo& g, int slot) {
    const int player = slot / 100;
    const std::string id = g.id;
    if (id == "gnw_flagman") switch (Action(slot)) { // by the numbers on its buttons
    case Action::LUp: return {SDL_SCANCODE_1, SDL_SCANCODE_W};
    case Action::RUp: return {SDL_SCANCODE_2, SDL_SCANCODE_UP, SDL_SCANCODE_U};
    case Action::LDown: return {SDL_SCANCODE_3, SDL_SCANCODE_S};
    case Action::RDown: return {SDL_SCANCODE_4, SDL_SCANCODE_DOWN, SDL_SCANCODE_J};
    case Action::GameA: return {SDL_SCANCODE_5};
    case Action::GameB: return {SDL_SCANCODE_6};
    case Action::Time: return {SDL_SCANCODE_7};
    default: break;
    }
    if (kind_of(g) == Kind::Cards) switch (Action(slot)) { // by name, or as on the D-pad
    case Action::LDown: return {SDL_SCANCODE_H, SDL_SCANCODE_DOWN};
    case Action::RDown: return {SDL_SCANCODE_S, SDL_SCANCODE_RIGHT};
    case Action::LUp: return {SDL_SCANCODE_D, SDL_SCANCODE_LEFT};
    case Action::RUp: return {SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE, SDL_SCANCODE_UP};
    default: break;
    }
    const auto keys = [&](int arrow, int letter) { return player == 0 ? std::vector<int>{arrow, letter} : std::vector<int>{player == 1 ? letter : arrow}; };
    switch (slot % 100) {
    case int(Action::Up): return keys(SDL_SCANCODE_UP, SDL_SCANCODE_W);
    case int(Action::Down): return keys(SDL_SCANCODE_DOWN, SDL_SCANCODE_S);
    case int(Action::Left): return keys(SDL_SCANCODE_LEFT, SDL_SCANCODE_A);
    case int(Action::Right): return keys(SDL_SCANCODE_RIGHT, SDL_SCANCODE_D);
    case int(Action::Button1): {
        auto v = keys(player ? SDL_SCANCODE_RETURN : SDL_SCANCODE_SPACE, player ? SDL_SCANCODE_SPACE : SDL_SCANCODE_RETURN);
        if (player == 2) v.push_back(SDL_SCANCODE_SLASH); // within reach of the thumb beside the arrows
        if (id == "gnw_mbaway" || id == "gnw_ssparky") v.insert(v.end(), {SDL_SCANCODE_UP, SDL_SCANCODE_W}); // "up/down", and a shot upwards
        if (id == "gnw_mbaway") v.insert(v.end(), {SDL_SCANCODE_DOWN, SDL_SCANCODE_S});
        return v;
    }
    case int(Action::LUp): return {SDL_SCANCODE_W, SDL_SCANCODE_KP_7};
    case int(Action::LDown): return {SDL_SCANCODE_S, SDL_SCANCODE_KP_1};
    case int(Action::LLeft): return {SDL_SCANCODE_A};
    case int(Action::LRight): return {SDL_SCANCODE_D};
    case int(Action::RUp): return {SDL_SCANCODE_UP, SDL_SCANCODE_U, SDL_SCANCODE_KP_9};
    case int(Action::RDown): return {SDL_SCANCODE_DOWN, SDL_SCANCODE_J, SDL_SCANCODE_KP_3};
    case int(Action::RLeft): return {SDL_SCANCODE_LEFT};
    case int(Action::RRight): return {SDL_SCANCODE_RIGHT};
    case int(Action::GameA): return {SDL_SCANCODE_1};
    case int(Action::GameB): return {SDL_SCANCODE_2};
    case int(Action::Time): return {SDL_SCANCODE_3};
    case int(Action::Alarm): return {SDL_SCANCODE_4};
    case int(Action::Acl): return {SDL_SCANCODE_BACKSPACE};
    case kSlotMenu: return {SDL_SCANCODE_O}; // and Escape, always
    case kSlotLayout: return {SDL_SCANCODE_L};
    case kSlotSwap: return {SDL_SCANCODE_TAB};
    default: return {};
    }
}

// Everything in one game. The user's changes come first, those for this game before those for all games; the standard
// controls get what is left, and whatever would be left with nothing gets a button that became free, or a spare one.
std::map<int, std::vector<int>> Controls::all(const gw::GameInfo& g, Device d) const {
    std::map<int, std::vector<int>> normal, out;
    auto slots = slots_of(g);
    slots.insert(slots.end(), std::begin(kAppSlots), std::end(kAppSlots));
    for (int s : slots) normal[key(d, s)] = d == kPad ? standard_pad(g, s) : standard_keys(g, s);
    std::set<int> used;
    const auto take = [&](int slot, const std::vector<int>& from) {
        std::vector<int> v;
        for (int n : from) if (!used.count(n)) v.push_back(n);
        if (v.empty()) return;
        used.insert(v.begin(), v.end());
        out[slot] = std::move(v);
    };
    for (const std::string& who : {std::string(g.id), std::string()})
        if (const auto t = table_[d].find(who); t != table_[d].end())
            for (auto& [slot, v] : t->second) if (normal.count(slot) && !out.count(slot)) take(slot, v);
    std::vector<int> free;
    for (auto& [slot, v] : normal) if (out.count(slot)) free.insert(free.end(), v.begin(), v.end()); else take(slot, v);
    static const std::vector<int> spare[2] = {
        {SDL_SCANCODE_5, SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_Q, SDL_SCANCODE_E},
        {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH, axis_source(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true), axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true)}};
    free.insert(free.end(), spare[d].begin(), spare[d].end());
    for (auto& [slot, v] : normal) if (!v.empty() && !out.count(slot)) for (int n : free) if (!used.count(n)) { take(slot, {n}); break; }
    return out;
}

// For all games: every action there is, except those of two players at once.
std::vector<int> general_slots() {
    std::vector<int> s;
    for (auto* g : gw::all_games()) for (int n : slots_of(*g)) if (n < 100 && std::find(s.begin(), s.end(), n) == s.end()) s.push_back(n);
    std::sort(s.begin(), s.end());
    return s;
}

// Does any game have both?
static bool together(int a, int b) {
    if (a > 90 || b > 90) return true;
    for (auto* g : gw::all_games()) { const auto s = slots_of(*g); if (std::find(s.begin(), s.end(), a) != s.end() && std::find(s.begin(), s.end(), b) != s.end()) return true; }
    return false;
}

std::vector<int> Controls::usual(Device d, int slot) const {
    const auto t = table_[d].find("");
    static const gw::GameInfo none = [] { gw::GameInfo g{}; g.id = g.title = ""; return g; }();
    auto v = d == kPad ? standard_pad(none, slot) : standard_keys(none, slot);
    if (t == table_[d].end()) return v;
    if (const auto own = t->second.find(slot); own != t->second.end()) return own->second;
    for (auto& [other, taken] : t->second) for (int n : taken) if (std::count(v.begin(), v.end(), n) && together(slot, other)) v.erase(std::remove(v.begin(), v.end(), n), v.end());
    return v;
}

std::vector<int> Controls::get(const std::string& game, Device d, int slot) const {
    const auto* g = gw::find_game(game);
    if (!g) return {};
    const auto a = all(*g, d);
    const auto s = a.find(key(d, slot));
    return s != a.end() ? s->second : std::vector<int>{};
}

bool Controls::bound(const gw::GameInfo& g, Device d, int slot, int source) const {
    const auto s = get(g.id, d, slot);
    return std::find(s.begin(), s.end(), source) != s.end();
}

std::string Controls::assign(const gw::GameInfo& g, bool only_this, Device d, int slot, int source) {
    if (!*g.id) { // for all games
        std::string moved;
        auto others = general_slots();
        others.insert(others.end(), std::begin(kAppSlots), std::end(kAppSlots));
        for (int s : others) if (s != slot && together(s, slot)) { const auto v = usual(d, s); if (std::count(v.begin(), v.end(), source)) { moved = slot_name(g, s); break; } }
        auto& t = table_[d][""];
        for (auto e = t.begin(); e != t.end();) e = std::count(e->second.begin(), e->second.end(), source) && together(e->first % 100, slot) ? t.erase(e) : std::next(e);
        t[slot] = {source};
        return moved;
    }
    const auto before = all(g, d);
    const auto clear = [&](const std::string& who) { // what was set for this slot or this button there
        const auto t = table_[d].find(who);
        if (t == table_[d].end()) return;
        for (auto e = t->second.begin(); e != t->second.end();) e = e->first == key(d, slot) || std::count(e->second.begin(), e->second.end(), source) ? t->second.erase(e) : std::next(e);
        if (t->second.empty()) table_[d].erase(t);
    };
    clear(g.id);
    if (!only_this) clear("");
    table_[d][only_this ? g.id : ""][key(d, slot)] = {source};
    for (int s : slots_of(g)) // who had it before?
        if (const auto o = before.find(key(d, s)); o != before.end() && key(d, s) != key(d, slot) && std::count(o->second.begin(), o->second.end(), source)) return slot_name(g, s);
    for (int s : kAppSlots)
        if (const auto o = before.find(s); o != before.end() && s != slot && std::count(o->second.begin(), o->second.end(), source)) return slot_name(g, s);
    return "";
}

void Controls::reset(const std::string& game) {
    if (game.empty()) for (auto& t : table_) t.clear();
    else for (auto& t : table_) t.erase(game);
}

bool Controls::changed(const std::string& game) const {
    for (auto& t : table_) if (game.empty() ? !t.empty() : t.count(game) > 0) return true;
    return false;
}

void Controls::load(const std::string& file) {
    std::ifstream f(std::filesystem::u8path(file));
    for (std::string line; std::getline(f, line);) { // keys|pad GAME|* SLOT SOURCE...
        std::istringstream in(line);
        std::string dev, game;
        int slot = -1;
        if (!(in >> dev >> game >> slot) || slot < 0 || slot > 300 || (dev != "keys" && dev != "pad")) continue;
        if (game != "*" && !gw::find_game(game)) continue;
        std::vector<int> v;
        for (int s; in >> s;) if (s >= 0 && s < (dev == "keys" ? int(SDL_SCANCODE_COUNT) : axis_source(SDL_GAMEPAD_AXIS_COUNT, false))) v.push_back(s);
        table_[dev == "pad"][game == "*" ? "" : game][slot] = v;
    }
    // A button chosen for "Back to the library" in 0.0.1 opens the menu, next to those that did already
    for (int d = 0; d < 2; d++) for (auto& [game, slots] : table_[d]) if (const auto old = slots.find(90); old != slots.end()) {
        auto& v = slots.try_emplace(kSlotMenu, std::vector<int>{d ? int(SDL_GAMEPAD_BUTTON_LEFT_STICK) : int(SDL_SCANCODE_O)}).first->second;
        for (int n : old->second) if (std::find(v.begin(), v.end(), n) == v.end()) v.push_back(n);
        slots.erase(90);
    }
}

void Controls::save(const std::string& file) const {
    const auto path = std::filesystem::u8path(file), tmp = std::filesystem::u8path(file + ".tmp");
    std::ofstream f(tmp);
    for (int d = 0; d < 2; d++)
        for (auto& [game, slots] : table_[d])
            for (auto& [slot, v] : slots) {
                f << (d ? "pad " : "keys ") << (game.empty() ? "*" : game) << ' ' << slot;
                for (int s : v) f << ' ' << s;
                f << "\n";
            }
    f.close();
    std::error_code ec;
    if (f) std::filesystem::rename(tmp, path, ec);
    if (!f || ec) SDL_Log("controls.txt could not be saved");
}

static std::string pad_id(SDL_Gamepad* pad) {
    if (!pad) return "";
    char t[33];
    SDL_GUIDToString(SDL_GetGamepadGUIDForID(SDL_GetGamepadID(pad)), t, sizeof t);
    return t;
}
std::map<std::string, int>& all_letters() { static std::map<std::string, int> all; return all; }
Letters letters_of(SDL_Gamepad* pad) {
    const auto& all = all_letters();
    if (!pad || all.empty()) return Letters::Auto;
    const auto i = all.find(pad_id(pad));
    return i == all.end() ? Letters::Auto : Letters(i->second);
}
void set_letters(SDL_Gamepad* pad, Letters l) {
    if (!pad) return;
    if (l == Letters::Auto) all_letters().erase(pad_id(pad)); else all_letters()[pad_id(pad)] = int(l);
}

bool (*built_in_pad)(SDL_Gamepad*) = nullptr;

enum class Style { Plain, Xbox, Nintendo, PlayStation };
static Style style_of(SDL_Gamepad* pad) {
    if (!pad || (built_in_pad && built_in_pad(pad))) return Style::Plain;
    switch (SDL_GetGamepadType(pad)) {
    case SDL_GAMEPAD_TYPE_XBOX360: case SDL_GAMEPAD_TYPE_XBOXONE: return Style::Xbox;
    case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return Style::PlayStation;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return Style::Nintendo;
    default: return Style::Plain; // SDL says A, B, X, Y of every controller it does not know, too
    }
}

bool letters_known(SDL_Gamepad* pad) {
    const Letters l = letters_of(pad);
    return l == Letters::Auto ? style_of(pad) != Style::Plain : l != Letters::None;
}

std::string letters_name(SDL_Gamepad* pad) {
    static const char* const names[] = {"", "A below, B right", "B below, A right", "B below, A right (swapped)", "Shapes", "None"};
    const Letters l = letters_of(pad);
    if (l != Letters::Auto) return names[int(l)];
    const Style s = style_of(pad);
    return s == Style::Xbox ? "Automatic (Xbox)" : s == Style::Nintendo ? "Automatic (Nintendo)" : s == Style::PlayStation ? "Automatic (PlayStation)" : "Automatic (not known)";
}

int menu_button(int button, SDL_JoystickID which) {
    SDL_Gamepad* pad = SDL_GetGamepadFromID(which);
    if (!letters_known(pad)) return button;
    int ok = -1, back = -1;
    for (int b : {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH}) {
        const std::string l = source_name(kPad, b, pad);
        if (l == "A") ok = b;
        if (l == "B") back = b;
    }
    if (ok < 0 || back < 0) return button; // shapes
    return button == ok ? SDL_GAMEPAD_BUTTON_SOUTH : button == back ? SDL_GAMEPAD_BUTTON_EAST : button == SDL_GAMEPAD_BUTTON_SOUTH || button == SDL_GAMEPAD_BUTTON_EAST ? -1 : button;
}

// What is printed on the others, where it is not L1, L2, R1, R2, Start and Select. Null: nothing else.
static const char* other_name(int source, SDL_Gamepad* pad) {
    const Style s = style_of(pad);
    if (s == Style::Plain) return nullptr;
    const auto type = SDL_GetGamepadType(pad);
    const bool x = s == Style::Xbox, n = s == Style::Nintendo;
    switch (source) {
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return x ? "LB" : n ? "L" : "L1";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return x ? "RB" : n ? "R" : "R1";
    case axis_source(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true): return x ? "LT" : n ? "ZL" : "L2";
    case axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true): return x ? "RT" : n ? "ZR" : "R2";
    case SDL_GAMEPAD_BUTTON_START: return n ? "+" : type == SDL_GAMEPAD_TYPE_XBOXONE ? "Menu" : type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5 ? "Options" : "Start";
    case SDL_GAMEPAD_BUTTON_BACK: return n ? "-" : type == SDL_GAMEPAD_TYPE_XBOXONE ? "View" : type == SDL_GAMEPAD_TYPE_XBOX360 ? "Back" : type == SDL_GAMEPAD_TYPE_PS4 ? "Share" : type == SDL_GAMEPAD_TYPE_PS5 ? "Create" : "Select";
    default: return nullptr;
    }
}

bool g_back_key = false;
void back_key_there(bool yes) { g_back_key = yes; }

std::string source_name(Device d, int source, SDL_Gamepad* pad) {
    if (d == kKeys) {
        const std::string n = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_Scancode(source), SDL_KMOD_NONE, false));
        return !n.empty() ? n : SDL_GetScancodeName(SDL_Scancode(source));
    }
    if (source == SDL_GAMEPAD_BUTTON_BACK && g_back_key) return "Select"; // an Xbox 360 one calls it Back, but here that is another key
    if (const char* own = other_name(source, pad)) return own;
    switch (source) {
    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_EAST: case SDL_GAMEPAD_BUTTON_WEST: case SDL_GAMEPAD_BUTTON_NORTH:
        if (const Letters l = letters_of(pad); l != Letters::Auto) {
            const int i = source == SDL_GAMEPAD_BUTTON_SOUTH ? 0 : source == SDL_GAMEPAD_BUTTON_EAST ? 1 : source == SDL_GAMEPAD_BUTTON_WEST ? 2 : 3;
            static const char* const is[4][4] = {{"A", "B", "X", "Y"}, {"B", "A", "Y", "X"}, {"Cross", "Circle", "Square", "Triangle"}, {"Lower button", "Right button", "Left button", "Upper button"}};
            return is[l == Letters::Right ? 1 : l == Letters::Shapes ? 2 : l == Letters::None ? 3 : 0][i];
        }
        switch (pad ? SDL_GetGamepadButtonLabel(pad, SDL_GamepadButton(source)) : SDL_GetGamepadButtonLabelForType(SDL_GAMEPAD_TYPE_STANDARD, SDL_GamepadButton(source))) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
        case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
        case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
        default: return source == SDL_GAMEPAD_BUTTON_SOUTH ? "A" : source == SDL_GAMEPAD_BUTTON_EAST ? "B" : source == SDL_GAMEPAD_BUTTON_WEST ? "X" : "Y";
        }
    case SDL_GAMEPAD_BUTTON_BACK: return "Select";
    case SDL_GAMEPAD_BUTTON_GUIDE: return "Home";
    case SDL_GAMEPAD_BUTTON_START: return "Start";
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "L3";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R3";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "L1";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "R1";
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-pad up";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-pad down";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-pad left";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-pad right";
    case axis_source(SDL_GAMEPAD_AXIS_LEFTX, false): return "Stick left";
    case axis_source(SDL_GAMEPAD_AXIS_LEFTX, true): return "Stick right";
    case axis_source(SDL_GAMEPAD_AXIS_LEFTY, false): return "Stick up";
    case axis_source(SDL_GAMEPAD_AXIS_LEFTY, true): return "Stick down";
    case axis_source(SDL_GAMEPAD_AXIS_RIGHTX, false): return "R stick left";
    case axis_source(SDL_GAMEPAD_AXIS_RIGHTX, true): return "R stick right";
    case axis_source(SDL_GAMEPAD_AXIS_RIGHTY, false): return "R stick up";
    case axis_source(SDL_GAMEPAD_AXIS_RIGHTY, true): return "R stick down";
    case axis_source(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true): return "L2";
    case axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true): return "R2";
    default: return "Button " + std::to_string(source + 1);
    }
}

void map_triggers(SDL_Gamepad* pad) {
    char* now = SDL_GetGamepadMapping(pad);
    const std::string m = now ? now : "";
    SDL_free(now);
    if (!m.empty() && m.find("trigger:") == std::string::npos)
        SDL_SetGamepadMapping(SDL_GetGamepadID(pad), (m + (m.back() == ',' ? "" : ",") + "lefttrigger:b15,righttrigger:b16,").c_str());
}

void map_unknown(SDL_JoystickID id) {
    if (SDL_IsGamepad(id)) return;
    SDL_Joystick* j = SDL_OpenJoystick(id);
    if (!j) return;
    const int buttons = SDL_GetNumJoystickButtons(j), axes = SDL_GetNumJoystickAxes(j), hats = SDL_GetNumJoystickHats(j);
    if (buttons >= 2 && (axes >= 2 || hats || buttons >= 6)) {
        char guid[33];
        SDL_GUIDToString(SDL_GetJoystickGUID(j), guid, sizeof guid);
        std::string name = SDL_GetJoystickName(j) ? SDL_GetJoystickName(j) : "Controller";
        std::replace(name.begin(), name.end(), ',', ' ');
        std::string m = std::string(guid) + "," + name + ",";
        // the usual order of plain USB pads
        const char* order[] = {"a", "b", "x", "y", "leftshoulder", "rightshoulder", "back", "start", "leftstick", "rightstick", "guide"};
        for (int i = 0; i < buttons && i < 11; i++) m += std::string(order[i]) + ":b" + std::to_string(i) + ",";
        if (axes >= 2) m += "leftx:a0,lefty:a1,";
        if (axes >= 4) m += "rightx:a2,righty:a3,";
        if (hats) m += "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,";
        if (SDL_AddGamepadMapping(m.c_str()) < 0) SDL_Log("controller %s: %s", name.c_str(), SDL_GetError());
    }
    SDL_CloseJoystick(j);
}

} // namespace ui
