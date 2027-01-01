// The device controller: a whole display, or part of one, that looks like the face of the unit, with its buttons in it.
// Everything is taken from the user's artwork when a game is opened. The finished picture is kept in the app's own folder, as the
// library's are, so that it is there at once the next time (pictures.cpp).
#pragma once
#include "game.h"
#include <functional>

namespace ui {

// The parts it is made of, and how they are cut (face.inc)
enum class Part : uint8_t { Left, Right, Small, Tiny, Name, Logo, Art, Art2, Base, Second };
// Tiny: ACL and Alarm. Name: the game's, with the character where that is one picture; it gets its place first. Base: where to look for a clean piece of the surface. Second: the same for the other surface of the unit.
enum : uint32_t {
    fSecond = 1,  // lies on the other surface
    fHard = 2,    // a plate of its own on the unit, with clean edges
    fBand = 4,    // the lines behind it run on across the display
    fEach = 8,    // Second: a plate around each thumb's part, with a line along it
    fUnder = 16,  // Second: one field behind both thumbs' parts
    fTop = 32,    // Second: along the top, further down in the middle
    fBottom = 64, // Second: the lower part of the display
    fFlat = 128,  // one colour behind it, whatever is at its edges
    fKeep = 256,  // reaches the edges and is wanted all the same
    fRow = 512,   // Second: a plate behind the small ones
    fPill = 2048, // with fHard: round ends
    fBeside = 1u << 20, // may reach out of the box of the family, which keeps room for it
    fClean = 4096, // with fHard: without what reaches the edges (the lines beside a name)
    fClear = 8192, // lettering that is close to the colour behind it, made easier to read
    fDrawn = 16384, // a name that is a drawing: larger than plain letters
    fLine = 32768, // Second, with fRow: a line runs through behind the buttons
    fFine = 65536, // fine print: small marks belong to it
    fOnly = 1024, // just what the button is on, not what is printed around it
};

class Face {
public:
    enum class Between : uint8_t { No, Stacked, Row, Alone }; // the LCDs in the middle of a display held sideways, as large as they can be: both above each other, or next to each other; or the only one
    struct Want {
        SDL_FRect area{};                // what it covers, in pixels
        float mm = 10;                   // pixels per millimetre
        bool buttons = true;             // or just the surface
        bool sides = false;              // the game goes between the buttons
        Between between = Between::No;   // with `sides`
        std::function<std::vector<SDL_FRect>(SDL_FRect)> lcds; // for `between`: where they are in an area
        int size = 0;                    // with Between::Alone: 1 or 2, one of the two sizes all of these games have there
        std::vector<SDL_FRect> cuts;     // for `between`: the camera, where nothing can be
        bool menu = true;                // with the app's own menu button
        bool two = false;                // both players have a controller there (rounds.cpp)
        bool hinge = false;              // the lower half of a fold-out unit: its LCD is the only hole, at the top
        bool open = false;               // the game display: just the surface around both LCDs, with what is printed on the unit
        bool bare = false;               // with `open`: just the surface, the rest is on the controller below
        Gfx* g = nullptr;                // to write on it
        std::vector<SDL_FRect> holes;    // LCDs in it
        std::vector<SDL_FRect> keep;     // other things that will be drawn on it
    };
    struct Size { int input; float w, h; SDL_FPoint at{-1, -1}; }; // of the button itself, in mm; at: its middle, if that is not the middle of what can be touched

    // Finds places for everything. `rest`: with `sides`, what is left for the game. False: this artwork does not have it all, or it would get too small.
    bool plan(SDL_Renderer* r, GameView& v, const Want& w, SDL_FRect& rest);
    // Makes the picture, around the holes. Only the surface, if plan() failed: false if there is not even that.
    bool paint(SDL_Renderer* r, GameView& v, const std::vector<SDL_FRect>& holes);
    void draw(Gfx& g, GameView& v, bool pressed = true, float alpha = 1);
    // The game's name as it is on the unit, on a small plate `high` pixels high; null if these pictures have none.
    std::shared_ptr<Flat> sign(GameView& v, int high);
    // The colours most of a finished surface has, long before there is one: [1] with buttons beside the screens. False: these pictures have none.
    bool plain(GameView& v, Color (&out)[2]);
    // plan() and paint() work with any renderer, also on another thread; draw() then makes textures for the one it gets.
    std::string facts() const;           // all but the picture, to keep in a file
    bool from_facts(const std::string& s, std::shared_ptr<Flat> picture); // a finished one, only to draw()
    std::shared_ptr<Flat> pixels() const { return pixels_; } // until it has been drawn
    const Want& want() const { return want_; }
    bool has_name = false;                 // the name of the game is on it, or there is none in these pictures
    bool ready() const { return picture_ || pixels_; }
    Color colour() const { return base_; }
    std::vector<HitArea> hits;           // the buttons, on the display
    SDL_FRect menu{};                    // the app's own button: the area to touch
    SDL_FRect menu_drawn() const { return sign_; } // what there is to see of it
    std::vector<Size> sizes;
    struct Body { int input; SDL_FRect box; bool cross; }; // the button itself, as large as it is seen; cross: all of the cross that this is one direction of
    std::vector<Body> bodies;

