// Checks the control bindings of every game: nothing playable without a key and a button, nothing doubled, and changing them.
#include "../app/controls.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
using namespace ui;
static int bad = 0;
static void expect(bool ok, const std::string& what) { if (!ok) { bad++; std::printf("FAILED %s\n", what.c_str()); } }

// Two things in one game on the same key or button
static std::string doubled(const Controls& c, const gw::GameInfo& g) {
    for (Device d : {kKeys, kPad}) {
        const auto all = c.all(g, d);
        for (int player = 1; player <= 2; player++) {
            std::map<int, int> seen;
            auto slots = slots_of(g);
            slots.insert(slots.end(), std::begin(kAppSlots), std::end(kAppSlots));
            for (int s : slots) {
                if (d == kPad && s >= 100 && s / 100 != player) continue; // the other controller
                if (const auto a = all.find(d == kPad ? s % 100 : s); a != all.end()) for (int v : a->second) if (!seen.emplace(v, s).second) return std::string(g.id) + ": " + source_name(d, v) + " is both " + slot_name(g, seen[v]) + " and " + slot_name(g, s);
            }
        }
    }
    return "";
}

// Every game against what was agreed (controls_table.inc)
static int source_of(Device d, const std::string& n) {
    if (d == kKeys) {
        static const std::map<std::string, int> keys = {{"UP", SDL_SCANCODE_UP}, {"DOWN", SDL_SCANCODE_DOWN}, {"LEFT", SDL_SCANCODE_LEFT}, {"RIGHT", SDL_SCANCODE_RIGHT}, {"SPACE", SDL_SCANCODE_SPACE}, {"RETURN", SDL_SCANCODE_RETURN},
            {"BACKSPACE", SDL_SCANCODE_BACKSPACE}, {"SLASH", SDL_SCANCODE_SLASH}, {"KP_1", SDL_SCANCODE_KP_1}, {"KP_3", SDL_SCANCODE_KP_3}, {"KP_7", SDL_SCANCODE_KP_7}, {"KP_9", SDL_SCANCODE_KP_9}};
        if (const auto k = keys.find(n); k != keys.end()) return k->second;
        return n.size() == 1 && n[0] >= 'A' && n[0] <= 'Z' ? SDL_SCANCODE_A + n[0] - 'A' : n.size() == 1 && n[0] >= '1' && n[0] <= '9' ? SDL_SCANCODE_1 + n[0] - '1' : -1;
    }
    static const std::map<std::string, int> pad = {{"du", SDL_GAMEPAD_BUTTON_DPAD_UP}, {"dd", SDL_GAMEPAD_BUTTON_DPAD_DOWN}, {"dl", SDL_GAMEPAD_BUTTON_DPAD_LEFT}, {"dr", SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
        {"lu", axis_source(SDL_GAMEPAD_AXIS_LEFTY, false)}, {"ld", axis_source(SDL_GAMEPAD_AXIS_LEFTY, true)}, {"ll", axis_source(SDL_GAMEPAD_AXIS_LEFTX, false)}, {"lr", axis_source(SDL_GAMEPAD_AXIS_LEFTX, true)},
        {"ru", axis_source(SDL_GAMEPAD_AXIS_RIGHTY, false)}, {"rd", axis_source(SDL_GAMEPAD_AXIS_RIGHTY, true)}, {"rl", axis_source(SDL_GAMEPAD_AXIS_RIGHTX, false)}, {"rr", axis_source(SDL_GAMEPAD_AXIS_RIGHTX, true)},
        {"S", SDL_GAMEPAD_BUTTON_SOUTH}, {"E", SDL_GAMEPAD_BUTTON_EAST}, {"W", SDL_GAMEPAD_BUTTON_WEST}, {"N", SDL_GAMEPAD_BUTTON_NORTH}, {"L1", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, {"R1", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
        {"L2", axis_source(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true)}, {"R2", axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true)}, {"start", SDL_GAMEPAD_BUTTON_START}, {"select", SDL_GAMEPAD_BUTTON_BACK}};
    const auto b = pad.find(n);
    return b == pad.end() ? -1 : b->second;
}
static void agreed() {
    static const struct { const char *game, *action, *pad, *keys; } table[] = {
#include "controls_table.inc"
    };
    const char* names[] = {"Up", "Down", "Left", "Right", "LUp", "LDown", "LLeft", "LRight", "RUp", "RDown", "RLeft", "RRight", "Button1", "Button2", "Button3", "GameA", "GameB", "Time", "Alarm", "Acl"};
    const Controls c;
    std::map<std::string, std::set<int>> seen;
    for (auto& t : table) {
        const auto* g = gw::find_game(t.game);
        std::string a = t.action;
        int slot = 0;
        if (a[0] == 'P' && a[2] == '.') { slot = (a[1] - '0') * 100; a = a.substr(3); }
        const auto n = std::find(std::begin(names), std::end(names), a);
        expect(g && n != std::end(names), std::string("table: ") + t.game + " " + t.action);
        if (!g || n == std::end(names)) continue;
        slot += int(n - names);
        seen[t.game].insert(slot);
        for (const Device d : {kPad, kKeys}) {
            std::istringstream in(d == kPad ? t.pad : t.keys);
            std::vector<int> want;
            for (std::string s; in >> s;) { want.push_back(source_of(d, s)); expect(want.back() >= 0, "table: " + s); }
            auto is = c.get(t.game, d, slot);
            const std::string what = std::string(t.game) + " " + t.action + (d == kPad ? " on the controller" : " on the keyboard");
            expect(is.empty() == want.empty() && (is.empty() || is[0] == want[0]), what + ": shown first");
            std::sort(is.begin(), is.end()); std::sort(want.begin(), want.end());
            expect(is == want, what);
        }
    }
    for (auto* g : gw::all_games()) if (!*g->parent) { const auto s = slots_of(*g); expect(seen[g->id] == std::set<int>(s.begin(), s.end()), std::string(g->id) + ": all in the table"); }
    // other versions of a unit are played like it
    for (auto* g : gw::all_games()) if (*g->parent) for (int s : slots_of(*g)) for (const Device d : {kPad, kKeys}) if (const auto* p = gw::find_game(g->parent)) {
        const auto has = slots_of(*p);
        if (std::find(has.begin(), has.end(), s) != has.end()) expect(c.get(g->id, d, s) == c.get(p->id, d, s), std::string(g->id) + " like " + p->id + ": " + slot_name(*g, s));
    }
}

int main() {
    SDL_Init(SDL_INIT_EVENTS);
    agreed();
    Controls c;
    for (auto* g : gw::all_games()) {
        expect(doubled(c, *g).empty(), doubled(c, *g));
        bool second = false;
        for (int i = 0; i < g->input_count; i++) second |= g->inputs[i].player != 0;
        for (int s : slots_of(*g)) {
            expect(!c.get(g->id, kKeys, s).empty(), std::string(g->id) + ": no key for " + slot_name(*g, s));
            if (const int a = s % 100; a != int(gw::Action::Acl) && a != int(gw::Action::Time) && a != int(gw::Action::Alarm)) expect(!c.get(g->id, kPad, s).empty(), std::string(g->id) + ": no button for " + slot_name(*g, s));
            expect(!slot_name(*g, s).empty(), std::string(g->id) + ": action without a name");
        }
        if (second && !two_player(*g)) std::printf("note: %s has inputs of player 2 on one set of keys\n", g->id);
    }
    const auto pad = [&](const char* game, gw::Action act, int source) { expect(c.bound(*gw::find_game(game), kPad, int(act), source), std::string(game) + " follows its unit"); };
    pad("gnw_pinball", gw::Action::Left, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER); pad("gnw_pinball", gw::Action::Right, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    pad("gnw_mickdon", gw::Action::Up, SDL_GAMEPAD_BUTTON_DPAD_UP); pad("gnw_mickdon", gw::Action::Left, SDL_GAMEPAD_BUTTON_WEST);
    pad("gnw_cgrab", gw::Action::Left, SDL_GAMEPAD_BUTTON_DPAD_LEFT); pad("gnw_cgrab", gw::Action::Up, SDL_GAMEPAD_BUTTON_NORTH);
    pad("gnw_stennis", gw::Action::Button1, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER); pad("gnw_bjack", gw::Action::LDown, SDL_GAMEPAD_BUTTON_SOUTH);
    pad("gnw_dkong", gw::Action::Button1, SDL_GAMEPAD_BUTTON_EAST); pad("gnw_egg", gw::Action::RUp, SDL_GAMEPAD_BUTTON_NORTH);
    for (auto* g : gw::all_games()) { // names in one game differ, apart from the players
        std::set<std::string> names;
        for (int s : slots_of(*g)) expect(names.insert(std::to_string(s / 100) + slot_name(*g, s)).second, std::string(g->id) + ": two are called " + slot_name(*g, s));
    }
    const auto& ball = *gw::find_game("gnw_ball");
    const auto& kong = *gw::find_game("gnw_dkong");
    const int left = int(gw::Action::Left), jump = int(gw::Action::Button1), right = int(gw::Action::Right);
    // for every game: each action onto each button some other action has, in turn; never a double, never something lost
    for (bool only : {false, true}) for (auto* g : gw::all_games()) for (Device d : {kKeys, kPad}) {
        const auto slots = slots_of(*g);
        for (int s : slots) for (int o : slots) {
            Controls t;
            const auto v = t.get(g->id, d, o);
            if (s == o || v.empty() || (d == kPad && s % 100 == o % 100)) continue;
            t.assign(*g, only, d, s, v[0]);
            expect(t.get(g->id, d, s) == std::vector<int>{v[0]}, std::string(g->id) + ": change arrived");
            const auto twice = doubled(t, *g);
            expect(twice.empty(), "after a change, " + twice);
            if (!Controls().get(g->id, d, s).empty()) expect(!t.get(g->id, d, o).empty(), std::string(g->id) + ": " + slot_name(*g, o) + " left without");
            if (!only) for (auto* h : gw::all_games()) { const auto other = doubled(t, *h); expect(other.empty(), std::string(g->id) + " changed for all games: " + other); }
        }
    }
    // for all games at once, without a game (the library's settings): it arrives in every game that has it, never a double, never something lost
    static const gw::GameInfo none = [] { gw::GameInfo g{}; g.id = g.title = ""; return g; }();
    for (Device d : {kKeys, kPad}) {
        const auto slots = general_slots();
        for (int s : slots) for (int o : slots) {
            const auto v = Controls().usual(d, o);
            if (s == o || v.empty()) continue;
            Controls t;
            t.assign(none, false, d, s, v[0]);
            expect(t.usual(d, s) == std::vector<int>{v[0]}, slot_name(none, s) + ": shown for all games");
            for (auto* h : gw::all_games()) {
                const auto has = slots_of(*h);
                if (std::find(has.begin(), has.end(), s) != has.end()) expect(t.bound(*h, d, s, v[0]), std::string(h->id) + ": " + slot_name(*h, s) + " for all games did not arrive");
                const auto twice = doubled(t, *h);
                expect(twice.empty(), slot_name(none, s) + " for all games: " + twice);
                if (!Controls().get(h->id, d, s).empty()) for (int x : has) if (!Controls().get(h->id, d, x).empty()) expect(!t.get(h->id, d, x).empty(), std::string(h->id) + ": " + slot_name(*h, x) + " left without");
            }
        }
    }
    c.assign(kong, false, kPad, jump, axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true));
    c.assign(ball, true, kKeys, left, SDL_SCANCODE_J);
    expect(c.bound(kong, kKeys, left, SDL_SCANCODE_LEFT) && c.bound(ball, kKeys, left, SDL_SCANCODE_J), "one game only");
    const auto file = (std::filesystem::temp_directory_path() / "beepwatch-controls-test.txt").u8string();
    c.save(file);
    Controls r;
    r.load(file);
    std::filesystem::remove(std::filesystem::u8path(file));
    expect(r.bound(kong, kPad, jump, axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true)) && r.bound(ball, kKeys, left, SDL_SCANCODE_J) && r.own("gnw_ball") && !r.own("gnw_dkong"), "saved and loaded");
    r.assign(ball, false, kKeys, left, SDL_SCANCODE_H);
    expect(r.bound(ball, kKeys, left, SDL_SCANCODE_H), "a change for all games also reaches a game with its own");
    r.reset("");
    expect(r.get("gnw_ball", kKeys, right) == Controls().get("gnw_ball", kKeys, right) && !r.own("gnw_ball"), "back to standard");
    { // settings of 0.0.1: a button for the library and one for Options, both open the menu now
        { std::ofstream f(std::filesystem::u8path(file)); f << "pad * 90 5\npad * 0 8\nkeys gnw_ball 90 20\nkeys gnw_ball 91 25\n"; }
        Controls o;
        o.load(file);
        std::filesystem::remove(std::filesystem::u8path(file));
        expect(o.get("gnw_dkong", kPad, kSlotMenu) == std::vector<int>({SDL_GAMEPAD_BUTTON_LEFT_STICK, 5}), "old library button opens the menu");
        expect(o.get("gnw_ball", kKeys, kSlotMenu) == std::vector<int>({25, 20}), "old library and Options keys both open the menu");
        expect(o.bound(kong, kPad, 0, SDL_GAMEPAD_BUTTON_RIGHT_STICK) && !o.bound(kong, kPad, kSlotLayout, SDL_GAMEPAD_BUTTON_RIGHT_STICK), "the user's own use of the right stick stays");
        for (auto* g : gw::all_games()) expect(doubled(o, *g).empty(), "old settings: " + doubled(o, *g));
    }
    { // settings of 0.0.4 with buttons for the clock, which are now the shoulders of a game: the user's choice wins, the game keeps its others
        const int L2 = axis_source(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true), time = int(gw::Action::Time), alarm = int(gw::Action::Alarm);
        { std::ofstream f(std::filesystem::u8path(file)); f << "pad * " << time << " " << L2 << "\npad gnw_egg " << alarm << " 10\npad gnw_ball 2 9\nkeys * " << kSlotLayout << " 9\n"; }
        Controls o;
        o.load(file);
        std::filesystem::remove(std::filesystem::u8path(file));
        expect(o.get("gnw_dkong", kPad, time) == std::vector<int>{L2} && !o.bound(kong, kPad, jump, L2) && o.bound(kong, kPad, jump, axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true)), "0.0.4: Time on L2 stays");
        expect(o.get("gnw_egg", kPad, alarm) == std::vector<int>{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER} && !o.bound(*gw::find_game("gnw_egg"), kPad, int(gw::Action::RUp), SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER), "0.0.4: Alarm on R1 in one game stays");
        expect(o.get("gnw_ball", kPad, left) == std::vector<int>{SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, "0.0.4: only L1 stays only L1");
        expect(o.get("gnw_ball", kKeys, kSlotLayout) == std::vector<int>{SDL_SCANCODE_F}, "0.0.4: F for the next layout stays");
        for (auto* g : gw::all_games()) expect(doubled(o, *g).empty(), "settings of 0.0.4: " + doubled(o, *g));
    }
    std::printf(bad ? "%d FAILED\n" : "all passed\n", bad);
    return bad != 0;
}
