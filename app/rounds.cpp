// The controllers of the Micro Vs. System. The pictures of these units show no more of them than the upper edge, so they are drawn
// here, laid out as the real ones: a cross on the left, a round button on the right, a black band with the number. Their colour,
// the small buttons and the name come from the picture of the unit, as for every other game.
#include "controls.h"
#include "face.h"
#include <algorithm>
#include <cmath>

namespace ui {
namespace {

using Pic = std::vector<uint8_t>;
struct Canvas {
    Pic& p;
    int w, h;
    void dot(int x, int y, Color c, float a) {
        if (x < 0 || y < 0 || x >= w || y >= h || a <= 0) return;
        a = std::min(a, 1.f);
        uint8_t* q = &p[(size_t(y) * w + x) * 4];
        const uint8_t v[3] = {c.r, c.g, c.b};
        for (int i = 0; i < 3; i++) q[i] = uint8_t(q[i] + (v[i] - q[i]) * a + .5f);
    }
    // f(x, y) for every pixel in and around this box
    template <class F> void each(const SDL_FRect& b, float more, F f) {
        for (int y = std::max(0, int(b.y - more)); y < std::min(float(h), b.y + b.h + more); y++)
            for (int x = std::max(0, int(b.x - more)); x < std::min(float(w), b.x + b.w + more); x++) f(x, y);
    }
};

float box_distance(const SDL_FRect& b, float radius, float x, float y) {
    const float qx = std::fabs(x - b.x - b.w / 2) - b.w / 2 + radius, qy = std::fabs(y - b.y - b.h / 2) - b.h / 2 + radius;
    return std::hypot(std::max(qx, 0.f), std::max(qy, 0.f)) + std::min(std::max(qx, qy), 0.f) - radius;
}
float cover(float d) { return std::clamp(.5f - d, 0.f, 1.f); }
SDL_FRect shrunk(const SDL_FRect& b, float m) { return {b.x + m, b.y + m, b.w - 2 * m, b.h - 2 * m}; }
Color shade(Color c, float f) { const auto s = [&](uint8_t v) { return uint8_t(std::clamp(v * f, 0.f, 255.f)); }; return {s(c.r), s(c.g), s(c.b)}; }

constexpr Color kCase{233, 229, 219}, kCream{229, 223, 209}, kGrey{146, 148, 151}, kBlack{18, 18, 20}, kWhite{244, 244, 242};

float cross_distance(float s, float dx, float dy) { // s: from end to end
    const float arm = s * .345f, r = s * .035f;
    return std::min(box_distance({-s / 2, -arm / 2, s, arm}, r, dx, dy), box_distance({-arm / 2, -s / 2, arm, s}, r, dx, dy));
}

// held: -1, or the arm that is down: 0 up, 1 down, 2 left, 3 right
void draw_cross(Canvas& c, SDL_FPoint at, float s, float mm, int held) {
    const SDL_FRect b{at.x - s / 2, at.y - s / 2, s, s};
    c.each(b, 2.5f * mm, [&](int x, int y) {
        const float dx = x + .5f - at.x, dy = y + .5f - at.y, d = cross_distance(s, dx, dy);
        c.dot(x, y, kBlack, cover(d - .75f * mm));
        if (d > 1) return;
        const float in = -d / mm; // how far from the edge
        float light = 1 + .035f * (-dy / (s / 2));
        const float up = cross_distance(s, dx, dy - .35f * mm) - cross_distance(s, dx, dy + .35f * mm); // which way the edge looks
        if (in < .7f) light += (up < 0 ? -.15f : up > 0 ? .06f : 0) * (1 - in / .7f);
        const float along = std::max(std::fabs(dx), std::fabs(dy)), across = std::min(std::fabs(dx), std::fabs(dy)); // three fine grooves on each arm
        if (across < s * .10f) for (const float g : {.30f, .355f, .41f}) light -= .11f * std::clamp(1.2f - std::fabs(along - s * g) / (.16f * mm), 0.f, 1.f);
        const float hub = std::hypot(dx, dy) / (s * .10f); // the hollow in the middle
        if (hub < 1) light -= .10f * (1 - hub * hub) * (.6f - .5f * dy / (s * .10f));
        if (held >= 0) { const float t = held == 0 ? -dy : held == 1 ? dy : held == 2 ? -dx : dx; light *= 1 - .45f * std::clamp((t - s * .10f) / (s * .14f), 0.f, 1.f); }
        c.dot(x, y, shade(kCream, light), cover(d));
    });
}

void draw_button(Canvas& c, SDL_FPoint at, float s, float mm, bool held) {
    const float r = s / 2;
    c.each({at.x - r, at.y - r, s, s}, 2.5f * mm, [&](int x, int y) {
        const float dx = x + .5f - at.x, dy = y + .5f - at.y, d = std::hypot(dx, dy) - r;
        if (!held) c.dot(x, y, kBlack, .34f * std::clamp(1 - (std::hypot(dx, dy - .9f * mm) - r) / (1.1f * mm), 0.f, 1.f)); // its shadow
        c.dot(x, y, kBlack, cover(d - .6f * mm));
        const float d2 = held ? d + .35f * mm : d;
        if (d2 > 1) return;
        const float shine = std::hypot(dx + r * .25f, dy + r * .42f) / (r * .75f); // light from above, as in the packs
        float light = 1.0f - .15f * dy / r + .13f * std::max(0.f, 1 - shine * shine) - .10f * std::pow((d + r) / r, 4.f);
        if (-d2 < .8f * mm) light += (dy < 0 ? .14f : -.17f) * (1 + d2 / (.8f * mm)) * std::fabs(dy) / r;
        c.dot(x, y, shade(kGrey, held ? light * .66f : light), cover(d2));
    });
}

} // namespace

bool Face::rounds_game(const gw::GameInfo& g) {
    const std::string id = g.id;
    return id == "gnw_boxing" || id == "gnw_dkong3" || id == "gnw_dkhockey";
}

// Where the controllers go. One player: controller 1 lies across the display, a thumb at each end, and of controller 2 there is just the
// button, which pauses the game. Two players: both stand side by side, 2 on the left and 1 on the right, as on the unit.
bool Face::arrange_rounds(SDL_Renderer* r, GameView& v, const Want& want, SDL_FRect& rest) {
    want_ = want;
    hits.clear();
    sizes.clear();
    bodies.clear();
    plates_.clear();
    fields_.clear();
    rounds_.clear();
    downs_.clear();
    second_ = 0;
    flip_ = false;
    menu = sign_ = {};
    picture_.reset();
    pixels_.reset();
    has_name = false;
    if (!load(r, v)) return false;
    groups_ = columns_;
    for (int p : {int(Part::Small), int(Part::Tiny)}) if (const auto q = rows_.find(p); q != rows_.end()) groups_[p] = q->second;
    for (auto& [part, g] : groups_) g.box = {};
    const float mm = want.mm;
    SDL_FRect A = want.area;
    for (auto& h : want.holes) if (!want.sides) { // below the LCD
        const float y = h.y + h.h + 1.5f * mm;
        if (y - want.area.y > want.area.h * .7f) return false;
        if (y > A.y) { A.h -= y - A.y; A.y = y; }
    }
    if (!groups_.count(int(Part::Small)) || !groups_.count(int(Part::Tiny))) return false;
    Group &s = groups_[int(Part::Small)], &t = groups_[int(Part::Tiny)];
    Group* name = groups_.count(int(Part::Name)) ? &groups_[int(Part::Name)] : nullptr;
    Group* logo = groups_.count(int(Part::Logo)) ? &groups_[int(Part::Logo)] : nullptr;
    const auto width = [](const Group& g, float h) { return g.all.w / g.all.h * h; };
    const auto put = [&](Group& g, float x, float y, float h) { g.k = h / g.all.h; place(g, x, y); };

    const auto add = [&](int player, SDL_FRect b, float radius, bool cross, bool button) -> Round& { rounds_.push_back({b, radius, player, {}, {}, 0, 0, {}, cross, button, false}); return rounds_.back(); };
    // Lying: the cross at the left end, the button at the right one
    const auto lying = [&](int player, SDL_FRect b) {
        auto& o = add(player, b, b.h / 2, true, true);
        const float in = 3.3f * mm, ih = b.h - 2 * in, band = std::clamp(ih * .15f, 3.4f * mm, 4.6f * mm);
        o.band = {b.x + in, b.y + b.h - in - band - .9f * mm, b.w - 2 * in, band};
        const float free = o.band.y - b.y - in;
        o.cs = std::min(26 * mm, free - 1.6f * mm);
        o.bs = std::min(15 * mm, o.cs * .62f);
        o.c = {b.x + in + std::max(ih * .5f, o.cs / 2 + 2.6f * mm), b.y + in + .5f * mm + free / 2};
        o.b = {b.x + b.w - in - std::max(ih * .5f, o.bs / 2 + 4 * mm), b.y + in + free / 2 + 1.8f * mm};
    };
    // Standing: the button below the cross
    const auto standing = [&](int player, SDL_FRect b) {
        auto& o = add(player, b, std::min(b.w * .46f, 15 * mm), true, true);
        const float in = 2.6f * mm, iw = b.w - 2 * in, ih = b.h - 2 * in, band = 3.6f * mm;
        o.cs = std::min({26 * mm, iw - 2.2f * mm, (ih - band - 4.4f * mm) * .655f});
        o.bs = std::min(14 * mm, ih - band - o.cs - 5 * mm);
        o.c = {b.x + b.w / 2, b.y + in + 1.2f * mm + o.cs / 2};
        o.band = {b.x + in, o.c.y + o.cs / 2 + 1.1f * mm, iw, band};
        o.b = {b.x + b.w / 2 + iw * .13f, (o.band.y + band + b.y + b.h - in) / 2 - .1f * mm};
    };
    // Controller 2 while there is one player
    const auto pause = [&](SDL_FRect b) {
        auto& o = add(1, b, b.h / 2, false, true);
        o.small = true;
        o.bs = b.h - 3.6f * mm;
        o.b = {b.x + b.h / 2, b.y + b.h / 2};
    };
    if (want.menu) { sign_ = {A.x + 2 * mm, A.y + 2 * mm, 8.6f * mm, 5.8f * mm}; menu = {sign_.x - 1.7f * mm, sign_.y - 1.7f * mm, sign_.w + 3.4f * mm, sign_.h + 3.4f * mm}; }
    const float m = 2 * mm;
    // Game A and so on in a row, with Alarm and ACL behind them; as high as `h`, or as wide as `w`
    const auto small = [&](float x1, float y, float h, float w) {
        const float th = .62f;
        const float need = width(s, h) + 2 * mm + width(t, h * th);
        if (need > w) h *= w / need;
        const float tw = width(t, h * th), sw = width(s, h);
        put(t, x1 - tw, y + h * (1 - th) / 2, h * th);
        put(s, x1 - tw - 2 * mm - sw, y, h);
        return x1 - tw - 2 * mm - sw;
    };
    if (want.between == Between::Alone && !want.two) { // these LCDs are very wide: at the top, and everything else below
        const float frame = 1.1f * mm;
        const auto full = want.lcds(A)[0];
        const float room = A.w - 2 * (sign_.x + sign_.w + 1.4f * mm + frame - A.x), end = A.y + A.h - 1.6f * mm;
        float d = 0, lw = 0, lh = 0;
        for (d = std::min(38 * mm, A.w * .26f); d >= 22 * mm; d -= .5f * mm) { // not smaller than the thumbs need, but for the picture
            const float k = std::min(room / full.w, (end - d - 1.2f * mm - 2 * frame - .4f * mm - A.y) / full.h);
            if (k * full.w > lw && (d > 27 * mm || lw < room * .9f)) lw = k * full.w, lh = k * full.h;
            if (lw >= room - 1 || (d <= 27 * mm && lw >= room * .9f)) break;
        }
        if (d < 22 * mm) d = 22 * mm;
        float first = A.y + frame + .4f * mm;
        const float below = sign_.y + sign_.h + 1.2f * mm + frame; // on a high display as wide as that, below the menu's button
        if (const float k = std::min((A.w - 2 * frame - 1.2f * mm) / full.w, (end - d - 1.2f * mm - frame - below) / full.h); k * full.w > lw) lw = k * full.w, lh = k * full.h, first = below;
        const float x = std::ceil((A.w - std::floor(lw)) / 2), spare = std::max(0.f, end - d - 1.2f * mm - frame - lh - first);
        rest = {A.x + x, first + spare * .3f, A.w - 2 * x, lh + 1};
        const float y = end - d - std::min(8 * mm, spare * .3f), under = rest.y + rest.h + frame, x0 = A.x + m + d + 2 * mm, x1 = A.x + A.w - m - d - 2 * mm;
        if (x1 - x0 < 40 * mm || lw < A.w * .4f) return false;
        auto& a = add(0, {A.x + m, y, d, d}, d / 2, true, false);
        a.cs = std::min(26 * mm, d - 7 * mm);
        a.c = {a.box.x + d / 2, y + d / 2};
        auto& b = add(0, {A.x + A.w - m - d, y, d, d}, d / 2, false, true);
        b.bs = std::min(15 * mm, d * .48f);
        b.b = {b.box.x + d / 2, y + d / 2};
        const float h = std::min(9.5f * mm, (y + d - under) * .36f), full_w = width(s, h) + 2 * mm + width(t, h * .62f), wide = std::min(x1 - x0, full_w), middle = A.x + A.w / 2;
        const float ph = std::min(10 * mm, (y + d - under) * .36f), free = y + d - under - h - ph, top = under + free * .3f, low = top + h + free * .4f, pw = std::min(26 * mm, (x1 - x0) * .48f);
        small(middle + wide / 2, top, h, wide);
        const float nw = name ? std::min((x1 - x0) - pw - 4 * mm, width(*name, ph * .8f)) : 0, gap = name ? 5 * mm : 0, all = nw + gap + pw, x2 = middle - std::min(all, x1 - x0) / 2;
        if (name) { const float q = nw / width(*name, 1); put(*name, x2, low + (ph - q) / 2, q); for (auto& n : name->atoms) n.flags = fHard; }
        has_name = true;
        pause({x2 + std::min(all, x1 - x0) - pw, low, pw, ph});
    } else if (want.sides) { // the game goes between them
        const float w = std::min(36 * mm, A.w * .245f);
        if (w < 23 * mm || A.h < 44 * mm) return false;
        const float top = A.y + 10.5f * mm;
        if (want.two) {
            const float h = std::min({w * 1.55f, A.y + A.h - m - top, 56 * mm}), y = A.y + A.h - m - h;
            standing(1, {A.x + m, y, w, h});
            standing(0, {A.x + A.w - m - w, y, w, h});
        } else {
            const float y = std::min(A.y + A.h - m - w, A.y + A.h * .60f - w / 2);
            auto& a = add(0, {A.x + m, y, w, w}, w / 2, true, false);
            a.cs = std::min(26 * mm, w - 9 * mm);
            a.c = {a.box.x + w / 2, y + w / 2};
            auto& b = add(0, {A.x + A.w - m - w, y, w, w}, w / 2, false, true);
            b.bs = std::min(15 * mm, w * .46f);
            b.b = {b.box.x + w / 2, y + w / 2};
            pause({A.x + A.w - m - std::min(w, 27 * mm), A.y + m, std::min(w, 27 * mm), 10.5f * mm});
        }
        rest = {A.x + w + 2 * m, A.y, A.w - 2 * w - 4 * m, A.h};
        const float h = std::min(9.5f * mm, A.h * .16f), y = A.y + A.h - 1.6f * mm - h;
        const float nh = 7 * mm, room = rest.w;
        const float x = small(rest.x + room, y, h, room);
        if (name && x - rest.x > width(*name, 4.6f * mm) + 2 * mm) { const float q = std::min(nh, (x - rest.x - 2 * mm) / width(*name, 1)); put(*name, rest.x, y + (h - q) / 2, q); has_name = true; }
        else if (name && want.two && want.menu) { const float free = w + m - (sign_.x + sign_.w + 2 * mm - A.x), q = std::min(6.5f * mm, free / width(*name, 1)); put(*name, sign_.x + sign_.w + 2 * mm, sign_.y + (sign_.h - q) / 2, q); has_name = true; }
        else if (name && !want.two) { const float q = std::min(6.5f * mm, w / width(*name, 1)); put(*name, A.x + m, A.y + 10.8f * mm, q); has_name = rounds_[0].box.y > name->box.y + name->box.h + mm; if (!has_name) name->box = {}; }
        rest.h = y - 1.6f * mm - A.y;
        for (auto* g : {name}) if (g) for (auto& a : g->atoms) a.flags = fHard;
    } else {
        if (A.w < 58 * mm || A.h < 48 * mm) return false;
        const float y0 = A.y + 1.8f * mm, left = want.menu ? sign_.x + sign_.w + 2 * mm : A.x + m, right = A.x + A.w - m;
        const float sh = std::min(9.8f * mm, 9 * mm + (A.w / mm - 68) * .05f * mm);
        if (want.two) {
            float wide = std::min((A.w - 3 * m) / 2, 44 * mm);
            const bool band = A.h > 86 * mm; // room for the silver field
            const float top = y0 + sh + 1.6f * mm + (band ? 13 * mm : 0);
            const float x = small(right, y0, sh, right - left - (band ? 0 : 17 * mm));
            if (band) plates_.push_back({A.x - 10 * mm, top - 11.6f * mm, A.w + 20 * mm, 10 * mm});
            else if (name) { const float q = std::min(7 * mm, (x - left - 2 * mm) / width(*name, 1)); put(*name, left, y0 + (sh - q) / 2 - .4f * mm, q); has_name = q > 3.6f * mm; if (!has_name) name->box = {}; }
            const float h = std::min({A.y + A.h - 1.6f * mm - top, wide * 1.62f, 66 * mm}), y = A.y + A.h - 1.6f * mm - h;
            const float gap = std::max(m, (A.w - 2 * wide) / 3);
            standing(1, {A.x + gap, y, wide, h});
            standing(0, {A.x + A.w - gap - wide, y, wide, h});
        } else {
            small(right, y0, sh, right - left);
            const bool low = A.h < 53 * mm; // too low for controller 2; the menu pauses as well
            const float bh = low ? 5.4f * mm : std::clamp(A.h * .16f, 7.5f * mm, 10.5f * mm), top = y0 + sh + (low ? 1.9f : 2.5f) * mm, under = low ? 1.2f * mm : m;
            const float wide = std::min(A.w - 2 * m, 96 * mm), h = std::min({A.y + A.h - under - top - bh - 1.6f * mm, wide * .55f, 44 * mm});
            const float y = A.y + A.h - under - h - std::max(0.f, std::min(8 * mm, (A.h - 70 * mm) * .25f));
            plates_.push_back({A.x - 10 * mm, top, A.w + 20 * mm, bh});
            lying(0, {A.x + (A.w - wide) / 2, y, wide, h});
        }
        if (!plates_.empty()) { // the silver field with the name, as on the unit
            const auto& f = plates_[0];
            const float pw = 25 * mm;
            float end = right;
            if (!want.two && f.h > 7 * mm) { pause({right - pw, f.y + .2f * mm, pw, f.h - .4f * mm}); end = right - pw - 2 * mm; }
            float x = A.x + m;
            if (name) { const float q = std::min(f.h - std::min(1.4f * mm, f.h * .12f), (end - x) / width(*name, 1)); put(*name, x, f.y + (f.h - q) / 2, q); x += name->box.w + 2 * mm; has_name = true; }
            if (logo && end - x > width(*logo, 3.6f * mm)) { const float q = std::min(f.h * .62f, (end - x) / width(*logo, 1)); put(*logo, end - logo->all.w / logo->all.h * q, f.y + (f.h - q) / 2, q); }
            for (auto* g : {name, logo}) if (g) for (auto& a : g->atoms) a.flags = fSecond;
        } else if (name) for (auto& a : name->atoms) a.flags = fHard;
    }
    for (auto& o : rounds_) if ((o.cross && o.cs < 14 * mm) || (o.button && !o.small && o.bs < 6.8f * mm)) return false;

    // What can be touched
    const auto& info = *v.data->info;
    const auto input = [&](gw::Action a, int player) { for (int i = 0; i < info.input_count; i++) if (info.inputs[i].action == a && info.inputs[i].player == player) return i; return -1; };
    for (auto& o : rounds_) {
        if (o.cross) for (const auto a : {gw::Action::Up, gw::Action::Down, gw::Action::Left, gw::Action::Right}) {
            const float far = o.cs * .345f, size = o.cs * .5f;
            const float dx = a == gw::Action::Left ? -far : a == gw::Action::Right ? far : 0, dy = a == gw::Action::Up ? -far : a == gw::Action::Down ? far : 0;
            hits.push_back({{o.c.x + dx - size / 2, o.c.y + dy - size / 2, size, size}, input(a, o.player)});
            sizes.push_back({hits.back().input, o.cs / mm, 0});
            bodies.push_back({hits.back().input, {o.c.x - o.cs / 2, o.c.y - o.cs / 2, o.cs, o.cs}, true});
        }
        if (!o.button) continue;
        const float size = o.small ? o.box.h : o.bs + 2.4f * mm;
        hits.push_back({o.small ? o.box : SDL_FRect{o.b.x - size / 2, o.b.y - size / 2, size, size}, input(gw::Action::Button1, o.player)});
        sizes.push_back({hits.back().input, o.bs / mm, 0, o.b});
        bodies.push_back({hits.back().input, {o.b.x - o.bs / 2, o.b.y - o.bs / 2, o.bs, o.bs}, false});
    }
    for (auto* g : {&s, &t}) for (auto& h : v.places()) for (auto& a : g->atoms) {
        const float cx = h.box.x + h.box.w / 2, cy = h.box.y + h.box.h / 2;
        if (cx < a.cut.x || cy < a.cut.y || cx > a.cut.x + a.cut.w || cy > a.cut.y + a.cut.h) continue;
        const auto b = moved(a, {h.box.x, h.box.y, h.box.w, h.box.h});
        const bool tiny = g == &t;
        SDL_FRect to{0, 0, std::max(b.w * g->k, (tiny ? 5.f : 9.f) * mm), std::max(b.h * g->k, (tiny ? 5.f : 8.1f) * mm)};
        to.x = g->box.x + (b.x + b.w / 2 - g->all.x) * g->k - to.w / 2;
        to.y = g->box.y + (b.y + b.h / 2 - g->all.y) * g->k - to.h / 2;
        if (const float d = menu.x + menu.w + 1 - to.x; menu.w > 0 && d > 0 && to.y < menu.y + menu.h) { to.x += d; to.w -= d; } // the menu keeps its own
        hits.push_back({to, h.input, h.printed});
        bodies.push_back({h.input, {to.x + (to.w - b.w * g->k) / 2, to.y + (to.h - b.h * g->k) / 2, b.w * g->k, b.h * g->k}, false});
        if (!tiny) sizes.push_back({h.input, b.w * g->k / mm, 0});
        break;
    }
    return true;
}

// Text as a mask, drawn over the picture.
static void ink(Gfx& g, Canvas& c, const std::string& text, float x, float y, float size, Color to, int align) {
    const float w = g.text_width(text, size, Weight::SemiBold);
    const int tw = int(w) + 4, th = int(size * 1.4f) + 4;
    Texture target(SDL_CreateTexture(g.sdl(), SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, tw, th));
    if (!target) return;
    SDL_Texture* before = SDL_GetRenderTarget(g.sdl());
    SDL_SetRenderTarget(g.sdl(), target.get());
    SDL_SetRenderDrawColor(g.sdl(), 0, 0, 0, 255);
    SDL_RenderClear(g.sdl());
    g.text(text, 2, 2, size, {255, 255, 255}, Weight::SemiBold);
    SDL_Surface* raw = SDL_RenderReadPixels(g.sdl(), nullptr);
    SDL_SetRenderTarget(g.sdl(), before);
    SDL_Surface* px = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
    SDL_DestroySurface(raw);
    if (!px) return;
    const int X = int(std::lround(align < 0 ? x : align > 0 ? x - w : x - w / 2)) - 2, Y = int(std::lround(y - size * .62f)) - 2;
    for (int b = 0; b < px->h; b++) for (int a = 0; a < px->w; a++) c.dot(X + a, Y + b, to, (static_cast<const uint8_t*>(px->pixels) + b * px->pitch)[a * 4] / 255.f);
    SDL_DestroySurface(px);
}

void Face::paint_rounds(SDL_Renderer* r, GameView& v, std::vector<uint8_t>& pic, int W, int H) {
    const float mm = want_.mm, ox = want_.area.x, oy = want_.area.y;
    const auto& info = *v.data->info;
    const bool boxing = std::string(info.id) == "gnw_boxing";
    const Pic ground = pic;
    Canvas c{pic, W, H};
    const auto word = [&](gw::Action a, int player) { std::string t; for (int i = 0; i < info.input_count; i++) if (info.inputs[i].action == a && info.inputs[i].player == player) t = slot_name(info, slot_of(info, info.inputs[i])); for (auto& q : t) q = char(std::toupper(static_cast<unsigned char>(q))); return t; };
    if (!plates_.empty()) { // the black line above the silver field, with one in the colour of the case
        const float y = plates_[0].y - oy;
        c.each({0, y - 1.7f * mm, float(W), 1.7f * mm}, 1, [&](int x, int b) { c.dot(x, b, kBlack, std::clamp(std::min(b + 1 - (y - 1.7f * mm), y - .75f * mm - b), 0.f, 1.f)); });
    }
    for (auto o : rounds_) {
        o.box.x -= ox; o.box.y -= oy; o.c.x -= ox; o.c.y -= oy; o.b.x -= ox; o.b.y -= oy; o.band.x -= ox; o.band.y -= oy;
        const float rim = (o.small ? 1 : o.box.w > o.box.h ? 1.9f : 1.5f) * mm, ring = (o.small ? .6f : 1.2f) * mm;
        const SDL_FRect in = shrunk(o.box, rim), face = shrunk(o.box, rim + ring);
        c.each(o.box, 3 * mm, [&](int x, int y) {
            const float px = x + .5f, py = y + .5f, d = box_distance(o.box, o.radius, px, py);
            c.dot(x, y, kBlack, .42f * std::clamp(1 - box_distance(o.box, o.radius, px, py - .9f * mm) / (1.7f * mm), 0.f, 1.f) * (d > -1 ? 1 : 0));
            if (d > 1) return;
            const float edge = box_distance(o.box, o.radius, px, py + .5f) - box_distance(o.box, o.radius, px, py - .5f); // -1 at the top, 1 at the bottom
            c.dot(x, y, shade(kCase, 1 - edge * (d > -.6f * mm ? .10f : .025f)), cover(d));
            const float d1 = box_distance(in, o.radius - rim, px, py);
            c.dot(x, y, shade(kCase, .80f), cover(d1 - .25f * mm));
            c.dot(x, y, {26, 27, 30}, cover(d1));
            const float d2 = box_distance(face, o.radius - rim - ring, px, py);
            c.dot(x, y, {70, 72, 76}, cover(std::fabs(d2 - .18f * mm) - .12f * mm) * (edge > 0 ? .8f : .25f));
            const uint8_t* g = &ground[(size_t(y) * W + x) * 4];
            const Color own = o.small && !plates_.empty() ? base_ : Color{g[0], g[1], g[2]};
            c.dot(x, y, own, cover(d2));
            if (o.band.w > 0) c.dot(x, y, kBlack, cover(d2) * cover(std::max(o.band.y - py, py - o.band.y - o.band.h)));
        });
        const std::string number = "CONTROLLER " + std::to_string(o.player + 1);
        if (!want_.g) continue;
        auto& g = *want_.g;
        const std::string act = word(gw::Action::Button1, o.player), left = word(gw::Action::Left, o.player), right = word(gw::Action::Right, o.player);
        if (o.small) {
            const float x = o.b.x + o.bs / 2 + 1.6f * mm;
            ink(g, c, number, x, o.box.y + o.box.h * .36f, 1.75f * mm, kWhite, -1);
            ink(g, c, "PAUSE", x, o.box.y + o.box.h * .66f, 2.3f * mm, kWhite, -1);
            continue;
        }
        if (o.band.w > 0) ink(g, c, number, o.band.x + o.band.w / 2, o.band.y + o.band.h / 2, o.band.h * .66f, kWhite, 0);
        if (o.cross && o.button && o.box.w > o.box.h) { // the directions between the two, as on the real one
            const float x = o.c.x + o.cs * .53f, size = std::min(1.75f * mm, o.cs * .075f), arm = std::max(size * .92f, 1.25f * mm), y = o.c.y - o.cs * .175f - .9f * mm - size * 2.1f;
            c.each({x - arm, y - arm, 2 * arm, 2 * arm}, 2, [&](int a, int b) {
                const float dx = std::fabs(a + .5f - x), dy = std::fabs(b + .5f - y), line = .14f * mm;
                const float along = std::max(dx, dy), across = std::min(dx, dy), tip = arm - along;
                c.dot(a, b, kWhite, cover(std::max(along - arm, across - (tip < .9f * mm ? std::max(0.f, tip) * .55f : line))));
            });
            ink(g, c, "UP", x, y - arm - size * .8f, size, kWhite, 0);
            ink(g, c, "DOWN", x, y + arm + size * .75f, size, kWhite, 0);
            const float side = arm + .5f * mm, fits = std::min(size, size * (o.cs * .355f - side - 1.1f * mm) / std::max(1.f, g.text_width(left, size, Weight::SemiBold)));
            ink(g, c, left, x - side, y, fits, kWhite, 1);
            ink(g, c, right, x + side, y, size, kWhite, -1);
            ink(g, c, act, o.b.x, o.b.y - o.bs / 2 - 2.4f * mm, 2.6f * mm, kWhite, 0);
        } else {
            if (o.cross && (boxing || !o.button)) { // in the free corners below the arms
                const float x = o.cs * .345f, y = o.cs * .30f, size = std::min(1.8f * mm, o.cs * .07f);
                ink(g, c, left, o.c.x - x, o.c.y + y, size, kWhite, 0);
                ink(g, c, right, o.c.x + x, o.c.y + y, size, kWhite, 0);
            }
            if (o.button && o.cross) ink(g, c, act, o.b.x - o.bs / 2 - 1.3f * mm, o.b.y, std::min(2.4f * mm, 2.4f * mm * (o.b.x - o.bs / 2 - o.band.x - 3 * mm) / g.text_width(act, 2.4f * mm, Weight::SemiBold)), kWhite, 1);
            else if (o.button) ink(g, c, act, o.b.x, o.b.y - o.bs / 2 - 2.3f * mm, 2.5f * mm, kWhite, 0);
            if (o.cross && !o.button && o.box.h / 2 - 6.6f * mm > o.cs / 2) ink(g, c, number, o.c.x, o.box.y + o.box.h - 5.2f * mm, 1.7f * mm, kWhite, 0);
        }
    }
    // The buttons, and each of them held: only what differs is kept
    const auto draw_one = [&](Canvas& to, const Round& o, bool cross, int held) {
        if (cross) draw_cross(to, {o.c.x - ox, o.c.y - oy}, o.cs, mm, held); else draw_button(to, {o.b.x - ox, o.b.y - oy}, o.bs, mm, held >= 0);
    };
    const Pic bare = pic;
    for (auto& o : rounds_) { if (o.cross) draw_one(c, o, true, -1); if (o.button) draw_one(c, o, false, -1); }
    const auto keep = [&](const Round& o, bool cross, int held, int in) {
        const float s = (cross ? o.cs : o.bs) / 2 + 3 * mm;
        const SDL_FPoint at = cross ? o.c : o.b;
        const int x0 = std::max(0, int(at.x - ox - s)), y0 = std::max(0, int(at.y - oy - s)), x1 = std::min(W, int(at.x - ox + s)), y1 = std::min(H, int(at.y - oy + s));
        Pic held_pic = bare;
        Canvas hc{held_pic, W, H};
        draw_one(hc, o, cross, held);
        Pic out(size_t(x1 - x0) * (y1 - y0) * 4);
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
            const uint8_t *p = &held_pic[(size_t(y) * W + x) * 4], *q = &pic[(size_t(y) * W + x) * 4];
            uint8_t* t = &out[(size_t(y - y0) * (x1 - x0) + x - x0) * 4];
            for (int i = 0; i < 3; i++) t[i] = p[i];
            t[3] = p[0] != q[0] || p[1] != q[1] || p[2] != q[2] ? 255 : 0;
        }
        downs_.push_back({in, {ox + x0, oy + y0, float(x1 - x0), float(y1 - y0)}, {x1 - x0, y1 - y0, std::move(out)}, {}});
    };
    size_t n = 0; // in the order of `hits`
    for (auto& o : rounds_) {
        if (o.cross) for (int i = 0; i < 4; i++) keep(o, true, i, hits[n++].input);
        if (o.button) keep(o, false, 0, hits[n++].input);
    }
}

} // namespace ui
