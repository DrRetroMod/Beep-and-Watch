// The small symbols of the menus. Each is a few strokes on a grid of 24 by 24, turned into a picture once per size.
#include "gfx.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace ui {
namespace {

// L x y x y: line    C x y r: circle    D x y r: disc    A x y r from to: arc, in degrees, clockwise from the right
// B x y w h r: box with round corners    F: the same, filled    P n x y ...: filled polygon    H x y r: right half of a disc
// M x y r x y r: a disc without the second one
const char* strokes(Icon i) {
    switch (i) {
    case Icon::None: return "";
    case Icon::Resume: return "P 3 8 5 19 12 8 19";
    case Icon::Layout: return "B 3 3 18 9 2 B 6 15 12 6 2";
    case Icon::Controls: return "B 2 6.5 20 11 5.5 L 7.5 9.8 7.5 14.2 L 5.3 12 9.7 12 D 15 13.6 1.4 D 18 10.4 1.4";
    case Icon::Settings: return "M 12 12 7 12 12 3 P 4 18.2 10 21.8 10.7 21.8 13.3 18.2 14 P 4 17.8 15 19.8 18 18 19.8 15 17.8 P 4 14 18.2 13.3 21.8 10.7 21.8 10 18.2 P 4 9 17.8 6 19.8 4.2 18 6.2 15 P 4 5.8 14 2.2 13.3 2.2 10.7 5.8 10 P 4 6.2 9 4.2 6 6 4.2 9 6.2 P 4 10 5.8 10.7 2.2 13.3 2.2 14 5.8 P 4 15 6.2 18 4.2 19.8 6 17.8 9"; // a gear
    case Icon::Swap: return "L 8 4.5 8 19 L 4.5 8 8 4.5 L 8 4.5 11.5 8 L 16 5 16 19.5 L 12.5 16 16 19.5 L 16 19.5 19.5 16";
    case Icon::Restart: return "A 12 12.5 7.5 -50 240 P 3 12.6 6.9 18.6 1.4 19.8 9";
    case Icon::Reset: return "C 12 12 8.4 D 12 12 2.2"; // the hole for a pin
    case Icon::Games: return "B 4 4 6.5 6.5 1.5 B 13.5 4 6.5 6.5 1.5 B 4 13.5 6.5 6.5 1.5 B 13.5 13.5 6.5 6.5 1.5";
    case Icon::Close: return "L 6 6 18 18 L 18 6 6 18";
    case Icon::Theme: return "C 12 12 8 H 12 12 8";
    case Icon::Sun: return "D 12 12 4.2 L 12 2.6 12 4.8 L 12 19.2 12 21.4 L 2.6 12 4.8 12 L 19.2 12 21.4 12 L 5.4 5.4 6.9 6.9 L 17.1 17.1 18.6 18.6 L 5.4 18.6 6.9 17.1 L 17.1 6.9 18.6 5.4";
    case Icon::Moon: return "M 11 13 8.6 15.6 8.8 7.6";
    case Icon::Around: return "B 2.5 4 19 16 2.5 F 7 8 10 8 1.5";
    case Icon::Lcd: return "L 8.5 4 15.5 4 L 16.8 5.6 16.8 10.4 L 16.8 13.6 16.8 18.4 L 8.5 20 9.5 20 L 14.5 20 15.5 20 L 7.2 5.6 7.2 6.2 L 7.2 9.8 7.2 10.4 L 7.2 13.6 7.2 14.2 L 7.2 17.8 7.2 18.4 L 8.5 12 9.5 12 L 14.5 12 15.5 12";
    case Icon::Volume: return "P 6 3 9 7 9 12 4.5 12 19.5 7 15 3 15 A 12 12 4.6 -45 45 A 12 12 8.6 -45 45";
    case Icon::OneScreen: return "B 2.5 5 19 14 3 F 8 9 8 6 1";
    case Icon::TwoScreens: return "B 4 2.5 16 8.5 2 B 4 13 16 8.5 2 L 6.5 11 6.5 13 L 17.5 11 17.5 13";
    case Icon::Displays: return "B 2.5 4 19 9 2 F 5.5 7 13 3 .6 B 5.5 16 13 5 1.5 F 8.3 17.8 7.4 1.4 .4";
    case Icon::Upper: return "F 2.5 4 19 9 2 B 5.5 16 13 5 1.5"; // of two displays
    case Icon::Lower: return "B 2.5 4 19 9 2 F 5.5 16 13 5 1.5";
    case Icon::Touch: return "D 12 12 3.2 C 12 12 8.2";
    case Icon::Style: return "P 12 3 10 6.4 10 6.4 6.6 9.8 6.6 9.8 10 13.2 10 13.2 13.4 9.8 13.4 9.8 16.8 6.4 16.8 6.4 13.4 3 13.4 C 18.3 11.7 2.9";
    case Icon::Hints: return "B 3 4.5 18 13 3 L 7.5 9 16.5 9 L 7.5 13 13 13 P 3 7 17 12 17 7 21.5";
    case Icon::Folder: return "L 3.5 18.5 3.5 5.5 L 3.5 5.5 9.2 5.5 L 9.2 5.5 11.2 8 L 11.2 8 20.5 8 L 20.5 8 20.5 18.5 L 20.5 18.5 3.5 18.5";
    case Icon::Import: return "L 12 3.5 12 14 L 8 10.2 12 14.2 L 12 14.2 16 10.2 L 4 15 4 20 L 4 20 20 20 L 20 20 20 15";
    case Icon::Launch: return "L 11 5 5 5 L 5 5 5 19 L 5 19 19 19 L 19 19 19 13 L 11 13 20 4 L 14.5 4 20 4 L 20 4 20 9.5";
    case Icon::Bell: return "A 12 10 5.6 180 360 L 6.4 10 6.4 14.5 L 17.6 10 17.6 14.5 L 6.4 14.5 4.2 17.3 L 17.6 14.5 19.8 17.3 L 4.2 17.3 19.8 17.3 D 12 20.4 1.6 L 12 3 12 4";
    case Icon::Clock: return "C 12 12 8.4 L 12 7 12 12 L 12 12 15.4 14";
    case Icon::Search: return "C 10.5 10.5 6.3 L 15.2 15.2 20 20";
    case Icon::About: return "C 12 12 8.6 D 12 8 1.3 L 12 11.4 12 16.4";
    case Icon::Picture: return "B 3 4.5 18 15 2 D 8 9.3 1.6 P 3 5.5 17 10.8 11.4 14.2 17 P 3 12 17 15.7 12.6 19 17";
    case Icon::Match: return "L 4 4 20 4 L 4 20 20 20 L 12 7.4 12 16.6 L 9 10.2 12 7.2 L 12 7.2 15 10.2 L 9 13.8 12 16.8 L 12 16.8 15 13.8";
    case Icon::File: return "L 6 3.5 14 3.5 L 14 3.5 18.5 8 L 18.5 8 18.5 20.5 L 18.5 20.5 6 20.5 L 6 20.5 6 3.5 L 9.3 12 15.2 12 L 9.3 16 15.2 16";
    case Icon::Check: return "L 4.5 12.5 9.8 17.8 L 9.8 17.8 19.5 7";
    case Icon::Back: return "L 4.5 12 19.5 12 L 4.5 12 10.5 6 L 4.5 12 10.5 18";
    case Icon::Plus: return "L 5 12 19 12 L 12 5 12 19";
    case Icon::Minus: return "L 5 12 19 12";
    case Icon::Left: return "L 15 5.5 8.5 12 L 8.5 12 15 18.5";
    case Icon::Right: return "L 9 5.5 15.5 12 L 15.5 12 9 18.5";
    }
    return "";
}

// How far (x, y) is from the edge of the shapes; below 0 inside.
float distance(const char* text, float x, float y) {
    constexpr float half = .95f, turn = 3.14159265f / 180;
    std::istringstream in(text);
    float best = 99;
    const auto box = [&](float bx, float by, float w, float h, float r) {
        const float qx = std::abs(x - bx - w / 2) - w / 2 + r, qy = std::abs(y - by - h / 2) - h / 2 + r;
        return std::hypot(std::max(qx, 0.f), std::max(qy, 0.f)) + std::min(std::max(qx, qy), 0.f) - r;
    };
    const auto line = [&](float x0, float y0, float x1, float y1) {
        const float dx = x1 - x0, dy = y1 - y0, k = std::clamp(((x - x0) * dx + (y - y0) * dy) / std::max(1e-6f, dx * dx + dy * dy), 0.f, 1.f);
        return std::hypot(x - x0 - dx * k, y - y0 - dy * k);
    };
    for (char c; in >> c;) {
        float v[6] = {};
        const auto read = [&](int n) { for (int i = 0; i < n; i++) in >> v[i]; };
        float d = 99;
        switch (c) {
        case 'L': read(4); d = line(v[0], v[1], v[2], v[3]) - half; break;
        case 'C': read(3); d = std::abs(std::hypot(x - v[0], y - v[1]) - v[2]) - half; break;
        case 'D': read(3); d = std::hypot(x - v[0], y - v[1]) - v[2]; break;
        case 'H': read(3); d = std::max(std::hypot(x - v[0], y - v[1]) - v[2], v[0] - x); break;
        case 'M': read(6); d = std::max(std::hypot(x - v[0], y - v[1]) - v[2], v[5] - std::hypot(x - v[3], y - v[4])); break;
        case 'B': read(5); d = std::abs(box(v[0], v[1], v[2], v[3], v[4])) - half; break;
        case 'F': read(5); d = box(v[0], v[1], v[2], v[3], v[4]); break;
        case 'A': {
            read(5);
            float a = std::atan2(y - v[1], x - v[0]) / turn;
            while (a < v[3]) a += 360;
            if (a <= v[4]) d = std::abs(std::hypot(x - v[0], y - v[1]) - v[2]) - half;
            else for (int i : {3, 4}) d = std::min(d, std::hypot(x - v[0] - v[2] * std::cos(v[i] * turn), y - v[1] - v[2] * std::sin(v[i] * turn)) - half);
            break;
        }
        case 'P': {
            int n = 0;
            in >> n;
            std::vector<float> p(size_t(std::max(0, n)) * 2);
            for (auto& q : p) in >> q;
            bool inside = false;
            for (int i = 0, j = n - 1; i < n; j = i++) {
                const float ax = p[size_t(i) * 2], ay = p[size_t(i) * 2 + 1], bx = p[size_t(j) * 2], by = p[size_t(j) * 2 + 1];
                d = std::min(d, line(ax, ay, bx, by));
                if ((ay > y) != (by > y) && x < (bx - ax) * (y - ay) / (by - ay) + ax) inside = !inside;
            }
            d = (inside ? -d : d) - .5f; // slightly rounded
            break;
        }
        default: return best;
        }
        best = std::min(best, d);
    }
    return best;
}

} // namespace

void Gfx::icon(Icon i, float x, float y, float size, Color c) {
    const int px = std::max(8, int(size + .5f));
    auto& t = icons_[{int(i), px}];
    if (!t) {
        std::vector<uint8_t> rgba(size_t(px) * px * 4, 255);
        const float k = 24.f / px;
        for (int v = 0; v < px; v++) for (int u = 0; u < px; u++)
            rgba[(size_t(v) * px + u) * 4 + 3] = uint8_t(255 * std::clamp(.5f - distance(strokes(i), (u + .5f) * k, (v + .5f) * k) / k, 0.f, 1.f));
        t.reset(SDL_CreateTexture(r_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, px, px));
        if (!t) return;
        SDL_UpdateTexture(t.get(), nullptr, rgba.data(), px * 4);
        SDL_SetTextureBlendMode(t.get(), SDL_BLENDMODE_BLEND);
    }
    SDL_SetTextureColorMod(t.get(), c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t.get(), c.a);
    const SDL_FRect to{std::round(x), std::round(y), float(px), float(px)};
    SDL_RenderTexture(r_, t.get(), nullptr, &to);
}

} // namespace ui
