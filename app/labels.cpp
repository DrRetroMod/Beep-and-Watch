// Judge has its button labels in Japanese. Its picture gets English ones when it is read, in the same places: the file stays as it is.
#include "game.h"
#include "gfx.h"
#include "../third_party/stb_truetype.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace ui {
namespace {
// Where the print is, as fractions of the picture of the unit; how far away the metal without any is; and the height of the new letters
struct Print { const char* words; float x0, y0, x1, y1, clean, letters; };
constexpr Print kJudge[] = {
    {"HIT", .1082f, .5583f, .1500f, .5777f, .0475f, .0130f},   // tataku
    {"HIT", .8534f, .5583f, .8951f, .5777f, -.0475f, .0130f},
    {"DODGE", .1081f, .7425f, .1521f, .7618f, .0480f, .0130f}, // nigeru
    {"DODGE", .8529f, .7425f, .8969f, .7618f, -.0480f, .0130f},
    {"1 PLAYER", .4956f, .9162f, .5402f, .9358f, .0530f, .0125f}, // for one
    {"2 PLAYERS", .6017f, .9162f, .6468f, .9358f, .0560f, .0125f},
};

struct Word { int w = 0, h = 0; std::vector<uint8_t> px; };

// In the app's own letters, wider and with more space between them, as those on the device.
Word word(const std::string& t, float cap) {
    Word r;
    stbtt_fontinfo f;
    if (!stbtt_InitFont(&f, font_data(Weight::SemiBold), 0)) return r;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetCodepointBox(&f, 'H', &x0, &y0, &x1, &y1);
    if (y1 <= 0) return r;
    const float sy = cap / float(y1), sx = sy * 1.15f, more = cap * .13f;
    float w = 0;
    for (const char c : t) { int a = 0, l = 0; stbtt_GetCodepointHMetrics(&f, c, &a, &l); w += float(a) * sx + more; }
    r.w = int(std::ceil(w)) + 2;
    r.h = int(std::ceil(cap)) + 4;
    r.px.assign(size_t(r.w) * size_t(r.h), 0);
    float x = 1;
    for (const char c : t) {
        int a = 0, l = 0, gw_ = 0, gh = 0, ox = 0, oy = 0;
        stbtt_GetCodepointHMetrics(&f, c, &a, &l);
        const float part = x - std::floor(x);
        if (unsigned char* g = stbtt_GetCodepointBitmapSubpixel(&f, sx, sy, part, 0, c, &gw_, &gh, &ox, &oy)) {
            for (int v = 0; v < gh; v++) for (int u = 0; u < gw_; u++) {
                const int X = int(x) + ox + u, Y = r.h - 2 + oy + v;
                if (X >= 0 && Y >= 0 && X < r.w && Y < r.h) { auto& p = r.px[size_t(Y) * size_t(r.w) + size_t(X)]; p = std::max(p, g[size_t(v) * size_t(gw_) + size_t(u)]); }
            }
            stbtt_FreeBitmap(g, nullptr);
        }
        x += float(a) * sx + more;
    }
    r.w -= int(more); // none after the last one
    return r;
}
} // namespace

const char* players_label(const gw::GameInfo& g, gw::Action a) { return !has_own_labels(g) ? nullptr : a == gw::Action::GameA ? "1 player" : a == gw::Action::GameB ? "2 players" : nullptr; }
bool has_own_labels(const gw::GameInfo& g) { return std::strncmp(g.id, "gnw_judge", 9) == 0; }

