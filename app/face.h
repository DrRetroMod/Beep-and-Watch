// The device controller: a whole display, or part of one, that looks like the face of the unit, with its buttons in it.
// Everything is taken from the user's artwork when a game is opened and kept in memory only.
#pragma once
#include "game.h"

namespace ui {

class Face {
public:
    struct Want {
        SDL_FRect area{};                // what it covers, in pixels
        float mm = 10;                   // pixels per millimetre
        bool buttons = true;             // or just the surface
        bool sides = false;              // the game goes between the buttons
        bool menu = true;                // with the app's own menu button
        std::vector<SDL_FRect> holes;    // LCDs in it
        std::vector<SDL_FRect> keep;     // other things that will be drawn on it
    };
    struct Size { int input; float w, h; }; // of the button itself, in mm

    // Finds places for everything. `rest`: with `sides`, what is left for the game. False: this artwork does not have it all, or it would get too small.
    bool plan(SDL_Renderer* r, GameView& v, const Want& w, SDL_FRect& rest);
    // Makes the picture, around the holes. Only the surface, if plan() failed: false if there is not even that.
    bool paint(SDL_Renderer* r, GameView& v, const std::vector<SDL_FRect>& holes);
    void draw(Gfx& g, GameView& v, bool pressed = true);
    bool ready() const { return bool(picture_); }
    Color colour() const { return base_; }
    std::vector<HitArea> hits;           // the buttons, on the display
    SDL_FRect menu{};                    // the app's own button: the area to touch
    std::vector<Size> sizes;

private:
    struct Atom { gw::RectF cut; int part; uint16_t flags; float down, right, zoom; gw::RectF seen; SDL_FRect box; }; // seen: what there is to see in the cut
    struct Group { std::vector<Atom> atoms; float k = 0, size = 0, mm = 0; gw::RectF all; SDL_FRect box; uint16_t flags = 0; }; // all: with the parts moved, in view units; k: pixels per view unit
    std::map<int, Group> groups_, columns_, rows_; // the last two: the small buttons as on the unit, and next to each other
    Want want_;
    Color base_{0, 0, 0};
    Texture picture_;
    bool surface(SDL_Renderer* r, GameView& v, int part, float k, int w, int h, std::vector<uint8_t>& out, Color& mean);
    bool load(SDL_Renderer* r, GameView& v);
    void place(Group& g, float x, float y);
    static gw::RectF moved(const Atom& a, const gw::RectF& part); // where this part of the atom ends up, in view units
    void logos(const std::vector<SDL_FRect>& holes);
    const GameView* loaded_ = nullptr;
    int loaded_view_ = -1;
    std::vector<SDL_FRect> plates_, fields_; // of the second surface
    SDL_FRect sign_{};                   // the menu button as drawn
    bool flip_ = false;                  // only the second one is used
    uint16_t second_ = 0;                 // how the second surface is shaped
};

} // namespace ui
