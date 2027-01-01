#include "gfx.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "../third_party/stb_truetype.h"
#include "fonts.inc"
#include <algorithm>
#include <cmath>

namespace ui {

namespace {
SDL_FColor fc(Color c) { return {c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f}; }
std::vector<int> decode(const std::string& s) {
    std::vector<int> out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = s[i];
        const int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
        int cp = n == 1 ? c : c & (0xff >> (n + 1));
        for (int k = 1; k < n && i + k < s.size(); k++) cp = cp << 6 | (s[i + k] & 0x3f);
        i += n;
        out.push_back(cp >= 32 && cp < 256 ? cp : '?');
    }
    return out;
}
} // namespace

Texture texture_of(SDL_Renderer* r, const Flat& f, SDL_BlendMode mode) {
    if (f.w < 1 || f.h < 1 || f.px.size() < size_t(f.w) * f.h * 4) return {};
    Texture t(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, f.w, f.h));
    if (!t) return t;
    SDL_UpdateTexture(t.get(), nullptr, f.px.data(), f.w * 4);
    SDL_SetTextureBlendMode(t.get(), mode);
    return t;
}

Halo::Shape Halo::shape(const uint8_t* rgba, int w, int h, int pitch) {
    Shape out;
    const int step = std::max(1, std::max(w, h) / 300), margin = 10;
    const int iw = (w + step - 1) / step, ih = (h + step - 1) / step, ow = iw + 2 * margin, oh = ih + 2 * margin;
    if (iw < 1 || ih < 1) return out;
    std::vector<uint8_t> a(size_t(ow) * oh), b(a.size());
    for (int y = 0; y < ih; y++)
        for (int x = 0; x < iw; x++) a[size_t(y + margin) * ow + x + margin] = rgba[size_t(y * step) * pitch + size_t(x * step) * 4 + 3];
    const int n = 3; // three box blurs are close to a round one
    for (int pass = 0; pass < 3; pass++) {
        const auto blur = [&](const std::vector<uint8_t>& from, std::vector<uint8_t>& to, int count, int length, int along, int across) {
            for (int i = 0; i < count; i++) {
                const uint8_t* s = &from[size_t(i) * across];
                uint8_t* d = &to[size_t(i) * across];
                int sum = 0;
                for (int k = 0; k < n; k++) sum += s[k * along];
                for (int k = 0; k < length; k++) {
                    if (k + n < length) sum += s[(k + n) * along];
                    d[k * along] = uint8_t(sum / (2 * n + 1));
                    if (k - n >= 0) sum -= s[(k - n) * along];
                }
            }
        };
        blur(a, b, oh, ow, 1, ow);
        blur(b, a, ow, oh, ow, 1);
    }
    std::vector<uint8_t> px(a.size() * 4, 255);
    for (size_t i = 0; i < a.size(); i++) px[i * 4 + 3] = a[i];
    out.f = {ow, oh, std::move(px)};
    out.mx = float(margin) / iw; out.my = float(margin) / ih;
    return out;
}

Halo Halo::from(SDL_Renderer* r, const Shape& s) {
    Halo out;
    out.t = texture_of(r, s.f, SDL_BLENDMODE_BLEND);
    if (!out.t) return out;
    SDL_SetTextureScaleMode(out.t.get(), SDL_SCALEMODE_LINEAR);
    out.mx = s.mx; out.my = s.my;
    return out;
}

void Halo::draw(SDL_Renderer* r, const SDL_FRect& p, Color c) const {
    if (!t) return;
    SDL_SetTextureColorMod(t.get(), c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t.get(), c.a);
    const SDL_FRect d{p.x - p.w * mx, p.y - p.h * my, p.w * (1 + 2 * mx), p.h * (1 + 2 * my)};
    SDL_RenderTexture(r, t.get(), nullptr, &d);
}

const unsigned char* font_data(Weight w) { return w == Weight::Medium ? kFontMedium : kFontSemiBold; }

struct Gfx::Font {
    Texture tex;
    int size = 0;
    float ascent = 0;
    std::vector<stbtt_packedchar> chars;
};

