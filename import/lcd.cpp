// license:BSD-3-Clause
// How the drawing of a screen is read (shapes grouped by title, on black) follows MAME's src/emu/screen_svg.cpp
// (copyright-holders: Olivier Galibert). See third_party/LICENSES.md.
#include "lcd.h"
#include "../third_party/nanosvg.h"
#include "../third_party/nanosvgrast.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

namespace gw {
namespace {
bool overlap(const Rect& a, const Rect& b) { return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1; }
void join(Rect& a, const Rect& b) {
    if (a.empty()) { a = b; return; }
    a = {std::min(a.x0, b.x0), std::min(a.y0, b.y0), std::max(a.x1, b.x1), std::max(a.y1, b.y1)};
}
} // namespace

std::unique_ptr<LcdPanel> LcdPanel::build(const std::string& svg, int w, int h) {
    std::string text = svg; // nanosvg edits its input
    std::unique_ptr<NSVGimage, void (*)(NSVGimage*)> img(nsvgParse(&text[0], "px", 72), nsvgDelete);
    std::unique_ptr<NSVGrasterizer, void (*)(NSVGrasterizer*)> ras(nsvgCreateRasterizer(), nsvgDeleteRasterizer);
    if (!img || !ras || img->width <= 0 || img->height <= 0) return {};
    const float scale = std::min(w / img->width, h / img->height);

    auto p = std::make_unique<LcdPanel>();
    p->w_ = w;
    p->h_ = h;
    std::map<std::string, std::vector<NSVGshape*>> groups;
    std::vector<unsigned char> visible;
    for (auto* s = img->shapes; s; s = s->next) {
        visible.push_back(s->flags);
        if (s->title[0]) groups[s->title].push_back(s);
    }
    std::vector<uint8_t> buf(size_t(w) * h * 4);
    auto raster = [&] { nsvgRasterize(ras.get(), img.get(), 0, 0, scale, buf.data(), w, h, w * 4); };

    // Background: everything that is not a segment, on black as MAME does
    for (auto& [t, shapes] : groups) for (auto* s : shapes) s->flags &= ~NSVG_FLAGS_VISIBLE;
    raster();
    p->back_ = buf;
    for (size_t i = 0; i < buf.size(); i += 4) {
        for (int c = 0; c < 3; c++) p->back_[i + c] = uint8_t(buf[i + c] * buf[i + 3] / 255);
        p->back_[i + 3] = 255;
    }
    p->out_ = p->back_;

    // Segments: hide the background and draw non-overlapping ones together
    for (auto* s = img->shapes; s; s = s->next) s->flags &= ~NSVG_FLAGS_VISIBLE;
    struct Todo { std::vector<NSVGshape*>* shapes; Segment seg; };
    std::vector<Todo> todo;
    for (auto& [title, shapes] : groups) {
        Segment s{};
        char extra;
        if (std::sscanf(title.c_str(), "%d.%d.%d%c", &s.group, &s.bit, &s.common, &extra) != 3) continue;
        for (auto* sh : shapes) {
            const float pad = sh->stroke.type != NSVG_PAINT_NONE ? sh->strokeWidth * scale : 0;
            join(s.box, {std::max(0, int(std::floor(sh->bounds[0] * scale - pad)) - 1), std::max(0, int(std::floor(sh->bounds[1] * scale - pad)) - 1),
                         std::min(w, int(std::ceil(sh->bounds[2] * scale + pad)) + 1), std::min(h, int(std::ceil(sh->bounds[3] * scale + pad)) + 1)});
        }
        if (!s.box.empty()) todo.push_back({&shapes, std::move(s)});
    }
    while (!todo.empty()) {
        std::vector<Todo> now, later;
        for (auto& t : todo) {
            const bool clash = std::any_of(now.begin(), now.end(), [&](const Todo& o) { return overlap(o.seg.box, t.seg.box); });
            (clash ? later : now).push_back(std::move(t));
        }
        for (auto& t : now) for (auto* s : *t.shapes) s->flags |= NSVG_FLAGS_VISIBLE;
        raster();
        for (auto& t : now) {
            for (auto* s : *t.shapes) s->flags &= ~NSVG_FLAGS_VISIBLE;
            auto& s = t.seg;
            const int bw = s.box.x1 - s.box.x0, bh = s.box.y1 - s.box.y0;
            s.rgba.resize(size_t(bw) * bh * 4);
            for (int y = 0; y < bh; y++)
                std::memcpy(&s.rgba[size_t(y) * bw * 4], &buf[(size_t(y + s.box.y0) * w + s.box.x0) * 4], size_t(bw) * 4);
            p->segs_.push_back(std::move(s));
        }
        todo = std::move(later);
    }
    return p;
}

int LcdPanel::lit_count() const {
    return int(std::count_if(segs_.begin(), segs_.end(), [](const Segment& s) { return s.level > 127; }));
}

Snapshot::Snapshot(const Machine& m) {
    for (int g = 0; g < kGroups; g++)
        for (int b = 0; b < kBits; b++)
            for (int c = 0; c < kCommons; c++) level[g][b][c] = m.segment_level(g, b, c);
    for (int p = 0; p < PORT_COUNT; p++)
        for (int bit = 1; bit < 256; bit <<= 1) if (m.pressed(uint8_t(p), uint8_t(bit))) held[p] |= uint8_t(bit);
}

Rect LcdPanel::update(const Snapshot& now, float ghost) {
    Rect dirty;
    for (auto& s : segs_) {
        const float v = std::max(ghost, now.segment_level(s.group, s.bit, s.common));
        s.wanted = int(std::lround(std::min(1.0f, v) * 255));
        if (s.wanted != s.level) join(dirty, s.box);
    }
    if (dirty.empty()) return dirty;
    for (int y = dirty.y0; y < dirty.y1; y++)
        std::memcpy(&out_[(size_t(y) * w_ + dirty.x0) * 4], &back_[(size_t(y) * w_ + dirty.x0) * 4], size_t(dirty.x1 - dirty.x0) * 4);
    for (auto& s : segs_) {
        s.level = s.wanted;
        if (!s.level || !overlap(s.box, dirty)) continue;
        const int bw = s.box.x1 - s.box.x0;
        for (int y = std::max(s.box.y0, dirty.y0); y < std::min(s.box.y1, dirty.y1); y++)
            for (int x = std::max(s.box.x0, dirty.x0); x < std::min(s.box.x1, dirty.x1); x++) {
                const uint8_t* src = &s.rgba[(size_t(y - s.box.y0) * bw + (x - s.box.x0)) * 4];
                if (!src[3]) continue;
                const int a = src[3] * s.level / 255;
                uint8_t* dst = &out_[(size_t(y) * w_ + x) * 4];
                for (int c = 0; c < 3; c++) dst[c] = uint8_t((src[c] * a + dst[c] * (255 - a) + 127) / 255);
            }
    }
    return dirty;
}

} // namespace gw
