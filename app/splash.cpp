#include "splash.h"
#include "../third_party/stb_image.h"
#include "pictures.inc"

namespace ui {

static SDL_Surface* decode(const unsigned char* png, size_t size) {
    int w = 0, h = 0, n = 0;
    unsigned char* px = stbi_load_from_memory(png, int(size), &w, &h, &n, 4);
    if (!px) return nullptr;
    SDL_Surface* view = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, px, w * 4);
    SDL_Surface* s = view ? SDL_DuplicateSurface(view) : nullptr;
    SDL_DestroySurface(view);
    stbi_image_free(px);
    return s;
}

void set_window_icon([[maybe_unused]] SDL_Window* w) {
#if !defined(__APPLE__) && !defined(__ANDROID__)
    const bool dark = SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK; // the taskbar's colours, whatever was chosen for the app
    if (SDL_Surface* s = dark ? decode(kIconDark, sizeof kIconDark) : decode(kIcon, sizeof kIcon)) { SDL_SetWindowIcon(w, s); SDL_DestroySurface(s); }
#endif
}

Logo::Logo(SDL_Renderer* r) {
    const auto load = [&](const unsigned char* png, size_t size) {
        SDL_Surface* s = decode(png, size);
        Texture t(s ? SDL_CreateTextureFromSurface(r, s) : nullptr);
        SDL_DestroySurface(s);
        return t;
    };
    arcs_[0] = load(kArc1, sizeof kArc1);
    arcs_[1] = load(kArc2, sizeof kArc2);
    arcs_[2] = load(kArc3, sizeof kArc3);
    small_ = load(kArcsSmall, sizeof kArcsSmall);
}

void Logo::draw(Gfx& g, SDL_FRect box, Color ink, Color ghost, const bool* lit) {
    if (!ok()) return;
    const auto arcs = [&](const Texture& t, Color c) {
        SDL_SetTextureColorMod(t.get(), c.r, c.g, c.b);
        SDL_SetTextureAlphaMod(t.get(), c.a);
        SDL_RenderTexture(g.sdl(), t.get(), nullptr, &box);
    };
    const bool small = box.w <= 100 && !lit; // there the faint arc would only blur
    const float k = small ? box.w / 661 : box.w / 1024, x = box.x + (small ? (300 - 462 + 330.5f) * k : 300 * k), y = box.y + (small ? (724 - 562 + 330.5f) * k : 724 * k);
    if (small) arcs(small_, ink);
    else for (int i = 0; i < 3; i++) arcs(arcs_[i], (lit ? lit[i] : i < 2) ? ink : ghost);
    const auto disc = [&](float dx, float dy, float r, Color c) { c.a = ink.a; g.round({x + (dx - r) * k, y + (dy - r) * k, 2 * r * k, 2 * r * k}, r * k, c); };
    disc(0, 0, 168, ink);
    disc(0, 0, 128, {190, 36, 48});
    disc(-34, -38, 38, {222, 92, 98});
}

bool Splash::tick(App& a, float dt) {
    t_ += std::min(dt, .05f); // a slow first frame does not eat it up
    if (!a.logo || !a.logo->ok()) t_ = 99;
    const float was = a.page_in;
    a.page_in = std::min(t_ - (kEnd - kFade), App::kPageIn);
    if (a.page_in > 0 && was != a.page_in) a.second_dirty = true;
    return a.page_in < App::kPageIn;
}

void Splash::draw(App& a) {
    if (gone()) return;
    const float show = std::min(1.f, (kEnd - t_) / kFade), s = a.s;
    const auto fade = [&](Color c) { c.a = uint8_t(c.a * show); return c; };
    auto& g = *a.g;
    g.fill({0, 0, a.w, a.h}, fade(theme.back));
    const float size = std::min({280 * s, a.w * .7f, a.h * .5f}), ts = 44 * s;
    const bool lit[] = {t_ > .25f, t_ > .45f, t_ > .65f && t_ < 1.1f};
    const auto mix = [](uint8_t a, uint8_t b) { return uint8_t(a + (b - a) * .12f); };
    a.logo->draw(g, {a.w / 2 - size * 500 / 1024, a.h / 2 - 34 * s - size * 530 / 1024, size, size}, fade(theme.ink), fade({mix(theme.back.r, theme.ink.r), mix(theme.back.g, theme.ink.g), mix(theme.back.b, theme.ink.b)}), lit);
    g.text("Beep & Watch", (a.w - g.text_width("Beep & Watch", ts, Weight::SemiBold)) / 2, a.h / 2 - 34 * s + size * .5f + 18 * s, ts, fade(theme.ink), Weight::SemiBold);
}

} // namespace ui