Gfx::Font& Gfx::font(int px, Weight w) {
    auto& f = fonts_[{px, int(w)}];
    if (f) return *f;
    f = std::make_shared<Font>();
    const unsigned char* data = font_data(w);
    stbtt_fontinfo info;
    stbtt_InitFont(&info, data, 0);
    int asc = 0, desc = 0, gap = 0;
    stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
    f->ascent = asc * stbtt_ScaleForPixelHeight(&info, float(px));
    f->chars.resize(224);
    std::vector<unsigned char> bitmap;
    for (f->size = 256; f->size <= 4096; f->size *= 2) {
        bitmap.assign(size_t(f->size) * f->size, 0);
        stbtt_pack_context pc;
        stbtt_PackBegin(&pc, bitmap.data(), f->size, f->size, 0, 1, nullptr);
        stbtt_PackSetOversampling(&pc, 2, 1);
        const int ok = stbtt_PackFontRange(&pc, data, 0, float(px), 32, 224, f->chars.data());
        stbtt_PackEnd(&pc);
        if (ok) break;
    }
    std::vector<unsigned char> rgba(bitmap.size() * 4, 255);
    for (size_t i = 0; i < bitmap.size(); i++) rgba[i * 4 + 3] = bitmap[i];
    f->tex.reset(SDL_CreateTexture(r_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, f->size, f->size));
    SDL_UpdateTexture(f->tex.get(), nullptr, rgba.data(), f->size * 4);
    SDL_SetTextureBlendMode(f->tex.get(), SDL_BLENDMODE_BLEND);
    return *f;
}

void Gfx::fill(SDL_FRect b, Color c) {
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r_, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(r_, &b);
}

void Gfx::round(SDL_FRect b, float radius, Color c) {
    radius = std::min({radius, b.w / 2, b.h / 2});
    if (radius < 1) { fill(b, c); return; }
    // A fan with a one-pixel transparent rim for smooth edges
    const int n = std::max(4, int(radius / 2) + 3);
    std::vector<SDL_Vertex> v;
    std::vector<int> idx;
    const SDL_FColor in = fc(c);
    SDL_FColor out = in; out.a = 0;
    v.push_back({{b.x + b.w / 2, b.y + b.h / 2}, in, {0, 0}});
    const float cx[4] = {b.x + b.w - radius, b.x + radius, b.x + radius, b.x + b.w - radius};
    const float cy[4] = {b.y + b.h - radius, b.y + b.h - radius, b.y + radius, b.y + radius};
    for (int q = 0; q < 4; q++)
        for (int i = 0; i <= n; i++) {
            const float a = (q + float(i) / n) * 1.5707963f, dx = std::cos(a), dy = std::sin(a);
            v.push_back({{cx[q] + dx * (radius - .5f), cy[q] + dy * (radius - .5f)}, in, {0, 0}});
            v.push_back({{cx[q] + dx * (radius + .5f), cy[q] + dy * (radius + .5f)}, out, {0, 0}});
        }
    const int m = 4 * (n + 1);
    for (int i = 0; i < m; i++) {
        const int a = 1 + i * 2, d = 1 + ((i + 1) % m) * 2;
        for (int k : {0, a, d, a, a + 1, d, d, a + 1, d + 1}) idx.push_back(k);
    }
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(r_, nullptr, v.data(), int(v.size()), idx.data(), int(idx.size()));
}

