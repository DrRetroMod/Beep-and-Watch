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
    if (SDL_Surface* s = decode(kIcon, sizeof kIcon)) { SDL_SetWindowIcon(w, s); SDL_DestroySurface(s); }
#endif
}

Splash::Splash(SDL_Renderer* r) {
    const auto load = [&](const unsigned char* png, size_t size) {
        SDL_Surface* s = decode(png, size);
        Texture t(s ? SDL_CreateTextureFromSurface(r, s) : nullptr);
        SDL_DestroySurface(s);
        return t;
    };
    on_ = load(kSplashOn, sizeof kSplashOn);
    off_ = load(kSplashOff, sizeof kSplashOff);
}

bool Splash::frame(App& a, float dt) {
    t_ += std::min(dt, .05f); // a slow first frame does not eat it up
    if (t_ >= kEnd || !on_ || !off_) return false;
    const float show = std::min(1.f, (kEnd - t_) / kFade);
    const auto fade = [&](Color c) { c.a = uint8_t(c.a * show); return c; };
    auto& g = *a.g;
    g.fill({0, 0, a.w, a.h}, fade(theme.back));
    // The mark of tools/make_logo.py, on its field of 108 x 108
    const float s = a.s, size = std::min({260 * s, a.w * .7f, a.h * .5f}), k = size / 96;
    const float ox = a.w / 2 - 54 * k, oy = a.h / 2 - 54 * k - 34 * s - 4 * k;
    const Color red{168, 35, 43}, ink{32, 35, 28}, glass{201, 206, 192}, ghost{185, 191, 173};
    const auto round = [&](float x0, float y0, float x1, float y1, float r, Color c) { g.round({ox + x0 * k, oy + y0 * k, (x1 - x0) * k, (y1 - y0) * k}, r * k, fade(c)); };
    round(6, 10, 102, 106, 21, red);
    round(18, 25, 90, 73, 7, ink);
    round(22, 29, 86, 69, 3.5f, glass);
    for (float x : {29.f, 79.f}) { round(x - 6.2f, 78.8f, x + 6.2f, 91.2f, 6.2f, ink); round(x - 4.9f, 80.1f, x + 4.9f, 89.9f, 4.9f, glass); }
    const float h = 31, u = h / 300; // units per pixel of the pictures, which have an edge of 4 pixels
    float tw = 0, th = 0;
    SDL_GetTextureSize(on_.get(), &tw, &th);
    const SDL_FRect at{ox + (54 - tw * u / 2) * k, oy + (49 - h / 2 - 4 * u) * k, tw * u * k, th * u * k};
    const auto segments = [&](const Texture& t, Color c) {
        SDL_SetTextureColorMod(t.get(), c.r, c.g, c.b);
        SDL_SetTextureAlphaMod(t.get(), uint8_t(255 * show));
        SDL_RenderTexture(a.r, t.get(), nullptr, &at);
    };
    segments(on_, t_ < .3f ? ghost : ink);
    segments(off_, t_ < .3f || t_ > 1.f ? ghost : ink);
    const float ts = 44 * s;
    g.text("Crystal32", (a.w - g.text_width("Crystal32", ts, Weight::SemiBold)) / 2, oy + 106 * k + 22 * s, ts, fade(theme.ink), Weight::SemiBold);
    return true;
}

} // namespace ui
