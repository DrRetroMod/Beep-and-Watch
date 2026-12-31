// The page "Screen layout": everything about where the picture goes, for one game and, in the library, for all of a kind.
#include "app.h"
#include <algorithm>
#include <cmath>

namespace ui {

using B = App::Beside;
using P = App::Place;

// Two screens above each other on two displays have places to go to; everything else is one picture.
static bool folds(const Screens& p) { return p.kind == 1; }

// What the game's own display can show, in the order of the menu and of the button for the next layout. What the rows
// below say is kept, also while it does not apply.
std::vector<App::Layout> game_layouts(const Screens& p) {
    std::vector<App::Layout> r;
    const auto add = [&](bool device, bool around, P place) { auto l = p.now; l.device = device; l.around = around; l.place = place; r.push_back(l); };
    if (folds(p)) { for (P x : {P::Stacked, P::Side, P::Split}) for (bool around : {false, true}) add(false, around, x); add(true, p.now.around, P::Split); return r; }
    if (!p.framed) { add(false, p.now.around, P::Split); add(true, p.now.around, P::Split); return r; } // between buttons to touch
    add(false, false, P::Split); add(false, true, P::Split); add(true, false, P::Split);
    return r;
}

std::string game_name(const Screens& p, const App::Layout& l) {
    if (l.device) return "Whole device";
    if (!folds(p)) return l.around && p.framed ? "Full screen with device" : "Full screen";
    const std::string with = l.around ? ", with device" : "";
    if (l.place == P::Split) return "One on each screen" + with;
    return std::string(l.place == P::Side ? "Side by side " : "Both ") + (p.swapped ? "at the bottom" : "on top") + with;
}

static const char* beside_name(B b) { return b == B::Buttons ? "Touch buttons" : b == B::Device ? "Whole device" : "Nothing"; }

// The other display does not show the device a second time; the choice comes back when the first shows the screen again.
App::Layout shown_layout(App::Layout l) {
    if (l.device && l.beside == B::Device) l.beside = B::Buttons;
    return l;
}

void next_game_layout(Screens& p, int way) {
    const auto all = game_layouts(p);
    const std::string now = game_name(p, p.now);
    const int n = int(all.size());
    for (int i = 0; i < n; i++) if (game_name(p, all[size_t(i)]) == now) { p.now = all[size_t((i + n + way) % n)]; return; }
}

void screens_rows(App& a, std::vector<Row>& r, const Screens& p, const std::function<void()>& swap) {
    const auto l = shown_layout(p.now);
    const Icon upper = Icon::Upper, lower = Icon::Lower;
    const Row game{p.kind >= 2 ? Icon::OneScreen : folds(p) ? Icon::TwoScreens : p.swapped ? lower : upper, p.kind >= 2 ? "Screen" : folds(p) ? "Game screens" : p.swapped ? "Bottom screen" : "Top screen", game_name(p, l), [p](int way) { auto q = p; next_game_layout(q, way); p.set(q.now); }, Row::Turn, "", {}};
    if (p.kind == 0) { // called by where they really are
        const Row other{p.swapped ? upper : lower, p.swapped ? "Top screen" : "Bottom screen", beside_name(l.beside), [p, l](int way) {
            std::vector<B> to{B::Buttons, B::Device, B::Nothing};
            if (l.device) to.erase(to.begin() + 1);
            const int n = int(to.size()), i = int(std::find(to.begin(), to.end(), l.beside) - to.begin());
            auto next = p.now;
            next.beside = to[size_t((i + n + way) % n)];
            p.set(next);
        }, Row::Turn, "", {}};
        if (p.swapped) { r.push_back(other); r.push_back(game); } else { r.push_back(game); r.push_back(other); }
    } else r.push_back(game);
    if (folds(p) && l.place == P::Split) {
        r.push_back({Icon::Match, "Game size", l.fill ? "As large as possible" : "Same on both screens", [p](int) { auto next = p.now; next.fill = !next.fill; p.set(next); }, Row::Turn, "", {}});
        if (!l.fill) r.push_back({Icon::Match, "Bottom screen size", std::to_string(int(std::lround(a.match * 100))) + "%", [&a](int way) { a.match = std::clamp(std::round(a.match * 100 + way) / 100, .7f, 1.4f); a.second_dirty = true; a.redraw(); }, Row::Steps, "", {}});
    }
    r.push_back({Icon::Around, "Background colour", a.black ? "Black" : "Same as menus", [&a](int) { a.black = !a.black; a.second_dirty = true; a.redraw(); }, Row::Turn, "", {}});
    r.push_back(unlit_row(a));
    if (a.dual()) r.push_back({Icon::Swap, "Swap screens", p.swapped ? "On" : "Off", [swap](int) { swap(); }, Row::Turn, "", {}});
    if (a.second.w > 0) { auto both = displays_row(a); both.group.clear(); r.push_back(both); }
}

// The displays as they are, above each other, and what is on them.
void screens_drawing(App& a, const Screens& p, SDL_FRect area) {
    auto& g = *a.g;
    const auto l = shown_layout(p.now);
    const Color back = a.black ? Color{0, 0, 0} : theme.back, line = a.black ? Color{120, 124, 114} : theme.soft;
    constexpr Color lcd{204, 210, 188}, body{150, 62, 54}, knob{58, 40, 38}, edge{40, 44, 38};
    const float t = std::max(1.f, a.s);
    const bool two = p.kind < 2;
    // their size in the hand where that is known, and otherwise their shape
    float w[2] = {a.window_w, float(a.second.w)}, h[2] = {a.window_h, float(a.second.h)};
    if (two && a.second.main_dpi > 0 && a.second.dpi > 0) { w[0] /= a.second.main_dpi; h[0] /= a.second.main_dpi; w[1] /= a.second.dpi; h[1] /= a.second.dpi; }
    else if (two) { w[1] *= h[0] / h[1] * .9f; h[1] = h[0] * .9f; }
    const float gap = two ? 4 * a.s : 0, k = std::min((area.h - gap) / (h[0] + (two ? h[1] : 0)), area.w / std::max(w[0], two ? w[1] : 0.f));
    SDL_FRect d[2];
    float y = area.y + (area.h - gap - (h[0] + (two ? h[1] : 0)) * k) / 2;
    for (int i = 0; i < (two ? 2 : 1); i++) {
        d[i] = {std::round(area.x + (area.w - w[i] * k) / 2), std::round(y), std::round(w[i] * k), std::round(h[i] * k)};
        y += d[i].h + gap;
        g.round({d[i].x - t, d[i].y - t, d[i].w + 2 * t, d[i].h + 2 * t}, 3 * a.s, line);
        g.fill(d[i], back);
    }
    const auto fit = [](SDL_FRect b, float shape, float part, float down = .5f) { // shape: width by height
        const float w = std::min(b.w * part, b.h * part * shape), h = w / shape;
        return SDL_FRect{b.x + (b.w - w) / 2, b.y + (b.h - h) * down, w, h};
    };
    const auto screen = [&](SDL_FRect b) { g.fill({b.x - t, b.y - t, b.w + 2 * t, b.h + 2 * t}, edge); g.fill(b, lcd); };
    const auto knobs = [&](SDL_FRect b, SDL_FRect in) { // on the body, beside its screen
        const float r = std::min(b.h * .11f, (in.x - b.x) * .3f);
        for (float x : {(b.x + in.x) / 2, (in.x + in.w + b.x + b.w) / 2}) g.round({x - r, b.y + b.h * .68f - r, 2 * r, 2 * r}, r, knob);
    };
    const int both = p.lcds > 1 ? 2 : 1;
    const bool stacked = folds(p) || (both > 1 && p.kind == 3);
    const auto unit = [&](SDL_FRect b, float part) {
        const auto u = fit(b, stacked ? 1.15f : both > 1 ? 2.2f : 1.7f, part);
        g.round(u, 3 * a.s, body);
        SDL_FRect in{};
        for (int i = 0; i < both; i++) screen(in = stacked ? fit({u.x, u.y + i * u.h / 2, u.w, u.h / 2}, 1.5f, .74f) : both > 1 ? fit({u.x + u.w * (.17f + i * .33f), u.y, u.w * .33f, u.h}, 1.3f, .9f) : fit(u, 1.5f, .6f));
        if (stacked) g.fill({u.x, u.y + u.h / 2 - t / 2, u.w, t}, knob);
        knobs(stacked ? SDL_FRect{u.x, u.y + u.h / 2, u.w, u.h / 2} : u, both > 1 && !stacked ? SDL_FRect{u.x + u.w * .17f, u.y, u.w * .66f, u.h} : in);
    };
    if (folds(p) && l.place == P::Split) {
        const float shape = l.device ? 2.1f : 1.5f, same = std::min({d[0].w, d[1].w, d[0].h * shape, d[1].h * shape * .8f});
        for (int i : {0, 1}) {
            const float width = l.fill ? std::min(d[i].w, d[i].h * shape * (i ? .8f : 1)) : same, height = width / shape;
            const SDL_FRect b{d[i].x + (d[i].w - width) / 2, i ? d[i].y : d[i].y + d[i].h - height, width, height};
            if (!l.device) {
                if (l.around) { // the upper half of the unit as far as it goes, and the lower display in the same colour
                    const float x = std::max(d[i].x, b.x - b.w * .3f), y = i ? d[i].y : std::max(d[i].y, b.y - b.h * .35f);
                    g.fill(i ? d[i] : SDL_FRect{x, y, std::min(d[i].w, b.w * 1.6f), d[i].y + d[i].h - y}, body);
                }
                screen({b.x + t, b.y + (i ? 0 : t), b.w - 2 * t, b.h - t}); continue; }
            g.fill(b, body);
            const auto in = fit(b, 1.5f, .74f);
            screen(in);
            if (i) knobs(b, in);
        }
        return;
    }
    const int on = two && p.swapped ? 1 : 0;
    const auto& game = d[on];
    if (l.device) unit(game, .94f);
    else if (both > 1) {
        if (l.around && p.framed) g.fill(game, body);
        const bool across = !stacked || (folds(p) && l.place == P::Side);
        for (int i = 0; i < 2; i++) screen(across ? fit({game.x + i * game.w / 2, game.y, game.w / 2, game.h}, 1.5f, .94f) : fit({game.x, game.y + i * game.h / 2, game.w, game.h / 2}, 1.5f, .92f));
    } else {
        const auto in = fit(game, 1.5f, l.around && p.framed ? .9f : .96f);
        if (l.around && p.framed) { g.fill(game, body); knobs(game, in); }
        screen(in);
    }
    if (!two) return;
    const auto& other = d[1 - on];
    const B beside = folds(p) ? B::Buttons : l.beside;
    if (beside == B::Device) unit(other, .94f);
    if (beside == B::Buttons) { // the face of the unit with its buttons, as large as the display
        g.fill(other, body);
        const float r = other.h * .17f, cy = other.y + other.h * .56f, left = other.x + other.w * .27f, right = other.x + other.w * .73f;
        g.fill({left - r, cy - r / 3, 2 * r, r * 2 / 3}, knob);
        g.fill({left - r / 3, cy - r, r * 2 / 3, 2 * r}, knob);
        g.round({right - r, cy - r, 2 * r, 2 * r}, r, knob);
    }
}

} // namespace ui