void Gfx::corners(SDL_FRect b, float radius, Color c) {
    radius = std::min({radius, b.w / 2, b.h / 2});
    if (radius < 1) return;
    const int n = std::max(6, int(radius / 2) + 3);
    const SDL_FColor in = fc(c);
    SDL_FColor out = in; out.a = 0;
    std::vector<SDL_Vertex> v;
    std::vector<int> idx;
    for (int q = 0; q < 4; q++) {
        const bool right = q == 0 || q == 3, low = q < 2;
        const float cx = right ? b.x + b.w - radius : b.x + radius, cy = low ? b.y + b.h - radius : b.y + radius;
        const int first = int(v.size());
        v.push_back({{right ? b.x + b.w : b.x, low ? b.y + b.h : b.y}, in, {0, 0}});
        for (int i = 0; i <= n; i++) { // from the corner to the arc, with a soft pixel on its inside
            const float a = (q + float(i) / n) * 1.5707963f, dx = std::cos(a), dy = std::sin(a);
            v.push_back({{cx + dx * (radius + .5f), cy + dy * (radius + .5f)}, in, {0, 0}});
            v.push_back({{cx + dx * (radius - .5f), cy + dy * (radius - .5f)}, out, {0, 0}});
        }
        for (int i = 0; i < n; i++) {
            const int p = first + 1 + i * 2;
            for (int k : {first, p, p + 2, p, p + 1, p + 2, p + 2, p + 1, p + 3}) idx.push_back(k);
        }
    }
    const SDL_Rect clip{int(b.x), int(b.y), int(std::ceil(b.w)), int(std::ceil(b.h))};
    SDL_SetRenderClipRect(r_, &clip);
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(r_, nullptr, v.data(), int(v.size()), idx.data(), int(idx.size()));
    SDL_SetRenderClipRect(r_, nullptr);
}

void Gfx::outline(SDL_FRect b, float radius, float width, Color line, Color inside) {
    round(b, radius, line);
    round({b.x + width, b.y + width, b.w - 2 * width, b.h - 2 * width}, radius - width, inside);
}

void Gfx::line(float x0, float y0, float x1, float y1, float width, Color c) {
    const float dx = x1 - x0, dy = y1 - y0, len = std::max(.001f, std::sqrt(dx * dx + dy * dy));
    const float nx = -dy / len * width / 2, ny = dx / len * width / 2;
    const SDL_FColor k = fc(c);
    const SDL_Vertex v[4] = {{{x0 + nx, y0 + ny}, k, {}}, {{x1 + nx, y1 + ny}, k, {}}, {{x1 - nx, y1 - ny}, k, {}}, {{x0 - nx, y0 - ny}, k, {}}};
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(r_, nullptr, v, 4, idx, 6);
}

float Gfx::ascent(float size, Weight w) { return font(int(size + .5f), w).ascent; }

float Gfx::text(const std::string& s, float x, float y, float size, Color c, Weight w) {
    Font& f = font(int(size + .5f), w);
    SDL_SetTextureColorMod(f.tex.get(), c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(f.tex.get(), c.a);
    float px = std::round(x), py = std::round(y + f.ascent);
    for (int cp : decode(s)) {
        stbtt_aligned_quad q;
        stbtt_GetPackedQuad(f.chars.data(), f.size, f.size, cp - 32, &px, &py, &q, 0);
        if (cp == ' ') px += size * .06f; // Barlow's space is tight at small sizes
        const SDL_FRect src{q.s0 * f.size, q.t0 * f.size, (q.s1 - q.s0) * f.size, (q.t1 - q.t0) * f.size};
        const SDL_FRect dst{q.x0, q.y0, q.x1 - q.x0, q.y1 - q.y0};
        if (dst.w > 0) SDL_RenderTexture(r_, f.tex.get(), &src, &dst);
    }
    return px - x;
}

float Gfx::text_width(const std::string& s, float size, Weight w) {
    Font& f = font(int(size + .5f), w);
    float x = 0;
    for (int cp : decode(s)) x += f.chars[cp - 32].xadvance + (cp == ' ' ? size * .06f : 0);
    return x;
}

std::string Gfx::fit(const std::string& s, float size, float max_width, Weight w) {
    if (text_width(s, size, w) <= max_width) return s;
    std::string t = s;
    while (!t.empty() && text_width(t + "...", size, w) > max_width) {
        do t.pop_back(); while (!t.empty() && (t.back() & 0xc0) == 0x80);
    }
    while (!t.empty() && t.back() == ' ') t.pop_back();
    return t + "...";
}

std::vector<std::string> wrapped(Gfx& g, const std::string& t, float size, float width, Weight w) {
    std::vector<std::string> r{""};
    for (size_t at = 0; at < t.size();) {
        const size_t end = std::min(t.find(' ', at), t.size());
        const std::string word = t.substr(at, end - at), with = r.back().empty() ? word : r.back() + " " + word;
        if (!r.back().empty() && g.text_width(with, size, w) > width) r.push_back(word); else r.back() = with;
        at = end + 1;
    }
    return r;
}

} // namespace ui
