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
    };
    if (const auto p = printed.find({id, Action(slot)}); p != printed.end()) return p->second;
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
struct Unit { bool pair, corners, rockers_lr, rockers_ud, hit_left, cards; };
static Unit unit_of(const gw::GameInfo& g) {
    const std::string id = g.id;
    const auto has = [&](Action a) { for (int i = 0; i < g.input_count; i++) if (g.inputs[i].action == a) return true; return false; };
    Unit u{};
    u.pair = has(Action::Left) && !has(Action::Up) && !has(Action::Button1); // one button for each thumb
    u.corners = has(Action::LUp);
    u.rockers_lr = id == "gnw_mickdon" || id == "gnw_squish";                // up/down at the left thumb, left/right at the right one
    u.rockers_ud = id == "gnw_cgrab";                                        // the other way round
    u.hit_left = id == "gnw_stennis";                                        // hit at the left thumb, up/down at the right one
    u.cards = id == "gnw_bjack";
    return u;
}

static std::vector<int> standard_pad(const gw::GameInfo& g, int slot) {
    const Unit u = unit_of(g);
    const auto stick = [](int axis, bool positive) { return axis_source(axis, positive); };
    const int up = stick(SDL_GAMEPAD_AXIS_LEFTY, false), down = stick(SDL_GAMEPAD_AXIS_LEFTY, true), left = stick(SDL_GAMEPAD_AXIS_LEFTX, false), right = stick(SDL_GAMEPAD_AXIS_LEFTX, true);
    const int up2 = stick(SDL_GAMEPAD_AXIS_RIGHTY, false), down2 = stick(SDL_GAMEPAD_AXIS_RIGHTY, true), left2 = stick(SDL_GAMEPAD_AXIS_RIGHTX, false), right2 = stick(SDL_GAMEPAD_AXIS_RIGHTX, true);
    const int l2 = stick(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true), r2 = stick(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true);
    const int A = SDL_GAMEPAD_BUTTON_SOUTH, B = SDL_GAMEPAD_BUTTON_EAST, X = SDL_GAMEPAD_BUTTON_WEST, Y = SDL_GAMEPAD_BUTTON_NORTH, L1 = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, R1 = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
    std::vector<int> v;
    const auto also = [&](bool when, std::initializer_list<int> more) { if (when) v.insert(v.end(), more); return v; };
    if (u.cards) switch (Action(slot)) {
    case Action::LDown: return {A, SDL_GAMEPAD_BUTTON_DPAD_DOWN}; // hit
    case Action::RDown: return {B, SDL_GAMEPAD_BUTTON_DPAD_RIGHT}; // stand
    case Action::LUp: return {X, SDL_GAMEPAD_BUTTON_DPAD_LEFT};   // double down
    case Action::RUp: return {Y, SDL_GAMEPAD_BUTTON_DPAD_UP};     // enter
    default: break;
    }
    switch (slot % 100) {
    case int(Action::Up): v = {SDL_GAMEPAD_BUTTON_DPAD_UP, up}; also(u.rockers_ud, {Y}); return also(u.rockers_ud || u.hit_left, {up2});
    case int(Action::Down): v = {SDL_GAMEPAD_BUTTON_DPAD_DOWN, down}; also(u.rockers_ud, {A}); return also(u.rockers_ud || u.hit_left, {down2});
    case int(Action::Left): v = {SDL_GAMEPAD_BUTTON_DPAD_LEFT}; also(u.pair, {X, L1}); also(u.rockers_lr, {X, left2}); return also(true, {left});
    case int(Action::Right): v = {SDL_GAMEPAD_BUTTON_DPAD_RIGHT}; also(u.pair, {B, R1, A}); also(u.rockers_lr, {B, right2}); return also(true, {right});
    case int(Action::LUp): return {SDL_GAMEPAD_BUTTON_DPAD_UP, up};
    case int(Action::LDown): return {SDL_GAMEPAD_BUTTON_DPAD_DOWN, down};
    case int(Action::LLeft): return {SDL_GAMEPAD_BUTTON_DPAD_LEFT, left};
    case int(Action::LRight): return {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, right};
    case int(Action::RUp): return {Y, up2};
    case int(Action::RDown): return {A, down2};
    case int(Action::RLeft): return {X, left2};
    case int(Action::RRight): return {B, right2};
    case int(Action::Button1): v = {A, B, X, Y}; return also(u.hit_left, {L1}); // no unit has a second one
    case int(Action::GameA): return {SDL_GAMEPAD_BUTTON_START};
    case int(Action::GameB): return {SDL_GAMEPAD_BUTTON_BACK};
    case int(Action::Time): v = {l2}; return also(!u.pair && !u.hit_left, {L1}); // small controllers have only L1 and R1
    case int(Action::Alarm): v = {r2}; return also(!u.pair && !u.hit_left, {R1});
    case kSlotMenu: return {SDL_GAMEPAD_BUTTON_LEFT_STICK};
    case kSlotLayout: return {SDL_GAMEPAD_BUTTON_RIGHT_STICK}; // held: swaps the screens
    default: return {};
    }
}

