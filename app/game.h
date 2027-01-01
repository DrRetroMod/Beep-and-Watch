// A loaded game: machine, LCD panels, artwork and how to draw them.
#pragma once
#include <atomic>
#include "../import/artwork.h"
#include "../import/lcd.h"
#include "../import/romset.h"
#include "gfx.h"
#include <map>
#include <set>

namespace ui {

// Everything slow, produced on the worker thread.
struct GameData {
    const gw::GameInfo* info = nullptr;
    std::unique_ptr<gw::Machine> machine, twin, trial; // trial: another one, see try_press(); twin: the same without anything played, for the Runner
    std::vector<std::unique_ptr<gw::LcdPanel>> panels;
    std::vector<gw::View> views;
    int view = 0;
    bool own_labels = false; // Judge: Japanese, as on the unit
    std::map<std::string, gw::Image> images; // for the chosen view
    std::string error, warning, rom_note; // rom_note: the game works, but a ROM is not the usual one
    bool rom_older = false;              // but an earlier version of it
};

// `view` < 0 picks the default. `quality` is the longest image side worth keeping. still: nothing will be pressed, so without those pictures.
std::unique_ptr<GameData> load_game(const gw::GameInfo& g, const std::string& rom_zip, const std::string& art_zip, const std::string& view_name, int quality, bool screen_only = false, bool still = false, bool own_labels = false);
std::unique_ptr<GameData> load_rom(const gw::GameInfo& g, const std::string& rom_zip, const std::atomic<bool>* stop = nullptr); // without pictures
void load_views(GameData& d, const std::string& art_zip); // the views in the artwork and the plain LCD, no images
int pick_view(const std::vector<gw::View>& views, const std::string& name, bool screen_only); // the one with this name, or the usual one
// Views and images only, for a game that is already loaded.
void load_art(GameData& d, const std::string& art_zip, const std::string& view_name, int quality, bool screen_only = false, bool still = false);
// Shows the LCD and its printed background, without the device around it.
// What the user can choose between besides the device and its screen: other colours, a close-up. The packs have many more
// views, which differ only in shadows or not at all.
struct Version { int view; std::string name; };
std::string version_name(const std::string& view);
std::vector<Version> versions_of(const GameData& d, bool screen, const std::string& art_zip, std::string* report = nullptr); // compares the pictures: slow
bool is_screen_view(const gw::View& v);
// The view of the whole unit with the same print as this view of the LCD alone, in the version of the unit chosen earlier where both go together.
std::string unit_view_for(const std::vector<gw::View>& views, const std::string& screen, const std::string& chosen);
// Labels in another language than English on the unit's own picture: they are shown in English, or as they are
bool has_own_labels(const gw::GameInfo& g);
const char* players_label(const gw::GameInfo& g, gw::Action a); // what is printed below Game A and Game B on such a unit, in English; null: nothing
void translate_labels(const gw::GameInfo& g, const std::string& name, gw::Image& img);
void load_view_images(GameData& d, const std::string& art_zip, int quality, const std::atomic<bool>* stop = nullptr); // stop: asked between the pictures

struct HitArea { SDL_FRect box; int input; bool printed = false, light = false, line = false, round = false; SDL_FRect shade{}; }; // printed: the pack has no picture of it pressed, so `shade` gets darker or lighter


class GameView {
public:
    explicit GameView(std::unique_ptr<GameData> d) : data(std::move(d)) {}
    std::unique_ptr<GameData> data;