    std::string spots() const;           // for the tests: where everything is, in mm from the top left
    std::string family() const;          // for the tests: the first game of the family, "drawn" or "none"
    std::string drawn_;
    std::string drawn() const; // for the tests: how large the buttons of each part are, in mm
    std::string left_out() const;        // for the tests: which parts of this unit are known but not there; empty: none
    static bool two_sizes(const gw::GameInfo& g); // held sideways: one LCD of the usual shape, which can be large or small
    static bool rounds_game(const gw::GameInfo& g); // Micro Vs. System: the controllers are drawn, not cut out

private:
    struct Round { SDL_FRect box; float radius; int player; SDL_FPoint c, b; float cs, bs; SDL_FRect band; bool cross, button, small; }; // c, cs: the cross; b, bs: the button; small: just a button
    struct Down { int input; SDL_FRect box; Flat px; Texture t; };
    struct Press { SDL_FRect box; gw::RectF cut; };
    std::vector<Press> press_;           // the parts with buttons that the artwork has pictures of when pressed
    std::string spots_, family_name_, left_; // of one from a file
    std::vector<Round> rounds_;
    std::vector<Down> downs_;            // what changes when one is held
    bool arrange_rounds(SDL_Renderer* r, GameView& v, const Want& w, SDL_FRect& rest);
    void paint_rounds(SDL_Renderer* r, GameView& v, std::vector<uint8_t>& pic, int W, int H);
    std::map<int, SDL_FPoint> middles_;  // of the round buttons, as seen in the picture, in view units
    void find_middles(SDL_Renderer* r, GameView& v);
    SDL_FPoint middle_of(const HitArea& h) const;
    struct Atom { gw::RectF cut; int part; uint32_t flags; float down, right, zoom, turn; gw::RectF seen; SDL_FRect box; std::vector<gw::RectF> bits; gw::RectF own{}, below{}; float gap = 0, end = 0; }; // bits: where something is, in small squares, as fractions of the cut; none: everywhere
    // seen: what there is to see in the cut. own, below: the same for a small button and for the name under it, with nothing from gap to end; no name: gap 0
    struct Group { std::vector<Atom> atoms; float k = 0, size = 0, mm = 0; gw::RectF all; SDL_FRect box; uint32_t flags = 0; std::vector<gw::RectF> solid{}; float mid = 0; }; // all: with the parts moved, in view units; k: pixels per view unit. solid, mid: where the family has something, and the middle of its buttons, so that all of it are laid out the same
    static void part_names(Group& g);    // the names under the buttons of a row become parts of their own, each after its button
    std::map<int, Group> groups_, columns_, rows_; // the last two: the small buttons as on the unit, and next to each other
    std::map<int, Group> stacks_, trios_; // of a unit that has them next to each other: below each other, and without ACL and Alarm at their ends
    bool restack(SDL_Renderer* r, GameView& v, float width);
    float unit_width_ = 0;
    float between_ = 0;                  // how good the arrangement of arrange_between() is
    std::vector<std::pair<int, bool>> known_; // the parts face.inc has for this game; whether they could be cut out
    int family_ = -1;                    // which one this game belongs to
    void alike(Group*& name, Group*& logo); // both as large as the family's largest, for the layout
    bool align(const GameView& v, float width); // to the boxes of the family; false: this game has more than they hold
    static std::vector<SDL_FRect> beside(const Group& g);
    std::vector<SDL_FRect> solid(bool left) const; // where the box of a thumb's part has something, on the display
    Want want_;
    Color base_{0, 0, 0};
    std::shared_ptr<Flat> pixels_;
    Texture picture_;
    bool surface(SDL_Renderer* r, GameView& v, int part, float k, int w, int h, std::vector<uint8_t>& out, Color& mean);
    bool load(SDL_Renderer* r, GameView& v);
    bool arrange(SDL_Renderer* r, GameView& v, const Want& w, SDL_FRect& rest, int less); // less: 1 to 3, how much the buttons give way
    void place(Group& g, float x, float y);
    bool arrange_between(SDL_Renderer* r, GameView& v, const Want& w, SDL_FRect& rest);
    bool arrange_size(SDL_Renderer* r, GameView& v, const Want& w, SDL_FRect& rest);
    bool arrange_hinge(SDL_Renderer* r, GameView& v, const Want& w);
    bool arrange_open(SDL_Renderer* r, GameView& v, const Want& want); // the same for `open`
    bool hinge_ = false;                 // it was that one: everything has its place already
    void touchable(const GameView& v, const std::vector<Group*>& groups); // fills hits and sizes
    static std::vector<uint8_t> pull(SDL_Renderer* r, GameView& v, const Atom& a, int w, int h); // its pixels
    float line_[3] = {0, 0, 0};          // the colour of fLine
    static gw::RectF moved(const Atom& a, const gw::RectF& part); // where this part of the atom ends up, in view units
    void logos(const std::vector<SDL_FRect>& holes);
    bool has_logo_ = false, lost_name_ = false;
    bool strict_ = false;
    bool tight_ = false;                 // it found no place: only what is really drawn counts then
    float least_ = .4f;                  // how small the name may get
    const GameView* loaded_ = nullptr;
    int loaded_view_ = -1;
    std::vector<SDL_FRect> plates_, fields_; // of the second surface
    SDL_FRect lines_{};                  // what fBand draws across
    SDL_FRect sign_{};                   // the menu button as drawn
    bool flip_ = false;                  // only the second one is used
    uint32_t second_ = 0;                 // how the second surface is shaped
};

} // namespace ui