// One player: arrows or WASD. Left/right pairs: WASD and the arrows.
// Two players at one keyboard: WASD + Space, and arrows + Return.
static std::vector<int> standard_keys(const gw::GameInfo& g, int slot) {
    const int player = slot / 100;
    const std::string id = g.id;
    if (unit_of(g).cards) switch (Action(slot)) { // by name, or by place
    case Action::LDown: return {SDL_SCANCODE_H, SDL_SCANCODE_LEFT};
    case Action::RDown: return {SDL_SCANCODE_S, SDL_SCANCODE_RIGHT};
    case Action::LUp: return {SDL_SCANCODE_D, SDL_SCANCODE_UP};
    case Action::RUp: return {SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE, SDL_SCANCODE_DOWN};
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
        if (id == "gnw_mbaway" || id == "gnw_ssparky") v.insert(v.end(), {SDL_SCANCODE_UP, SDL_SCANCODE_W}); // "up/down", and a shot upwards
        if (id == "gnw_mbaway") v.insert(v.end(), {SDL_SCANCODE_DOWN, SDL_SCANCODE_S});
        return v;
    }
    case int(Action::LUp): return {SDL_SCANCODE_W};
    case int(Action::LDown): return {SDL_SCANCODE_S};
    case int(Action::LLeft): return {SDL_SCANCODE_A};
    case int(Action::LRight): return {SDL_SCANCODE_D};
    case int(Action::RUp): return {SDL_SCANCODE_UP};
    case int(Action::RDown): return {SDL_SCANCODE_DOWN};
    case int(Action::RLeft): return {SDL_SCANCODE_LEFT};
    case int(Action::RRight): return {SDL_SCANCODE_RIGHT};
    case int(Action::GameA): return {SDL_SCANCODE_1};
    case int(Action::GameB): return {SDL_SCANCODE_2};
    case int(Action::Time): return {SDL_SCANCODE_3};
    case int(Action::Alarm): return {SDL_SCANCODE_4};
    case int(Action::Acl): return {SDL_SCANCODE_BACKSPACE};
    case kSlotMenu: return {SDL_SCANCODE_O}; // and Escape, always
    case kSlotLayout: return {SDL_SCANCODE_F};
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

std::string source_name(Device d, int source, SDL_Gamepad* pad) {
    if (d == kKeys) {
        const std::string n = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_Scancode(source), SDL_KMOD_NONE, false));
        return !n.empty() ? n : SDL_GetScancodeName(SDL_Scancode(source));
    }
    switch (source) {
    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_EAST: case SDL_GAMEPAD_BUTTON_WEST: case SDL_GAMEPAD_BUTTON_NORTH:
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
