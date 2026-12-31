// license:BSD-3-Clause
// How a layout file is read (blending, turning, order, what is shown when) follows MAME's src/emu/rendlay.cpp
// (copyright-holders: Aaron Giles, Vas Crabb). See third_party/LICENSES.md.
#include "artwork.h"
#include <cmath>
#include "../third_party/pugixml.hpp"
#include "../third_party/stb_image.h"
#include <algorithm>
#include <cstring>

namespace gw {
namespace {

struct Component { std::string image; float color[4] = {1, 1, 1, 1}; int state = -1; };
using Elements = std::map<std::string, std::vector<Component>>;

void read_color(pugi::xml_node n, float* c) {
    if (!n) return;
    c[0] = n.attribute("red").as_float(1);
    c[1] = n.attribute("green").as_float(1);
    c[2] = n.attribute("blue").as_float(1);
    c[3] = n.attribute("alpha").as_float(1);
}

RectF read_bounds(pugi::xml_node n) {
    if (n.attribute("left")) {
        const float l = n.attribute("left").as_float(), t = n.attribute("top").as_float();
        return {l, t, n.attribute("right").as_float() - l, n.attribute("bottom").as_float() - t};
    }
    return {n.attribute("x").as_float(), n.attribute("y").as_float(), n.attribute("width").as_float(1), n.attribute("height").as_float(1)};
}

int port_number(const std::string& tag) {
    if (tag == "BA") return PORT_BA;
    if (tag == "B") return PORT_B;
    if (tag == "ACL") return PORT_ACL;
    if (tag.size() == 4 && tag.compare(0, 3, "IN.") == 0 && tag[3] >= '0' && tag[3] <= '7') return tag[3] - '0';
    return -1;
}

} // namespace

std::vector<View> parse_layout(const Bytes& lay, std::string& error) {
    pugi::xml_document doc;
    const auto res = doc.load_buffer(lay.data(), lay.size());
    if (!res) { error = res.description(); return {}; }
    const auto root = doc.child("mamelayout");
    Elements elements;
    for (auto e : root.children("element")) {
        auto& list = elements[e.attribute("name").value()];
        for (auto c : e.children()) {
            Component k;
            if (!std::strcmp(c.name(), "image")) k.image = c.attribute("file").value();
            else if (std::strcmp(c.name(), "rect")) continue;
            read_color(c.child("color"), k.color);
            if (c.attribute("state")) k.state = c.attribute("state").as_int();
            list.push_back(k);
        }
    }

    std::vector<View> views;
    for (auto v : root.children("view")) {
        View view;
        view.name = v.attribute("name").value();
        std::vector<LayoutItem> layers[4]; // screens and elements, overlays, bezels, cpanels
        for (auto n : v.children()) {
            const std::string kind = n.name();
            const bool screen = kind == "screen";
            if (!screen && kind != "element" && kind != "overlay" && kind != "bezel" && kind != "cpanel" && kind != "backdrop") continue;
            // These only exist to make MAME preload its images; later items cover them.
            if (!std::strcmp(n.attribute("name").value(), "dummy")) continue;

            LayoutItem it;
            it.bounds = read_bounds(n.child("bounds"));
            const std::string blend = n.attribute("blend").value();
            it.blend = blend == "none" ? Blend::None : blend == "multiply" ? Blend::Multiply : blend == "add" ? Blend::Add
                     : blend == "alpha" ? Blend::Alpha : screen ? Blend::None : kind == "overlay" ? Blend::Multiply
                     : kind == "backdrop" ? Blend::Add : Blend::Alpha;
            float color[4] = {1, 1, 1, 1};
            read_color(n.child("color"), color);
            if (auto o = n.child("orientation")) {
                const int rot = o.attribute("rotate").as_int();
                if (rot == 90) { it.swap_xy = it.flip_x = true; }
                else if (rot == 180) it.flip_x = it.flip_y = true;
                else if (rot == 270) { it.swap_xy = it.flip_y = true; }
                if (o.attribute("swapxy").as_bool()) it.swap_xy = !it.swap_xy;
                if (o.attribute("flipx").as_bool()) it.flip_x = !it.flip_x;
                if (o.attribute("flipy").as_bool()) it.flip_y = !it.flip_y;
            }
            auto& layer = layers[kind == "overlay" ? 1 : kind == "bezel" ? 2 : kind == "cpanel" ? 3 : 0];
            if (screen) {
                it.screen = n.attribute("index").as_int();
                std::copy(color, color + 4, it.color);
                layer.push_back(it);
                continue;
            }
            const char* ref = n.attribute("ref").value();
            const auto el = elements.find(*ref ? ref : n.attribute("element").value());
            if (el == elements.end()) continue;
            const int port = port_number(n.attribute("inputtag").value());
            const int mask = n.attribute("inputmask").as_int();
            // An always-on black cover for the preloaded images; it would hide the unit's transparent edges.
            if (port >= 0 && !mask) continue;
            for (auto& c : el->second) {
                LayoutItem one = it;
                one.image = c.image;
                for (int i = 0; i < 4; i++) one.color[i] = color[i] * c.color[i];
                if (c.state >= 0) {
                    if (port < 0 || !mask) { if (c.state != 0) continue; } // never shown
                    else if (c.state != 1) continue;
                    else { one.port = port; one.mask = mask; }
                }
                layer.push_back(one);
            }
        }
        for (auto& l : layers) view.items.insert(view.items.end(), l.begin(), l.end());
        if (auto b = v.child("bounds")) view.bounds = read_bounds(b);
        else {
            float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
            for (auto& i : view.items) {
                x0 = std::min(x0, i.bounds.x); y0 = std::min(y0, i.bounds.y);
                x1 = std::max(x1, i.bounds.x + i.bounds.w); y1 = std::max(y1, i.bounds.y + i.bounds.h);
            }
            view.bounds = {x0, y0, x1 - x0, y1 - y0};
        }
        if (!view.items.empty() && view.bounds.w > 0 && view.bounds.h > 0) views.push_back(std::move(view));
    }
    if (views.empty()) error = "no usable views";
    return views;
}

View plain_view(const GameInfo& g) {
    View v;
    v.name = "LCD only";
    float x = 0, y = 0;
    const float gap = 40;
    for (int i = 0; i < g.screen_count; i++) {
        const auto& s = g.screens[i];
        LayoutItem it;
        it.screen = i;
        it.blend = Blend::None;
        it.bounds = {x, y, float(s.w), float(s.h)};
        v.items.push_back(it);
        v.bounds.w = std::max(v.bounds.w, x + s.w);
        v.bounds.h = std::max(v.bounds.h, y + s.h);
        if (g.layout == Layout::Vertical) y += s.h + gap; else x += s.w + gap;
    }
    return v;
}

int default_view(const std::vector<View>& views) {
    for (size_t i = 0; i < views.size(); i++) if (views[i].name == "Unit Only") return int(i);
    return 0;
}

bool image_size(const Bytes& file, int& w, int& h) {
    int n = 0;
    return !file.empty() && stbi_info_from_memory(file.data(), int(file.size()), &w, &h, &n) && w > 0 && h > 0
        && w <= 16384 && h <= 16384 && int64_t(w) * h <= 64'000'000;
}

std::string layout_name(const Zip& pack) {
    std::string best;
    int best_score = 0;
    for (auto& n : pack.names()) {
        const auto slash = n.find_last_of("/\\");
        std::string base = slash == std::string::npos ? n : n.substr(slash + 1);
        for (auto& c : base) if (c >= 'A' && c <= 'Z') c += 32;
        if (base.size() < 5 || base.compare(base.size() - 4, 4, ".lay") != 0 || base[0] == '.' || n.rfind("__MACOSX", 0) == 0) continue;
        const int depth = int(std::count(n.begin(), n.end(), '/') + std::count(n.begin(), n.end(), '\\'));
        const int score = 1000 - depth * 2 + (base == "default.lay");
        if (score > best_score) { best_score = score; best = n; }
    }
    return best;
}

std::vector<View> read_pack(const Zip& pack, std::string& error) {
    const std::string name = layout_name(pack);
    if (name.empty()) { error = "no layout file"; return {}; }
    const auto lay = pack.read(name);
    if (!lay || lay->size() > (8u << 20)) { error = "the layout file is damaged"; return {}; }
    auto views = parse_layout(*lay, error);
    // Image names are relative to the layout. They are only ever looked up in the pack's own list of files.
    const auto slash = name.find_last_of("/\\");
    if (slash != std::string::npos)
        for (auto& v : views) for (auto& i : v.items) if (!i.image.empty()) i.image = name.substr(0, slash + 1) + i.image;
    const auto sane = [](const RectF& b) { return std::isfinite(b.x) && std::isfinite(b.y) && b.w > 0 && b.h > 0 && b.w < 1e6f && b.h < 1e6f && std::abs(b.x) < 1e6f && std::abs(b.y) < 1e6f; };
    views.erase(std::remove_if(views.begin(), views.end(), [&](const View& v) { return !sane(v.bounds); }), views.end());
    if (views.empty() && error.empty()) error = "the layout has no views";
    return views;
}

bool decode_image(const Bytes& file, Image& out, int max_dim) {
    int w = 0, h = 0, n = 0;
    if (!image_size(file, w, h)) return false;
    uint8_t* px = stbi_load_from_memory(file.data(), int(file.size()), &w, &h, &n, 4);
    if (!px) return false;
    // shrink by whole steps when far larger than needed
    int step = 1;
    while (std::max(w, h) / (step + 1) >= max_dim) step++;
    const int fw = w / step, fh = h / step;
    Bytes shrunk;
    uint8_t* small = px;
    if (step == 1) {
        for (uint8_t *p = px, *end = px + size_t(w) * h * 4; p < end; p += 4) if (!p[3]) p[0] = p[1] = p[2] = 0;
    } else {
        shrunk.resize(size_t(fw) * fh * 4);
        small = shrunk.data();
        for (int y = 0; y < fh; y++)
            for (int x = 0; x < fw; x++) {
                uint32_t c[3] = {}, a = 0;
                for (int j = 0; j < step; j++)
                    for (int i = 0; i < step; i++) {
                        const uint8_t* s = px + (size_t(y * step + j) * w + x * step + i) * 4;
                        a += s[3];
                        for (int k = 0; k < 3; k++) c[k] += s[k] * s[3];
                    }
                uint8_t* d = &small[(size_t(y) * fw + x) * 4];
                for (int k = 0; k < 3; k++) d[k] = a ? uint8_t(c[k] / a) : 0;
                d[3] = uint8_t(a / (step * step));
            }
    }
    int x0 = fw, y0 = fh, x1 = 0, y1 = 0;
    for (int y = 0; y < fh; y++) {
        const uint8_t* line = small + size_t(y) * fw * 4 + 3;
        int l = 0, r = fw;
        while (l < fw && line[l * 4] <= 2) l++;
        if (l == fw) continue;
        while (line[(r - 1) * 4] <= 2) r--;
        x0 = std::min(x0, l); x1 = std::max(x1, r); y0 = std::min(y0, y); y1 = y + 1;
    }
    if (x1 <= x0) { x0 = y0 = 0; x1 = y1 = 1; }
    out.full_w = fw; out.full_h = fh;
    out.x = x0; out.y = y0; out.w = x1 - x0; out.h = y1 - y0;
    out.rgba.resize(size_t(out.w) * out.h * 4);
    for (int y = 0; y < out.h; y++) std::memcpy(&out.rgba[size_t(y) * out.w * 4], &small[(size_t(y + y0) * fw + x0) * 4], size_t(out.w) * 4);
    stbi_image_free(px);
    return true;
}

} // namespace gw