void translate_labels(const gw::GameInfo& g, const std::string& name, gw::Image& img) {
    if (!has_own_labels(g)) return;
    const float W = float(img.full_w), H = float(img.full_h), ox = float(img.x), oy = float(img.y); // it holds only the part that is not transparent
    if (name.find("Animation") != std::string::npos) { // a held button, with some of the metal and the print around it: there the unit below is seen
        for (auto& p : kJudge) {
            const float half = std::max((p.x1 - p.x0) / 2, float(word(p.words, p.letters * H).w) / W / 2) + .004f, mid = (p.x0 + p.x1) / 2;
            for (int y = std::max(0, int((p.y0 - .004f) * H - oy)); y < std::min(img.h, int((p.y1 + .004f) * H - oy)); y++) for (int x = std::max(0, int((mid - half) * W - ox)); x < std::min(img.w, int((mid + half) * W - ox)); x++)
                img.rgba[(size_t(y) * size_t(img.w) + size_t(x)) * 4 + 3] = 0;
        }
        return;
    }
    if (name.find("Unit") == std::string::npos || img.w < 200 || img.h < 100) return;
    const auto at = [&](int x, int y) { return &img.rgba[(size_t(y) * size_t(img.w) + size_t(x)) * 4]; };
    const auto light = [&](int x, int y) { const uint8_t* p = at(x, y); return (p[0] * 3 + p[1] * 6 + p[2]) / 10; };
    struct Box { int x0, y0, x1, y1, off; uint8_t ink[3]; };
    std::vector<Box> all;
    for (auto& p : kJudge) { // is it that picture, with print there and clean metal beside it?
        const float mx = .0022f, my = .0030f;
        Box b{int((p.x0 - mx) * W - ox), int((p.y0 - my) * H - oy), int(std::ceil((p.x1 + mx) * W - ox)), int(std::ceil((p.y1 + my) * H - oy)), int(std::lround(p.clean * W)), {}};
        if (b.x0 + b.off < 0 || b.x0 < 0 || b.y0 < 0 || b.x1 + b.off > img.w || b.x1 > img.w || b.y1 > img.h) return;
        int dark = 0, there = 0, least = 255;
        for (int y = b.y0; y < b.y1; y++) for (int x = b.x0; x < b.x1; x++) {
            if (at(x, y)[3] < 250 || at(x + b.off, y)[3] < 250) return;
            const int l = light(x, y);
            dark += l < 95;
            there += light(x + b.off, y) < 95;
            if (l < least) { least = l; std::copy_n(at(x, y), 3, b.ink); }
        }
        const int n = (b.x1 - b.x0) * (b.y1 - b.y0);
        if (dark < n / 50 || there > n / 200) return;
        all.push_back(b);
    }
    for (size_t i = 0; i < all.size(); i++) {
        const auto& b = all[i];
        const auto& p = kJudge[i];
        const float soft = std::max(1.f, .0012f * W);
        std::vector<uint8_t> from(size_t(b.x1 - b.x0) * size_t(b.y1 - b.y0) * 4);
        for (int y = b.y0; y < b.y1; y++) std::memcpy(&from[size_t(y - b.y0) * size_t(b.x1 - b.x0) * 4], at(b.x0 + b.off, y), size_t(b.x1 - b.x0) * 4);
        // The metal is a little lighter or darker there: by the edges, which have no print
        float add[3] = {};
        int n = 0;
        for (int y = b.y0; y < b.y1; y++) for (int x : {b.x0, b.x1 - 1}) { n++; for (int c = 0; c < 3; c++) add[c] += float(at(x, y)[c]) - float(from[(size_t(y - b.y0) * size_t(b.x1 - b.x0) + size_t(x - b.x0)) * 4 + size_t(c)]); }
        for (int y = b.y0; y < b.y1; y++) for (int x = b.x0; x < b.x1; x++) {
            const float edge = float(std::min({x - b.x0, b.x1 - 1 - x, y - b.y0, b.y1 - 1 - y})) + .5f, t = std::min(1.f, edge / soft);
            for (int c = 0; c < 3; c++) {
                const float to = float(from[(size_t(y - b.y0) * size_t(b.x1 - b.x0) + size_t(x - b.x0)) * 4 + size_t(c)]) + add[c] / float(n);
                at(x, y)[c] = uint8_t(std::clamp(float(at(x, y)[c]) * (1 - t) + to * t, 0.f, 255.f));
            }
        }
        const auto w = word(p.words, p.letters * H);
        const int X = int(std::lround((p.x0 + p.x1) / 2 * W - ox - float(w.w) / 2)), Y = int(std::lround((p.y0 + p.y1) / 2 * H - oy - float(w.h) / 2));
        for (int y = 0; y < w.h; y++) for (int x = 0; x < w.w; x++) {
            if (X + x < 0 || Y + y < 0 || X + x >= img.w || Y + y >= img.h) continue;
            const float a = float(w.px[size_t(y) * size_t(w.px.size() / size_t(w.h)) + size_t(x)]) / 255.f;
            for (int c = 0; c < 3; c++) at(X + x, Y + y)[c] = uint8_t(float(at(X + x, Y + y)[c]) * (1 - a) + float(b.ink[c]) * a);
        }
    }
}
} // namespace ui
