// Checks the control bindings of every game: nothing playable without a key and a button, nothing doubled, and changing them.
#include "../app/controls.h"
#include <cstdio>
#include <filesystem>
#include <set>
using namespace ui;
static int bad = 0;
static void expect(bool ok, const std::string& what) { if (!ok) { bad++; std::printf("FAILED %s\n", what.c_str()); } }

// Two things in one game on the same key or button
static std::string doubled(const Controls& c, const gw::GameInfo& g) {
    for (Device d : {kKeys, kPad})
        for (int player = 1; player <= 2; player++) {
            std::map<int, int> seen;
            auto slots = slots_of(g);
            slots.push_back(kSlotLibrary); slots.push_back(kSlotOptions);
            for (int s : slots) {
                if (d == kPad && s >= 100 && s / 100 != player) continue; // the other controller
                for (int v : c.get(g.id, d, s)) if (!seen.emplace(v, s).second) return std::string(g.id) + ": " + source_name(d, v) + " is both " + slot_name(g, seen[v]) + " and " + slot_name(g, s);
            }
        }
    return "";
}

int main() {
    SDL_Init(SDL_INIT_EVENTS);
    Controls c;
    for (auto* g : gw::all_games()) {
        expect(doubled(c, *g).empty(), doubled(c, *g));
        bool second = false;
        for (int i = 0; i < g->input_count; i++) second |= g->inputs[i].player != 0;
        for (int s : slots_of(*g)) {
            expect(!c.get(g->id, kKeys, s).empty(), std::string(g->id) + ": no key for " + slot_name(*g, s));
            if (s % 100 != int(gw::Action::Acl)) expect(!c.get(g->id, kPad, s).empty(), std::string(g->id) + ": no button for " + slot_name(*g, s));
            expect(!slot_name(*g, s).empty(), std::string(g->id) + ": action without a name");
        }
        if (second && !two_player(*g)) std::printf("note: %s has inputs of player 2 on one set of keys\n", g->id);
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
            expect(doubled(t, *g).empty(), "after a change, " + doubled(t, *g));
            if (!Controls().get(g->id, d, s).empty()) expect(!t.get(g->id, d, o).empty(), std::string(g->id) + ": " + slot_name(*g, o) + " left without");
            if (!only) for (auto* h : gw::all_games()) expect(doubled(t, *h).empty(), std::string(g->id) + " changed for all games: " + doubled(t, *h));
        }
    }
    c.assign(kong, false, kPad, jump, axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true));
    c.assign(ball, true, kKeys, left, SDL_SCANCODE_J);
    expect(c.bound(kong, kKeys, left, SDL_SCANCODE_LEFT) && c.bound(ball, kKeys, left, SDL_SCANCODE_J), "one game only");
    const auto file = (std::filesystem::temp_directory_path() / "crystal32-controls-test.txt").u8string();
    c.save(file);
    Controls r;
    r.load(file);
    std::filesystem::remove(std::filesystem::u8path(file));
    expect(r.bound(kong, kPad, jump, axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true)) && r.bound(ball, kKeys, left, SDL_SCANCODE_J) && r.own("gnw_ball") && !r.own("gnw_dkong"), "saved and loaded");
    r.assign(ball, false, kKeys, left, SDL_SCANCODE_H);
    expect(r.bound(ball, kKeys, left, SDL_SCANCODE_H), "a change for all games also reaches a game with its own");
    r.reset("");
    expect(r.get("gnw_ball", kKeys, right) == Controls().get("gnw_ball", kKeys, right) && !r.own("gnw_ball"), "back to standard");
    std::printf(bad ? "%d FAILED\n" : "all passed\n", bad);
    return bad != 0;
}
