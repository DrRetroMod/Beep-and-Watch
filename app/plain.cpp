// The plain touch buttons: drawn by the app, with the shapes of those on the unit. They are where the face of the unit has its
// buttons (pieces.cpp), or where a usual controller has them if there are no pictures of the unit.
#include "app.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>

namespace ui {
using gw::Action;

// Which units have a cross in one piece, a rocker, and small buttons that are upright or round
static bool among(const char* list, const gw::GameInfo& g) {
    const std::string id = " " + std::string(g.id).substr(4) + " ";
    return std::strstr(list, id.c_str()) != nullptr;
}
static bool has_cross(const gw::GameInfo& g) { return among(" dkjrp dkong dkong2 ghouse zelda gcliff bsweep rshower boxing dkhockey dkong3 ", g); }
static bool has_rocker(const gw::GameInfo& g) { return among(" squish mickdon mbaway popeyep snoopyp cgrab ssparky mario mariocmt ", g); }
static bool names_above(const gw::GameInfo& g) { return among(" ball fires helmet vermin flagman judge lion manholeg dkcirc dkjrp mmousep popeyep snoopyp mbaway ", g); }

static SDL_FPoint middle(const SDL_FRect& b) { return {b.x + b.w / 2, b.y + b.h / 2}; }
static SDL_FRect about(SDL_FPoint c, float w, float h) { return {c.x - w / 2, c.y - h / 2, w, h}; }
static bool sideways(Action a) { return a == Action::Left || a == Action::Right || a == Action::LLeft || a == Action::LRight || a == Action::RLeft || a == Action::RRight; }
static bool upright(Action a) { return a == Action::Up || a == Action::Down || a == Action::LUp || a == Action::LDown || a == Action::RUp || a == Action::RDown; }
static int side_of(Action a) { // up, down, left, right
    switch (a) {
    case Action::Up: case Action::LUp: case Action::RUp: return 0;
    case Action::Down: case Action::LDown: case Action::RDown: return 1;
    case Action::Left: case Action::LLeft: case Action::RLeft: return 2;
    case Action::Right: case Action::LRight: case Action::RRight: return 3;
    default: return -1;
    }
}
static int thumb_of(Action a) { return a >= Action::LUp && a <= Action::LRight ? 1 : a >= Action::RUp && a <= Action::RRight ? 2 : 0; }

// What the buttons look like, from where they are: `at` has the middle and the size of each.
std::vector<PlayScreen::Shape> PlayScreen::shapes(const std::vector<Button>& at, float mm) const {
    const auto& info = *game_.info;
    std::vector<Shape> r;
    std::vector<char> done(at.size(), 0);
    const bool cross = has_cross(info), rocker = has_rocker(info);
    for (size_t i = 0; i < at.size(); i++) {
        if (done[i]) continue;
        const auto& in = info.inputs[at[i].input];
        const int way = side_of(in.action);
        Shape s;
        s.input[0] = at[i].input;
        const auto mates = [&](bool all) { // the others of the same piece
            std::vector<size_t> m;
            for (size_t j = 0; j < at.size(); j++) {
                const auto& o = info.inputs[at[j].input];
                if (!done[j] && side_of(o.action) >= 0 && o.player == in.player && thumb_of(o.action) == thumb_of(in.action) && (all || upright(o.action) == upright(in.action))) m.push_back(j);
            }
            return m;
        };
        if (way >= 0 && (cross || rocker)) {
            const auto m = mates(cross);
            if (m.size() == (cross ? 4u : 2u)) {
                std::fill(std::begin(s.input), std::end(s.input), -1);
                float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, size = 0;
                for (size_t j : m) {
                    done[j] = 1;
                    s.input[side_of(info.inputs[at[j].input].action)] = at[j].input;
                    x0 = std::min(x0, at[j].at.x); x1 = std::max(x1, at[j].at.x); y0 = std::min(y0, at[j].at.y); y1 = std::max(y1, at[j].at.y);
                    size = std::max(size, at[j].size);
                }
                const SDL_FPoint c{(x0 + x1) / 2, (y0 + y1) / 2};
                s.kind = cross ? Shape::Cross : Shape::Rocker;
                if (cross) s.box = about(c, size, size);
                else {
                    size = std::max(size, std::max(x1 - x0, y1 - y0) * 1.35f); // a stick is not as wide as its way
                    s.box = upright(in.action) ? about(c, size * .4f, size) : about(c, size, size * .4f);
                }
                r.push_back(s);
                continue;
            }
        }
        done[i] = 1;
        const float d = at[i].size;
        if (in.action >= Action::Alarm) s.kind = Shape::Dot, s.box = about(at[i].at, std::clamp(d, 2.6f * mm, 3.6f * mm), std::clamp(d, 2.6f * mm, 3.6f * mm));
        else if (in.action >= Action::GameA) {
            s.kind = Shape::Pill;
            const float w = std::min(d, 9 * mm);
            s.box = among(" smb climber bfight ", info) ? about(at[i].at, w * .86f, w * .86f) : among(" mario lboat rshower ", info) ? about(at[i].at, w * .58f, w) : about(at[i].at, w, w * .58f);
        } else s.box = about(at[i].at, d, d);
        r.push_back(s);
    }
    return r;
}

// Finds places for the names: next to the button on the side where the unit has them, or where there is room; at last on the button.
void PlayScreen::name_shapes(const std::vector<Shape>& all, SDL_FRect area, std::vector<SDL_FRect> taken, float mm) {
    std::string key = std::to_string(mm);
    const auto add = [&](const SDL_FRect& b) { for (float f : {b.x, b.y, b.w, b.h}) key += " " + std::to_string(int(std::lround(f))); };
    add(area);
    for (auto& s : all) add(s.box);
    key += "t";
    for (auto& t : taken) add(t);
    if (key == labels_for_) return;
    labels_for_ = key;
    labels_.clear();
    auto& g = *a_.g;
    const auto& info = *game_.info;
    const float gap = .8f * mm;
    for (auto& s : all) {
        if (s.kind != Shape::Cross) { taken.push_back(s.box); continue; }
        const float t = s.box.w * .36f; // the corners beside its arms are free
        taken.push_back({s.box.x, s.box.y + (s.box.h - t) / 2, s.box.w, t});
        taken.push_back({s.box.x + (s.box.w - t) / 2, s.box.y, t, s.box.h});
    }
    struct Name { std::string text; SDL_FRect at; int group, way; bool whole; const Shape* of; };
    std::vector<Name> names;
    const auto plain = [](std::string n, std::string& front) { // "Luigi up" is "Luigi" and up
        const auto p = n.rfind(' ');
        std::string last = p == std::string::npos ? n : n.substr(p + 1);
        std::transform(last.begin(), last.end(), last.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        front = p == std::string::npos ? "" : n.substr(0, p);
        return last == "up" || last == "down" || last == "left" || last == "right";
    };
    const bool pair = std::count_if(all.begin(), all.end(), [](const Shape& s) { return s.kind == Shape::Cross; }) > 1;
    const auto called = [&](int i) { return Face::rounds_game(info) && !pair && info.inputs[i].player == 1 ? std::string("Pause") : slot_name(info, slot_of(info, info.inputs[i])); };
    for (auto& s : all) {
        if (s.kind == Shape::Cross || s.kind == Shape::Rocker) { // arrows are on it
            std::string shared, front;
            bool same = true, first = true;
            for (int i : s.input) if (i >= 0) { if (!plain(called(i), front)) same = false; else if (first) shared = front, first = false; else same = same && front == shared; }
            if (same) { if (!shared.empty()) names.push_back({shared, s.box, 3, -1, true, &s}); }
            else for (int w = 0; w < 4; w++) if (s.input[w] >= 0 && !plain(called(s.input[w]), front)) {
                const float t = s.box.w * .33f;
                const SDL_FRect arm = w == 0 ? SDL_FRect{s.box.x + t, s.box.y, t, t} : w == 1 ? SDL_FRect{s.box.x + t, s.box.y + 2 * t, t, t} : w == 2 ? SDL_FRect{s.box.x, s.box.y + t, t, t} : SDL_FRect{s.box.x + 2 * t, s.box.y + t, t, t};
                names.push_back({called(s.input[w]), arm, 4 + w, w, false, &s});
            }
            if (pair) names.push_back({"Player " + std::to_string((info.inputs[s.input[0]].player == 1) + 1), s.box, 9, 0, true, &s});
            continue;
        }
        names.push_back({called(s.input[0]), s.box, s.kind == Shape::Pill ? 0 : s.kind == Shape::Dot ? 1 : 2, -1, true, &s});
    }
    const auto spot = [&](const Name& n, int side, float size) {
        const float w = g.text_width(n.text, size, Weight::SemiBold), h = size;
        const auto& b = n.at;
        const auto c = middle(b);
        float x = c.x - w / 2;
        if (side < 2) x = std::clamp(x, std::min(area.x + gap, c.x), std::max(area.x + area.w - gap - w, c.x - w)); // a little to one side at the edge of the display
        return side == 0 ? SDL_FRect{x, b.y - gap - h, w, h} : side == 1 ? SDL_FRect{x, b.y + b.h + gap, w, h} : side == 2 ? SDL_FRect{b.x - gap - w, c.y - h / 2, w, h} : SDL_FRect{b.x + b.w + gap, c.y - h / 2, w, h};
    };
    const auto free = [&](const SDL_FRect& t) {
        if (t.x < area.x + gap * .5f || t.y < area.y + gap * .3f || t.x + t.w > area.x + area.w - gap * .5f || t.y + t.h > area.y + area.h - gap) return false;
        const SDL_FRect b{t.x - gap * .5f, t.y - gap * .2f, t.w + gap, t.h + gap * .4f};
        return std::none_of(taken.begin(), taken.end(), [&](const SDL_FRect& o) { return SDL_HasRectIntersectionFloat(&b, &o); });
    };
    const auto set = [&](const Name& n, SDL_FRect t, float size) { labels_.push_back({n.text, t.x, t.y, size, -1}); taken.push_back(t); };
    const float large = points(9, 14 * a_.s), all_sizes[] = {large * 1.25f, large, large * .88f, large * .76f};
    for (int group = 0; group < 10; group++) {
        std::vector<Name> now;
        for (auto& n : names) if (n.group == group) now.push_back(n);
        if (now.empty()) continue;
        const bool above = (group == 0 || group == 2) && names_above(info);
        std::vector<int> sides = above ? std::vector<int>{0, 1, 3, 2} : std::vector<int>{1, 0, 3, 2};
        if (now[0].way >= 0) { const int w = now[0].way; sides = w < 2 ? std::vector<int>{w, 3, 2, 1 - w} : std::vector<int>{w, 0, 1}; }
        const std::vector<float> sizes(all_sizes + (group < 2), all_sizes + 4); // those of the thumbs larger, where there is room
        bool all_set = false;
        for (float size : sizes) { // all alike
            for (int side : {sides[0], sides[1]}) {
                std::vector<SDL_FRect> t;
                for (auto& n : now) t.push_back(spot(n, side, size));
                bool ok = std::all_of(t.begin(), t.end(), free);
                for (size_t i = 0; ok && i < t.size(); i++) for (size_t j = 0; j < i; j++) { const SDL_FRect wide{t[i].x - gap, t[i].y, t[i].w + 2 * gap, t[i].h}; ok = ok && !SDL_HasRectIntersectionFloat(&wide, &t[j]); }
                if (!ok) continue;
                for (size_t i = 0; i < t.size(); i++) set(now[i], t[i], size);
                all_set = true;
                break;
            }
            if (all_set) break;
        }
        if (all_set) continue;
        for (auto& n : now) {
            bool ok = false;
            const auto& b = n.at;
            const bool roomy = n.of->kind == Shape::Round && b.w > large * 2.2f; // on the button itself before it gets small
            for (float size : sizes) {
                for (int side : sides) if (const auto t = spot(n, side, size); !ok && free(t)) { set(n, t, size); ok = true; }
                if (ok || roomy) break;
            }
            if (ok || !n.whole || n.of->kind == Shape::Cross || n.of->kind == Shape::Rocker) continue;
            std::vector<std::string> lines{n.text}; // one word below the other
            if (n.of->kind == Shape::Round && g.text_width(n.text, large, Weight::SemiBold) > b.w * .84f) { lines.clear(); std::string word; for (std::istringstream in(n.text); in >> word;) lines.push_back(word); }
            float wide = 1;
            for (auto& l : lines) wide = std::max(wide, g.text_width(l, large, Weight::SemiBold));
            const float size = std::min({large, large * b.w * .84f / wide, b.h * .8f / (1.1f * float(lines.size()))});
            const float y = b.y + (b.h - size * (1.1f * float(lines.size() - 1) + 1)) / 2;
            for (size_t i = 0; i < lines.size(); i++) labels_.push_back({lines[i], b.x + (b.w - g.text_width(lines[i], size, Weight::SemiBold)) / 2, y + size * 1.1f * float(i), size, n.of->input[0]});
        }
    }
    // Below Game A and Game B: for how many
    for (float size : {all_sizes[2], all_sizes[3]}) {
        std::vector<std::pair<Name, SDL_FRect>> two;
        for (auto& n : names) if (n.of->input[0] >= 0 && n.whole) if (const char* t = players_label(info, info.inputs[n.of->input[0]].action)) { Name m = n; m.text = t; const auto at = spot(m, 1, size); two.push_back({m, at}); }
        if (two.empty() || !std::all_of(two.begin(), two.end(), [&](const auto& t) { return free(t.second); })) continue;
        for (auto& t : two) set(t.first, t.second, size);
        break;
    }
}

// Held ones are filled; of a cross or a rocker just the side that is held.
void PlayScreen::draw_shapes(const std::vector<Shape>& all, float mm, float alpha, const std::function<bool(int)>& held) {
    auto& g = *a_.g;
    const auto see = [&](Color c) { c.a = uint8_t(c.a * alpha); return c; };
    const Color rim = see(theme.soft), face = see(theme.raised), ink = see(theme.ink), back = see(theme.back);
    const float line = std::max(1.f, .24f * mm);
    const auto arrow = [&](SDL_FPoint c, int way, float size, Color col) {
        const float dx = way == 2 ? -1.f : way == 3 ? 1.f : 0, dy = way == 0 ? -1.f : way == 1 ? 1.f : 0, w = std::max(1.f, size * .28f);
        const SDL_FPoint tip{c.x + dx * size * .45f, c.y + dy * size * .45f};
        for (float s : {-1.f, 1.f}) g.line(tip.x, tip.y, tip.x - dx * size * .8f + dy * s * size * .8f, tip.y - dy * size * .8f + dx * s * size * .8f, w, col);
        g.round({tip.x - w / 2, tip.y - w / 2, w, w}, w / 2, col);
    };
    for (auto& s : all) {
        const auto& b = s.box;
        if (s.kind == Shape::Cross) {
            const float t = b.w * .34f, r = b.w * .06f, o = (b.w - t) / 2;
            const SDL_FRect a{b.x, b.y + o, b.w, t}, u{b.x + o, b.y, t, b.h};
            const auto in = [&](SDL_FRect q) { return SDL_FRect{q.x + line, q.y + line, q.w - 2 * line, q.h - 2 * line}; };
            g.round(a, r, rim); g.round(u, r, rim);
            g.round(in(a), r - line, face); g.round(in(u), r - line, face);
            for (int w = 0; w < 4; w++) if (s.input[w] >= 0) {
                const SDL_FRect arm = w == 0 ? SDL_FRect{u.x, u.y, t, o + r} : w == 1 ? SDL_FRect{u.x, u.y + b.h - o - r, t, o + r} : w == 2 ? SDL_FRect{a.x, a.y, o + r, t} : SDL_FRect{a.x + b.w - o - r, a.y, o + r, t};
                const bool on = held(s.input[w]);
                if (on) g.round(arm, r, ink);
                arrow({b.x + b.w / 2 + (w == 2 ? -1.f : w == 3 ? 1.f : 0) * b.w * .345f, b.y + b.h / 2 + (w == 0 ? -1.f : w == 1 ? 1.f : 0) * b.h * .345f}, w, b.w * .095f, on ? back : rim);
            }
            continue;
        }
        if (s.kind == Shape::Rocker) {
            const float r = std::min(b.w, b.h) * .22f;
            const bool tall = b.h > b.w;
            g.outline(b, r, line, rim, face);
            for (int w = tall ? 0 : 2; w < (tall ? 2 : 4); w++) {
                const bool on = held(s.input[w]);
                const SDL_FRect half = tall ? SDL_FRect{b.x, b.y + (w == 1 ? b.h / 2 : 0), b.w, b.h / 2} : SDL_FRect{b.x + (w == 3 ? b.w / 2 : 0), b.y, b.w / 2, b.h};
                if (on) { g.round(half, r, ink); if (tall) g.fill({b.x, w == 1 ? half.y : half.y + half.h / 2, b.w, half.h / 2}, ink); else g.fill({w == 3 ? half.x : half.x + half.w / 2, b.y, half.w / 2, b.h}, ink); }
                arrow(tall ? SDL_FPoint{b.x + b.w / 2, b.y + b.h * (w ? .77f : .23f)} : SDL_FPoint{b.x + b.w * (w == 3 ? .77f : .23f), b.y + b.h / 2}, w, std::min(b.w, b.h) * .3f, on ? back : rim);
            }
            if (tall) g.fill({b.x + b.w * .2f, b.y + b.h / 2 - line / 2, b.w * .6f, line}, rim); else g.fill({b.x + b.w / 2 - line / 2, b.y + b.h * .2f, line, b.h * .6f}, rim);
            continue;
        }
        g.outline(b, std::min(b.w, b.h) / 2, line, rim, held(s.input[0]) ? ink : face);
    }
    for (auto& l : labels_) g.text(l.text, l.x, l.y, l.size, l.on >= 0 && held(l.on) ? back : ink, Weight::SemiBold);
}

// The same as the face of the unit, drawn by the app: every button is where it is there.
void PlayScreen::plain_face(const Face& f, const GameView& v, float alpha) {
    const auto& w = f.want();
    a_.g->fill(w.area, theme.back);
    if (f.menu.w > 0) {
        const auto b = f.menu_drawn();
        const float line = std::max(1.f, .34f * w.mm), bar = std::min(b.w * .46f, 3.2f * w.mm), step = std::min(b.h * .2f, 1.15f * w.mm);
        a_.g->outline(b, b.h / 2, line, theme.ink, theme.back);
        for (int i : {-1, 0, 1}) a_.g->round({b.x + (b.w - bar) / 2, b.y + b.h / 2 + i * step - line / 2, bar, line}, line / 2, theme.ink);
    }
    if (f.hits.empty()) return;
    std::vector<Button> at;
    for (auto& b : f.bodies) {
        float size = std::max(b.box.w, b.box.h);
        const auto c = middle(b.box);
        for (auto& s : f.sizes) if (s.input == b.input && (s.at.x < 0 || std::hypot(s.at.x - c.x, s.at.y - c.y) < w.mm)) size = s.w * w.mm;
        at.push_back({b.input, c, size});
    }
    auto all = shapes(at, w.mm);
    // A stick is wider as a button than on the unit: below the picture then, where its foot is
    if (w.sides) for (auto& p : all) if (p.kind == Shape::Rocker) for (auto& b : lcd_places_) if (SDL_HasRectIntersectionFloat(&p.box, &b)) {
        const float y = b.y + b.h + .3f * w.mm;
        if (y - p.box.y < 5 * w.mm && y + p.box.h < w.area.y + w.area.h - .3f * w.mm) p.box.y = y;
    }
    std::vector<SDL_FRect> taken = w.holes;
    taken.insert(taken.end(), w.keep.begin(), w.keep.end());
    if (w.sides) for (auto& b : lcd_places_) taken.push_back(b);
    if (f.menu.w > 0) taken.push_back(f.menu_drawn());
    name_shapes(all, w.area, taken, w.mm);
    draw_shapes(all, w.mm, alpha, [&](int i) { return v.holds(i); });
}

// Without pictures of the unit, or where its face does not fit: `left` and `right` are for the thumbs, `below` for the small ones.
void PlayScreen::touch_buttons(SDL_FRect left, SDL_FRect right, SDL_FRect below, SDL_FRect picture) {
    const auto& info = *game_.info;
    const float dpi = names_dpi(), mm = dpi > 0 ? dpi / 25.4f : 6.3f * a_.s;
    chips_.clear();
    piece_hits_.clear();
    std::vector<Button> at;
    std::vector<std::pair<SDL_FRect, int>> touch;
    const bool two = two_player(info), cross = has_cross(info), rocker = has_rocker(info);
    struct Spot { int input; float x, y; };
    // One thumb's buttons as a cross, or whatever part of it there is
    const auto cluster = [&](SDL_FRect area, std::vector<Spot> spots) {
        if (spots.empty()) return;
        float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (auto& p : spots) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
        const bool one = spots.size() > 1 && (cross || rocker); // in one piece
        const float room = std::min(area.w / (x1 - x0 + 1), area.h / (y1 - y0 + 1)); // for each
        const float pitch = std::min(room, (one ? cross ? 9.f : 13.f : 19.f) * mm);
        for (auto& p : spots) {
            const SDL_FPoint c{area.x + area.w / 2 + (p.x - (x0 + x1) / 2) * pitch, area.y + area.h / 2 + (p.y - (y0 + y1) / 2) * pitch};
            const float size = one ? pitch * (cross ? 3.f : 2.f) * .92f : std::min(pitch * .8f, 13 * mm);
            at.push_back({p.input, c, size});
            touch.push_back({about(c, pitch * .98f, pitch * .98f), p.input});
        }
    };
    const auto player = [&](int who, SDL_FRect l, SDL_FRect r) {
        std::vector<Spot> a, b;
        bool all = false;
        for (int i = 0; i < info.input_count; i++) all |= (!two || info.inputs[i].player == who) && (info.inputs[i].action == Action::Up || info.inputs[i].action == Action::Button1);
        for (int i = 0; i < info.input_count; i++) {
            if (two && info.inputs[i].player != who) continue;
            switch (info.inputs[i].action) {
            case Action::Up: case Action::LUp: a.push_back({i, 0, -1}); break;
            case Action::Down: case Action::LDown: a.push_back({i, 0, 1}); break;
            case Action::Left: case Action::LLeft: a.push_back({i, -1, 0}); break;
            case Action::LRight: a.push_back({i, 1, 0}); break;
            case Action::Right: if (all) a.push_back({i, 1, 0}); else b.push_back({i, 0, 0}); break; // one button for each thumb
            case Action::RUp: b.push_back({i, 0, -1}); break;
            case Action::RDown: b.push_back({i, 0, 1}); break;
            case Action::RLeft: b.push_back({i, -1, 0}); break;
            case Action::RRight: b.push_back({i, 1, 0}); break;
            case Action::Button1: b.push_back({i, 0, 0}); break;
            case Action::Button2: b.push_back({i, 1, 0}); break;
            case Action::Button3: b.push_back({i, 0, 1}); break;
            default: break;
            }
        }
        // Units with a rocker for each hand
        const bool sideways_right = among(" mickdon squish ", info), sideways_left = among(" cgrab ", info);
        if (sideways_right || sideways_left) {
            std::vector<Spot> both;
            both.swap(a);
            for (auto& p : both) (sideways(info.inputs[p.input].action) == sideways_right ? b : a).push_back(p);
        }
        // up and down alone sit next to each other, not with a gap for the middle
        for (auto* c : {&a, &b}) if (std::none_of(c->begin(), c->end(), [](const Spot& p) { return p.y == 0; })) for (auto& p : *c) p.y *= .5f;
        for (auto* c : {&a, &b}) if (std::none_of(c->begin(), c->end(), [](const Spot& p) { return p.x == 0; })) for (auto& p : *c) p.x *= .5f;
        cluster(l, a);
        cluster(r, b);
    };
    if (!two) player(0, left, right);
    else for (int who : {0, 1}) {
        const auto& h = who ? right : left;
        if (h.w > h.h) player(who, {h.x, h.y, h.w * .62f, h.h}, {h.x + h.w * .66f, h.y, h.w * .34f, h.h});
        else player(who, {h.x, h.y, h.w, h.h * .62f}, {h.x, h.y + h.h * .66f, h.w, h.h * .34f});
    }
    std::vector<int> row;
    for (Action act : {Action::GameA, Action::GameB, Action::Time, Action::Alarm, Action::Acl}) for (int i = 0; i < info.input_count; i++) if (info.inputs[i].action == act) row.push_back(i);
    const float w = std::min(15 * mm, below.w / float(std::max<size_t>(1, row.size()))), h = std::min(below.h, 11 * mm);
    float x = below.x + (below.w - w * float(row.size())) / 2;
    for (int i : row) {
        const SDL_FRect b{x + w * .02f, below.y + below.h - h, w * .96f, h};
        at.push_back({i, {b.x + b.w / 2, b.y + h * .32f}, std::min({8.2f * mm, w * .72f, h * .95f})});
        touch.push_back({b, i});
        x += w;
    }
    chips_ = std::move(touch);
    if (measuring_) return;
    const auto all = shapes(at, mm);
    std::vector<SDL_FRect> taken;
    if (pad_menu_on_ >= 0) taken.push_back(pad_menu_);
    if (picture.w > 0) taken.push_back(picture);
    SDL_FRect area = left;
    for (auto& b : {right, below}) SDL_GetRectUnionFloat(&area, &b, &area);
    if (pad_menu_on_ < 0 || !pieces_wanted()) for (auto& u : unit_at_) taken.push_back(u); // between them is the unit
    name_shapes(all, area, taken, mm);
    draw_shapes(all, mm, 1, [&](int i) { return base_->holds(i); });
}

} // namespace ui
