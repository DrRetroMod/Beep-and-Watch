// Buttons to touch that are cut out of the picture of the unit: where the pieces go and how large they are.
#include "app.h"
#include <algorithm>
#include <cmath>

namespace ui {
using gw::Action;
namespace {

// The buttons of some pieces. pitch: how close the closest two are, or how large the only one is, in view units.
struct Group { std::vector<Plate> plates; float w = 0, h = 0, pitch = 1e9f; };

bool holds(const gw::RectF& r, const SDL_FRect& b) {
    const float x = b.x + b.w / 2, y = b.y + b.h / 2;
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

bool minor(const gw::GameInfo& info, int input) { return info.inputs[input].action >= Action::GameA; }

float pitch(const std::vector<HitArea>& all, const gw::RectF& cut, const gw::GameInfo& info, bool small) {
    float r = 1e9f, only = 1e9f;
    for (size_t i = 0; i < all.size(); i++) {
        if (!holds(cut, all[i].box) || minor(info, all[i].input) != small) continue;
        if (!small) only = std::min(only, std::max(all[i].box.w, all[i].box.h));
        for (size_t j = 0; j < i; j++) {
            if (!holds(cut, all[j].box) || minor(info, all[j].input) != small || all[i].input == all[j].input) continue;
            const auto &a = all[i].box, &b = all[j].box;
            const float d = std::hypot(a.x + a.w / 2 - b.x - b.w / 2, a.y + a.h / 2 - b.y - b.h / 2);
            r = std::min(r, d < a.w * .2f ? a.w * .35f : d); // one picture of the whole cross for each direction
        }
    }
    return r < 1e8f ? r : only;
}

}

GameView* PlayScreen::unit_view() const { return shown_device_ ? v_.get() : unit_.get(); }

// Whether the pictures of the unit are needed for the buttons, though it is not shown itself.
bool PlayScreen::pieces_wanted() const {
    if (a_.touch_look == App::TouchLook::Plain || shown_device_) return false;
    return (kind() == 0 && layout().beside == App::Beside::Buttons) || touch_needed(false);
}

// Finds a place for the pieces in `area`. With `sides` it is the whole display, and the game goes between the pieces: `area` becomes
// what is left for it. Empty: they are not there, or would be too small to use.
std::vector<PlayScreen::Piece> PlayScreen::place_pieces(SDL_FRect& area, bool panels, bool strict, bool sides) const {
    const SDL_FRect a = area;
    SDL_FRect rest = a;
    const auto* v = unit_view();
    if (!v) return {};
    const auto& info = *game_.info;
    const auto all = v->places();
    Group thumbs, small;
    for (auto& p : v->plates(panels)) {
        const bool s = p.kind == Cut::Small || p.kind == Cut::Small2;
        auto& g = s ? small : thumbs;
        g.plates.push_back(p);
        g.w += p.cut.w;
        g.h = std::max(g.h, p.cut.h);
        g.pitch = std::min(g.pitch, pitch(all, p.cut, info, s));
        if (!s) small.pitch = std::min(small.pitch, pitch(all, p.cut, info, true)); // what is on the panels counts there
    }
    if (thumbs.plates.empty()) return {};
    const bool pair = thumbs.plates.size() > 1, under = panels && !pair; // under: one panel from below the LCD
    if (sides && (under || !pair)) return {};
    const float dpi = names_dpi(), mm = dpi > 0 ? dpi / 25.4f : 6.3f * a_.s, gap = 2.5f * mm;
    const float want = small.plates.empty() ? 0 : 7.3f * mm / small.pitch;
    const float most = 62 * mm / std::max(thumbs.w / float(thumbs.plates.size()), panels ? thumbs.h * .6f : thumbs.h); // on large displays
    const bool two_small = small.plates.size() > 1;
    const float sw = small.w, sh = small.h, sgaps = two_small ? gap : 0;
    std::vector<Piece> r;
    const auto put = [&](const Plate& p, float x, float y, float k) { r.push_back({p.cut, {std::round(x), std::round(y), std::floor(p.cut.w * k), std::floor(p.cut.h * k)}, p.kind}); };
    const auto put_small = [&](float x, float y, float k, float height) { for (auto& p : small.plates) { put(p, x, y + (height - p.cut.h * k) / 2, k); x += p.cut.w * k + gap; } };
    float k = 0, ks = 0;
    if (sides) {
        const auto &l = thumbs.plates[0].cut, &rr = thumbs.plates[1].cut;
        const float top = std::max(a.y, menu_box().y + menu_box().h + 6 * a_.s) - a.y; // the menu button is above the left piece
        const bool column = small.plates.size() == 1 && std::fabs(small.plates[0].middle - .5f) > .15f;
        const bool on_left = column && small.plates[0].middle < .5f;
        const float need = (panels ? 8.f : 9.f) * mm / thumbs.pitch * std::max(l.w, rr.w); // as wide as it takes to play well
        const float side = std::clamp(need, a_.w * .16f, a_.w * .3f);
        for (const float least : {want, want * .7f}) {
            ks = small.plates.empty() ? 0 : std::min({least, column ? side / sw : (a.w - 2 * side - 2 * gap - sgaps) / sw, a.h * .4f / sh});
            const float above = column ? sh * ks + gap : 0;
            k = std::min({side / std::max(l.w, rr.w), (a.h - top - (on_left ? above : 0)) / l.h, (a.h - (column && !on_left ? above : 0)) / rr.h, most});
            if (thumbs.pitch * k >= 6 * mm) break;
        }
        const float wl = l.w * k, wr = rr.w * k, bottom = a.y + a.h;
        put(thumbs.plates[0], a.x, bottom - l.h * k, k);
        put(thumbs.plates[1], a.x + a.w - wr, bottom - rr.h * k, k);
        const float left = std::max(wl, on_left ? sw * ks : 0) + gap, right = std::max(wr, column && !on_left ? sw * ks : 0) + gap;
        rest = {a.x + left, a.y, a.w - left - right, a.h};
        if (column) put_small(on_left ? a.x : a.x + a.w - sw * ks, on_left ? a.y + top : a.y, ks, sh * ks);
        else if (!small.plates.empty()) {
            put_small(rest.x + (rest.w - sw * ks - sgaps) / 2, bottom - sh * ks, ks, sh * ks);
            rest.h -= sh * ks + gap;
        }
    } else {
        const float room = pair ? a.w - gap : under ? a.w : a.w / 2;
        // The small ones above the thumbs' or, where that leaves more for those, between them
        float ka = std::min({room / thumbs.w, a.h / thumbs.h, most}), kb = 0, sa = 0, sb = 0;
        if (!small.plates.empty()) {
            sa = std::min({want, (a.w - sgaps) / sw, a.h * .42f / sh});
            ka = std::min({room / thumbs.w, (a.h - sh * sa - gap) / thumbs.h, most});
            if (!under) {
                sb = std::min(want, a.h / sh);
                kb = std::min({(a.w - sw * sb - sgaps - 2 * gap) / thumbs.w, room / thumbs.w, a.h / thumbs.h, most});
            }
        }
        const bool between = kb > ka * 1.12f || (sa < want * .8f && sb > sa && thumbs.pitch * kb > 7 * mm);
        k = between ? kb : ka;
        ks = between ? sb : sa;
        const float th = thumbs.h * k;
        // Thumbs rest at the bottom. Whole panels have the strip from below the LCD under them, if there is one.
        const float base = panels ? a.y + ((between || small.plates.empty() ? a.h : a.h - sh * ks - gap) + th) / 2 : a.y + a.h;
        for (size_t i = 0; i < thumbs.plates.size(); i++) {
            const auto& p = thumbs.plates[i];
            const float w = p.cut.w * k, h = p.cut.h * k;
            put(p, under ? a.x + (a.w - w) / 2 : p.middle < .5f ? a.x : a.x + a.w - w, base - h, k);
        }
        if (!small.plates.empty()) {
            const float w = sw * ks + sgaps, mid = small.plates[0].middle;
            const float x = between ? a.x + thumbs.plates[0].cut.w * k + (a.w - thumbs.w * k - w) / 2 : two_small || std::fabs(mid - .5f) < .15f ? a.x + (a.w - w) / 2 : mid < .5f ? a.x : a.x + a.w - w;
            put_small(x, panels ? a.y + a.h - sh * ks : between && sh * ks * 2 > a.h ? a.y + (a.h - sh * ks) / 2 : a.y, ks, sh * ks);
        }
    }
    const float small_k = small.plates.empty() ? k : ks;
    if (k <= 0 || small_k <= 0) return {};
    if (strict && (thumbs.pitch * k < 6 * mm || small.pitch * small_k < 5.4f * mm)) return {};
    area = rest;
    return r;
}

// The pieces in the look that was chosen, or in the next simpler one that fits. Returns whether there are any; otherwise there are plain buttons.
bool PlayScreen::pieces(SDL_FRect& a, bool sides) {
    if (a_.touch_look == App::TouchLook::Plain) return false;
    const bool own_display = kind() == 0 && !unit_below(); // the second display is there for them alone
    const auto place = [&] {
        std::vector<Piece> r;
        if (a_.touch_look == App::TouchLook::Panels) r = place_pieces(a, true, !own_display, sides);
        if (r.empty()) r = place_pieces(a, false, true, sides);
        if (r.empty() && sides) r = place_pieces(a, true, true, true); // one piece alone (Bomb Sweeper)
        return r;
    };
    auto r = place();
    // The menu button is on the display with the window, which the pieces may have when the displays are swapped
    const auto menu = menu_box();
    if (menu_stays() && !sides && (!a_.dual() || a_.swapped(kind())) && std::any_of(r.begin(), r.end(), [&](const Piece& p) { return SDL_HasRectIntersectionFloat(&p.box, &menu); })) {
        const float y = menu.y + menu.h + 6 * a_.s;
        a.h -= y - a.y;
        a.y = y;
        r = place();
    }
    if (r.empty()) return false;
    auto* v = unit_view();
    const auto all = v->places();
    const float dpi = names_dpi(), mm = dpi > 0 ? dpi / 25.4f : 6.3f * a_.s;
    for (auto& p : r) {
        v->draw_plate(*a_.g, p.box, p.cut, std::min(2.2f * mm, std::min(p.box.w, p.box.h) * .09f), theme.back);
        const float k = p.box.w / p.cut.w;
        for (auto& h : all) {
            if (!holds(p.cut, h.box) || std::any_of(piece_hits_.begin(), piece_hits_.end(), [&](const HitArea& o) { return o.input == h.input && !holds({p.box.x, p.box.y, p.box.w, p.box.h}, o.box); })) continue;
            // At least as large as a fingertip; between two the closer one counts
            const float least = (minor(*game_.info, h.input) ? 7 : 9) * mm, w = std::max(h.box.w * k, least), t = std::max(h.box.h * k, least);
            const float x = p.box.x + (h.box.x + h.box.w / 2 - p.cut.x) * k, y = p.box.y + (h.box.y + h.box.h / 2 - p.cut.y) * k;
            piece_hits_.push_back({{x - w / 2, y - t / 2, w, t}, h.input, h.printed});
        }
    }
    return true;
}

// For --key touchtest: presses the middle of every button there is to touch and lets go again. Returns what went wrong.
std::string PlayScreen::touch_test() {
    const auto& info = *game_.info;
    std::string bad;
    const bool window = !a_.dual() || (chips_on_ == 1) == a_.swapped(kind());
    const auto menu = menu_box();
    if (menu_stays() && window) for (auto& h : piece_hits_) if (SDL_HasRectIntersectionFloat(&h.box, &menu)) bad += " [the menu button is on a button]";
    if (menu_stays() && window) for (auto& [b, n] : chips_) if (SDL_HasRectIntersectionFloat(&b, &menu)) bad += " [the menu button is on a button]";
    std::string look = piece_hits_.empty() ? chips_.empty() ? "nothing" : "plain" : "pieces";
    const int id = window ? 1 : 601;
    const float dpi = names_dpi(), mm = dpi > 0 ? dpi / 25.4f : 6.3f * a_.s;
    float play = 1e9f, minor_ = 1e9f;
    for (int i = 0; i < info.input_count; i++) {
        if (info.inputs[i].action == Action::Cheat) continue;
        const std::string name = slot_name(info, slot_of(info, info.inputs[i]));
        std::vector<SDL_FPoint> at;
        for (auto& [b, n] : chips_) if (n == i) at.push_back({b.x + b.w / 2, b.y + b.h / 2});
        int same = 0;
        for (auto& h : piece_hits_) if (h.input == i) {
            SDL_FPoint p{h.box.x + h.box.w / 2, h.box.y + h.box.h / 2};
            for (auto& o : piece_hits_) if (o.input != i) {
                const float d = std::hypot(o.box.x + o.box.w / 2 - p.x, o.box.y + o.box.h / 2 - p.y);
                same += d < h.box.w * .2f;
                auto& m = minor(info, i) || minor(info, o.input) ? minor_ : play;
                m = std::min(m, d < h.box.w * .2f ? h.box.w * .35f : d);
            }
            if (same) switch (info.inputs[i].action) { // a cross in one picture: its arms
                case Action::Up: p.y -= h.box.h * .35f; break;
                case Action::Down: p.y += h.box.h * .35f; break;
                case Action::Left: p.x -= h.box.w * .35f; break;
                case Action::Right: p.x += h.box.w * .35f; break;
                default: break;
            }
            at.push_back(p);
        }
        if (at.empty()) { bad += " [" + name + " missing]"; continue; }
        for (auto& p : at) {
            pointer(id, p.x, p.y, true);
            std::string got;
            for (auto& [n, who] : held_) if (!who.empty()) got += (got.empty() ? "" : "+") + std::to_string(n);
            if (got != std::to_string(i)) bad += " [" + name + " pressed " + got + "]";
            pointer(id, 0, 0, false);
        }
    }
    char t[96];
    std::snprintf(t, sizeof t, "%s, closest %.1f mm to play, %.1f mm small", look.c_str(), play > 1e8f ? 99.f : play / mm, minor_ > 1e8f ? 99.f : minor_ / mm);
    return t + (bad.empty() ? std::string(" ok") : " PROBLEM" + bad);
}

} // namespace ui