    void upload(SDL_Renderer* r);     // after images change
    // The slow part of opening a game, away from the display: work() does all of upload(), measure() and make_edge() on the pictures
    // in memory, without any renderer, and read() works like that from then on. handed() is the same view with the results, whose
    // upload_some() only copies them to the display's renderer, a few at a time. True: all are there.
    void work();
    std::unique_ptr<GameView> handed();
    bool upload_some(SDL_Renderer* r, uint64_t ns);
    // Brings the LCD textures and the buttons up to date. Returns whether anything changed.
    bool update(const gw::Snapshot& now, float ghost);
    bool update(float ghost) { return update(gw::Snapshot(*data->machine), ghost); }
    // Draws the current view, or just `region` of it (in view units), fitted into `area`.
    // `buttons`: remember where the on-unit buttons are, for input_at().
    void draw(SDL_Renderer* r, SDL_FRect area, const gw::RectF* region = nullptr, bool buttons = true);
    // A soft edge around the unit in this colour (alpha 0: none). make_edge() after upload().
    void make_edge(SDL_Renderer* r);
    Color edge{0, 0, 0, 0};
    const gw::RectF& bounds() const { return data->views[data->view].bounds; }
    gw::RectF body() const { return body_.w > 0 ? body_ : bounds(); } // without the empty edge and the shadow around the unit, after work(): of units with one screen
    gw::RectF lcd_bounds(int screen) const; // -1: all of them
    // The visible opening of an LCD, without the frame around it, measured from the pictures. After upload().
    struct Opening { gw::RectF box; float radius = 0; std::vector<float> sides; float mid_x = 0, mid_y = 0, wide = 0, high = 0; int found = 0; }; // in view units; radius of its corners; from top to bottom, how far the frame reaches in on both sides
    void measure(SDL_Renderer* r);
    void openings_from(SDL_Renderer* r, const GameView& lcds); // for a view of the whole unit: the same parts of its LCDs as another view shows
    void middle(SDL_Renderer* r, int screen); // mid_x, mid_y: and size of the frame around it, by its outside; without one, of the opening. found: 1 sideways, 2 up and down
    const Opening& opening(int screen) const { return openings_[size_t(screen)]; }
    const std::vector<Opening>& openings() const { return openings_; }
    void openings(const std::vector<Opening>& o) { openings_ = o; }
    // Draws one LCD with its printed background and nothing around it. `box` is exactly what it fills; `around` is the colour beside it.
    // Fills `box`, which has the shape of `region`, with exactly that part.
    void draw_part(SDL_Renderer* r, SDL_FRect box, const gw::RectF& region, bool buttons);
    void draw_lcd(Gfx& g, int screen, SDL_FRect box, Color around);
    void follow(const GameView& v) { from_ = &v; } // shows the LCDs and pressed buttons of this one: the same game, other pictures
    int input_at(float x, float y) const; // index into info->inputs, or -1
    static int pick(const std::vector<HitArea>& hits, const gw::GameInfo& info, float x, float y); // the same among these
    const std::vector<HitArea>& hits() const { return hits_; }
    std::vector<HitArea> places() const; // the buttons of the unit in view units
    const gw::RectF* unit_box() const; // the picture that the tables of areas are about, or null
    float detail(const gw::RectF& where) const; // pixels the artwork has there per view unit
    std::vector<uint8_t> read(SDL_Renderer* r, const gw::RectF& region, int w, int h); // that part as pixels (RGBA), with nothing pressed
    void draw_pressed(Gfx& g, SDL_FRect box, const gw::RectF& cut); // only what is held, over a picture of this part
    bool holds(int input) const { const auto& i = data->info->inputs[input]; return from_->shown_.held[i.port] & i.mask; }
    void pretend(const gw::Snapshot& s) { shown_ = s; } // for tests
    bool has_button_art() const; // does this view have on-unit buttons to press?

private:
    struct Tex { Texture t; int fw, fh, x, y, w, h; };
    std::map<std::string, Tex> tex_;
    std::vector<Texture> screens_;
    std::vector<HitArea> hits_;
    std::vector<Opening> openings_;
    bool blank_ = false;          // measure(): LCDs as plain light areas
    bool still_ = false, only_ = false; // draw(): nothing pressed; nothing but what is pressed
    bool exact_ = false;          // draw(): `area` has the shape of the region, fill just that
    gw::Snapshot shown_;
    const GameView* from_ = this;
    void trim_pressed(SDL_Renderer* r);   // upload(): leaves only the button in the pictures of the held buttons
    void make_shades(SDL_Renderer* r);    // the same for buttons without such pictures
    std::map<int, Texture> shades_;       // by input: the shape of what gets darker or lighter
    using Images = std::map<std::string, gw::Image>;
    std::shared_ptr<Images> kept_;        // after work(): the pictures, for both views
    size_t copied_ = 0;                   // upload_some(): how many of them
    std::vector<uint8_t> compose(const gw::RectF& region, int w, int h, bool fill, bool see_through) const; // draw() without a renderer; fill: like draw_part()
    std::map<int, Flat> shade_px_;
    Halo::Shape halo_px_;
    const gw::LayoutItem* forced_ = nullptr; // draw(): just this button is held
    std::set<std::string> alike_;           // those that show no difference to the unit
    Halo halo_;
    gw::RectF body_{};
    void find_body();
};

} // namespace ui
