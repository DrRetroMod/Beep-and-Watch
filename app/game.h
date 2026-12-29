// A loaded game: machine, LCD panels, artwork and how to draw them.
#pragma once
#include "../import/artwork.h"
#include "../import/lcd.h"
#include "../import/romset.h"
#include "gfx.h"

namespace ui {

// Everything slow, produced on the worker thread.
struct GameData {
    const gw::GameInfo* info = nullptr;
    std::unique_ptr<gw::Machine> machine;
    std::vector<std::unique_ptr<gw::LcdPanel>> panels;
    std::vector<gw::View> views;
    int view = 0;
    std::map<std::string, gw::Image> images; // for the chosen view
    std::string error, warning;
};

// `view` < 0 picks the default. `quality` is the longest image side worth keeping.
std::unique_ptr<GameData> load_game(const gw::GameInfo& g, const std::string& rom_zip, const std::string& art_zip, const std::string& view_name, int quality, bool screen_only = false);
// Views and images only, for a game that is already loaded.
void load_art(GameData& d, const std::string& art_zip, const std::string& view_name, int quality, bool screen_only = false);
// Shows the LCD and its printed background, without the device around it.
bool is_screen_view(const gw::View& v);
void load_view_images(GameData& d, const std::string& art_zip, int quality);

struct HitArea { SDL_FRect box; int input; };

class GameView {
public:
    explicit GameView(std::unique_ptr<GameData> d) : data(std::move(d)) {}
    std::unique_ptr<GameData> data;

    void upload(SDL_Renderer* r);     // after images change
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
    gw::RectF lcd_bounds(int screen) const; // -1: all of them
    int input_at(float x, float y) const; // index into info->inputs, or -1
    const std::vector<HitArea>& hits() const { return hits_; }
    bool has_button_art() const; // does this view have on-unit buttons to press?

private:
    struct Tex { Texture t; int fw, fh, x, y, w, h; };
    std::map<std::string, Tex> tex_;
    std::vector<Texture> screens_;
    std::vector<HitArea> hits_;
    gw::Snapshot shown_;
    Halo halo_;
};

} // namespace ui
