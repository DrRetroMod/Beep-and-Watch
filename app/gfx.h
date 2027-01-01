// Small drawing helpers on top of SDL_Renderer.
#pragma once
#include <SDL3/SDL.h>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ui {

struct Color { uint8_t r, g, b, a = 255; };
struct TextureDeleter { void operator()(SDL_Texture* t) const { SDL_DestroyTexture(t); } };
using Texture = std::unique_ptr<SDL_Texture, TextureDeleter>;

// A picture in memory, RGBA.
struct Flat { int w = 0, h = 0; std::vector<uint8_t> px; };
Texture texture_of(SDL_Renderer* r, const Flat& f, SDL_BlendMode mode);

// A soft glow or shadow in the shape of a picture, to lift it off a background of the same colour.
struct Halo {
    Texture t;
    float mx = 0, my = 0; // how far it reaches past the picture, as a fraction of the picture's size
    static Halo make(SDL_Renderer* r, const uint8_t* rgba, int w, int h, int pitch) { return from(r, shape(rgba, w, h, pitch)); }
    struct Shape { Flat f; float mx = 0, my = 0; };
    static Shape shape(const uint8_t* rgba, int w, int h, int pitch); // needs no renderer
    static Halo from(SDL_Renderer* r, const Shape& s);
    void draw(SDL_Renderer* r, const SDL_FRect& picture, Color c) const;
};

enum class Weight { Medium, SemiBold };
const unsigned char* font_data(Weight w); // the font file itself
enum class Icon { None, Resume, Layout, Controls, Settings, Swap, Restart, Reset, Exit, Theme, Sun, Moon, Around, Lcd, Volume, OneScreen, TwoScreens, Displays, Upper, Lower, Touch, Style, Hints,
    Folder, Import, Launch, Clock, Bell, Search, About, Picture, Match, File, Check, Back, Plus, Minus, Left, Right };

class Gfx {
public:
    explicit Gfx(SDL_Renderer* r) : r_(r) {}
    SDL_Renderer* sdl() const { return r_; }

    void fill(SDL_FRect b, Color c);
    void round(SDL_FRect b, float radius, Color c);
    void corners(SDL_FRect b, float radius, Color c); // covers what lies outside round corners of b
    void outline(SDL_FRect b, float radius, float width, Color line, Color inside);
    void line(float x0, float y0, float x1, float y1, float width, Color c);

    // `size` is the pixel height. Text is UTF-8; characters outside Latin-1 show as '?'.
    float text(const std::string& s, float x, float y, float size, Color c, Weight w = Weight::Medium);
    float text_width(const std::string& s, float size, Weight w = Weight::Medium);
    std::string fit(const std::string& s, float size, float max_width, Weight w = Weight::Medium);
    void icon(Icon i, float x, float y, float size, Color c); // icons.cpp
    float ascent(float size, Weight w = Weight::Medium);

private:
    struct Font;
    Font& font(int px, Weight w);
    SDL_Renderer* r_;
    std::map<std::pair<int, int>, std::shared_ptr<Font>> fonts_;
    std::map<std::pair<int, int>, Texture> icons_;
};

// Words on as many lines as they need
std::vector<std::string> wrapped(Gfx& g, const std::string& t, float size, float width, Weight w = Weight::Medium);
} // namespace ui
