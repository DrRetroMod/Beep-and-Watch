#include "controls.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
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
    if (slot == kSlotLibrary) return "Back to the library";
    if (slot == kSlotOptions) return "Options";
    std::string own;
    for (int i = 0; i < g.input_count; i++) if (slot_of(g, g.inputs[i]) == slot && g.inputs[i].label) { own = g.inputs[i].label; break; }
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
    case Action::GameA: return "Game A";
    case Action::GameB: return "Game B";
    case Action::Time: return "Time";
    case Action::Alarm: return "Alarm";
    case Action::Acl: return "Reset";
    default: return "";
    }
    if (own.size() < 3) return t; // MAME uses "1".."4" for the numbered Flagman buttons
    return own.rfind("P1 ", 0) == 0 || own.rfind("P2 ", 0) == 0 ? own.substr(3) : own;
}

// One player: arrows or WASD. Left/right pairs: WASD and the arrows.
// Two players at one keyboard: WASD + Space, and arrows + Return.
static std::vector<int> standard(Device d, int slot) {
    const auto stick = [](int axis, bool positive) { return axis_source(axis, positive); };
    const int player = slot / 100;
    if (d == kPad) switch (slot % 100) {
    case int(Action::Up): case int(Action::LUp): return {SDL_GAMEPAD_BUTTON_DPAD_UP, stick(SDL_GAMEPAD_AXIS_LEFTY, false)};
    case int(Action::Down): case int(Action::LDown): return {SDL_GAMEPAD_BUTTON_DPAD_DOWN, stick(SDL_GAMEPAD_AXIS_LEFTY, true)};
    case int(Action::Left): case int(Action::LLeft): return {SDL_GAMEPAD_BUTTON_DPAD_LEFT, stick(SDL_GAMEPAD_AXIS_LEFTX, false)};
    case int(Action::Right): case int(Action::LRight): return {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, stick(SDL_GAMEPAD_AXIS_LEFTX, true)};
    case int(Action::RUp): return {SDL_GAMEPAD_BUTTON_NORTH, stick(SDL_GAMEPAD_AXIS_RIGHTY, false)};
    case int(Action::RDown): return {SDL_GAMEPAD_BUTTON_SOUTH, stick(SDL_GAMEPAD_AXIS_RIGHTY, true)};
    case int(Action::RLeft): return {SDL_GAMEPAD_BUTTON_WEST, stick(SDL_GAMEPAD_AXIS_RIGHTX, false)};
    case int(Action::RRight): return {SDL_GAMEPAD_BUTTON_EAST, stick(SDL_GAMEPAD_AXIS_RIGHTX, true)};
    case int(Action::Button1): return {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST};
    case int(Action::Button2): return {SDL_GAMEPAD_BUTTON_WEST};
    case int(Action::Button3): return {SDL_GAMEPAD_BUTTON_NORTH};
    case int(Action::GameA): return {SDL_GAMEPAD_BUTTON_START};
    case int(Action::GameB): return {SDL_GAMEPAD_BUTTON_BACK};
    case int(Action::Time): return {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER};
    case int(Action::Alarm): return {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER};
    case kSlotLibrary: return {SDL_GAMEPAD_BUTTON_RIGHT_STICK};
    case kSlotOptions: return {SDL_GAMEPAD_BUTTON_LEFT_STICK};
    default: return {};
    }
    const auto keys = [&](int arrow, int letter) { return player == 0 ? std::vector<int>{arrow, letter} : std::vector<int>{player == 1 ? letter : arrow}; };
    switch (slot % 100) {
    case int(Action::Up): return keys(SDL_SCANCODE_UP, SDL_SCANCODE_W);
    case int(Action::Down): return keys(SDL_SCANCODE_DOWN, SDL_SCANCODE_S);
    case int(Action::Left): return keys(SDL_SCANCODE_LEFT, SDL_SCANCODE_A);
    case int(Action::Right): return keys(SDL_SCANCODE_RIGHT, SDL_SCANCODE_D);
    case int(Action::Button1): return keys(player ? SDL_SCANCODE_RETURN : SDL_SCANCODE_SPACE, player ? SDL_SCANCODE_SPACE : SDL_SCANCODE_RETURN);
    case int(Action::Button2): return player == 2 ? std::vector<int>{} : std::vector<int>{SDL_SCANCODE_X};
    case int(Action::Button3): return player == 2 ? std::vector<int>{} : std::vector<int>{SDL_SCANCODE_C};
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
    case kSlotLibrary: return {SDL_SCANCODE_ESCAPE};
    case kSlotOptions: return {SDL_SCANCODE_O};
    default: return {};
    }
}

std::vector<int> Controls::get(const std::string& game, Device d, int slot) const {
    const int k = key(d, slot);
    for (const std::string& who : {game, std::string()})
        if (const auto t = table_[d].find(who); t != table_[d].end())
            if (const auto s = t->second.find(k); s != t->second.end()) return s->second;
    return standard(d, slot);
}

bool Controls::bound(const gw::GameInfo& g, Device d, int slot, int source) const {
    const auto s = get(g.id, d, slot);
    return std::find(s.begin(), s.end(), source) != s.end();
}

std::string Controls::assign(const gw::GameInfo& g, bool only_this, Device d, int slot, int source) {
    const std::string who = only_this ? g.id : "";
    const auto app = [](int s) { return s >= kSlotLibrary && s <= kSlotOptions; };
    // Everything that some game has together with this slot: those must not share a button
    const auto together = [&](int with) {
        std::set<int> all{kSlotLibrary, kSlotOptions};
        const auto add = [&](const gw::GameInfo& o) {
            const auto s = slots_of(o);
            if (app(with) || std::any_of(s.begin(), s.end(), [&](int x) { return key(d, x) == key(d, with); })) for (int x : s) all.insert(key(d, x));
        };
        if (only_this) add(g); else for (auto* o : gw::all_games()) add(*o);
        all.erase(key(d, with));
        return all;
    };
    const auto put = [&](int s, std::vector<int> v) {
        if (!only_this) if (const auto t = table_[d].find(g.id); t != table_[d].end()) { t->second.erase(key(d, s)); if (t->second.empty()) table_[d].erase(t); }
        table_[d][who][key(d, s)] = std::move(v);
    };
    const auto old = get(g.id, d, slot);
    const auto mine = slots_of(g);
    std::string moved;
    put(slot, {source});
    if (!only_this) if (const auto t = table_[d].find(g.id); t != table_[d].end()) // this game's own settings must not get in the way
        for (auto e = t->second.begin(); e != t->second.end();) e = std::count(e->second.begin(), e->second.end(), source) ? t->second.erase(e) : std::next(e);
    for (int o : together(slot)) {
        auto v = get(who, d, o);
        const auto at = std::find(v.begin(), v.end(), source);
        if (at == v.end()) continue;
        v.erase(at);
        if (v.empty()) { // it gets the old button if that is free wherever it is needed, or else a spare one
            std::set<int> used;
            for (int x : together(o)) for (int n : get(who, d, x)) used.insert(n);
            for (int n : old) if (!used.count(n)) v.push_back(n);
            static const std::vector<int> spare[2] = {
                {SDL_SCANCODE_5, SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_Q, SDL_SCANCODE_E},
                {axis_source(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true), axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true), SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH}};
            for (int n : spare[d]) if (v.empty() && !used.count(n)) v.push_back(n);
        }
        put(o, v);
        for (int m : mine) if (key(d, m) == o) moved = slot_name(g, m);
        if (app(o)) moved = slot_name(g, o);
    }
    return moved;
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
