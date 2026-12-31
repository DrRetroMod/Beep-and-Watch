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

GameView* PlayScreen::unit_view() const { return layout().device ? v_ : unit_; }

// Whether the pictures of the unit are needed for the buttons, though it is not shown itself.
bool PlayScreen::pieces_wanted() const {
    if (shown_.style == App::TouchLook::Plain || layout().device) return false;
    return controller_display() || touch_needed(false) || (kind() == 1 && shown_.style == App::TouchLook::Unit);
}

// The display, or part of it, as the face of the unit. False: these pictures do not have what it takes, or the look is another one.
bool PlayScreen::face(SDL_FRect area, bool buttons, bool sides, const std::vector<SDL_FRect>& holes, const std::vector<SDL_FRect>& keep) {
    auto* v = unit_view();
    if (shown_.style != App::TouchLook::Unit || !v || !v->unit_box()) return false;
    const float dpi = names_dpi();
    Face::Want w;
    w.area = {std::round(area.x), std::round(area.y), std::floor(area.w), std::floor(area.h)};
    w.mm = dpi > 0 ? dpi / 25.4f : 6.3f * a_.s;
    w.buttons = buttons;
    w.sides = sides;
    w.holes = holes;
    w.keep = keep;
    w.two = two_ > 1;
    w.hinge = split() && holes.size() == 1 && keep.empty();
    std::string key = std::to_string(w.mm) + std::to_string(buttons) + std::to_string(sides) + std::to_string(layout().device) + std::to_string(w.two) + std::to_string(w.hinge);
    const auto add = [&](const SDL_FRect& b) { for (float f : {b.x, b.y, b.w, b.h}) key += " " + std::to_string(int(std::lround(f))); };
    add(w.area);
    for (auto& h : holes) add(h);
    key += "k";
    for (auto& k : keep) add(k);
    const bool between = sides && !layout().device; // the LCDs go into it: where, depends on what it leaves
    Lcds shape;
    if (between) shape = lcds_shape();
    const auto m = made(w, key, between ? &shape : nullptr);
    if (m && !m->ok) return false;
    chips_.clear();
    if (!m && probing_) { missing_++; missing_between_ += sides; face_rest_ = area; return true; }
    if (m) { face_ = m->face; face_rest_ = m->rest; }
    else if (face_) { // the one before stays until this one is ready, if it has the same place
        const auto& f = face_->want();
        if (f.area.x != w.area.x || f.area.y != w.area.y || f.area.w != w.area.w || f.area.h != w.area.h || f.buttons != buttons || f.sides != sides) face_.reset();
    }
    if (!face_ || fade_ < 1) {
        const Color c = unit_colour();
        a_.g->fill(w.area, c);
        if (!probing_) printed(c, [&] { corner_menu(area, true); });
        if (!face_) { // still being made: what can be used already is the way into the menu
            piece_hits_.clear();
            fade_ = 0;
            face_rest_ = area;
            return true;
        }
    }
    piece_hits_ = face_->hits;
    pad_menu_on_ = (kind() < 2) ? 1 : 0;
    pad_menu_ = face_->menu;
    face_->draw(*a_.g, *v, true, fade_);
    return true;
}

// The app's own button, where the face of the unit has it.
void PlayScreen::corner_menu(SDL_FRect all, bool draw) {
    const float dpi = names_dpi(), mm = dpi > 0 ? dpi / 25.4f : 6.3f * a_.s, line = std::max(1.f, .34f * mm);
    const SDL_FRect b{std::round(all.x + 2 * mm), std::round(all.y + 2 * mm), 8.6f * mm, 5.8f * mm};
    pad_menu_on_ = (kind() < 2) ? 1 : 0;
    pad_menu_ = {b.x - 1.7f * mm, b.y - 1.7f * mm, b.w + 3.4f * mm, b.h + 3.4f * mm};
    if (!draw) return;
    a_.g->outline(b, b.h / 2, line, theme.ink, theme.back);
    for (int i : {-1, 0, 1}) a_.g->round({b.x + b.w / 2 - 1.6f * mm, b.y + b.h / 2 + i * 1.15f * mm - line / 2, 3.2f * mm, line}, line / 2, theme.ink);
}

void PlayScreen::controller(SDL_FRect all, SDL_FRect area) {
    chips_on_ = (kind() < 2) ? 1 : 0;
    if (face(all, true, false, {})) return;
    chips_.clear();
    piece_hits_.clear();
    corner_menu(all, false);
    const auto plain = [&] {
        chips_.clear();
        const float row = std::min(52 * a_.s, area.h * .3f), gap = 20 * a_.s, w = (area.w - gap) / 2;
        touch_buttons({area.x, area.y, w, area.h - row}, {area.x + w + gap, area.y, w, area.h - row}, {area.x, area.y + area.h - row, area.w, row});
    };
    const SDL_FRect whole = area;
    measuring_ = true;
    plain();
    if (std::any_of(chips_.begin(), chips_.end(), [&](const auto& c) { return SDL_HasRectIntersectionFloat(&c.first, &pad_menu_); })) { const float y = pad_menu_.y + pad_menu_.h; area.h -= y - area.y; area.y = y; plain(); }
    measuring_ = false;
    std::vector<SDL_FRect> keep;
    for (auto& c : chips_) keep.push_back(c.first);
    chips_.clear();
    const bool on_face = face(all, false, false, {}, keep); // at least the colour of the unit, and its name
    if (!on_face) corner_menu(all, true);
    if (pieces_wanted() && !unit_) return; // their pictures are on the way
    if (auto a = whole; !on_face && pieces(a, false)) return;
    plain();
}

std::string PlayScreen::spots() const { return face_ && !piece_hits_.empty() ? face_->spots() + " FAMILY: " + face_->family() + "; LEFT OUT: " + face_->left_out() : ""; }

std::string PlayScreen::sizes() const {
    std::string r;
    if (piece_hits_.empty() || !face_ || face_->sizes.empty()) return "no device controller";
    for (auto& s : face_->sizes) { char t[80]; std::snprintf(t, sizeof t, "%s%s %.1f", r.empty() ? "" : ", ", slot_name(*game_.info, slot_of(*game_.info, game_.info->inputs[s.input])).c_str(), s.w); r += t; }
    if (!face_->has_name) r += ", NAME MISSING";
    return r;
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
        const float top = std::max(a.y, pad_menu_.y + pad_menu_.h) - a.y; // the menu button is above the left piece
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
    if (shown_.style == App::TouchLook::Plain) return false;
    const bool own_display = kind() < 2 && !split() && !unit_below(); // the second display is there for them alone
    const auto place = [&] {
        std::vector<Piece> r;
        if (shown_.style == App::TouchLook::Panels) r = place_pieces(a, true, !own_display, sides);
        if (r.empty()) r = place_pieces(a, false, true, sides);
        if (r.empty() && sides) r = place_pieces(a, true, true, true); // one piece alone (Bomb Sweeper)
        return r;
    };
    auto r = place();
    const float dpi = names_dpi(), mm = dpi > 0 ? dpi / 25.4f : 6.3f * a_.s, near = 1.5f * mm; // a small button takes the finger a little outside its picture
    const SDL_FRect menu{pad_menu_.x, pad_menu_.y, pad_menu_.w + near, pad_menu_.h + near};
    if (!sides && std::any_of(r.begin(), r.end(), [&](const Piece& p) { return SDL_HasRectIntersectionFloat(&p.box, &menu); })) {
        const float y = menu.y + menu.h;
        a.h -= y - a.y;
        a.y = y;
        r = place();
    }
    if (r.empty()) return false;
    auto* v = unit_view();
    const auto all = v->places();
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

// For --key heldtest: compares the controller with and without each button held. Only the button itself may change.
std::string PlayScreen::held_test() {
    auto* v = unit_view();
    if (!v || !face_ || face_->sizes.empty()) return "no device controller";
    const auto& info = *game_.info;
    const float dpi = names_dpi(), mm = dpi > 0 ? dpi / 25.4f : 6.3f * a_.s;
    int W = 0, H = 0;
    for (auto& h : face_->hits) { W = std::max(W, int(h.box.x + h.box.w * 2)); H = std::max(H, int(h.box.y + h.box.h * 2)); }
    const auto picture = [&](int input) {
        std::vector<uint8_t> out;
        gw::Snapshot s;
        if (input >= 0) s.held[info.inputs[input].port] = uint8_t(info.inputs[input].mask);
        base_->pretend(s);
        Texture target(SDL_CreateTexture(a_.r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, W, H));
        SDL_Texture* before = SDL_GetRenderTarget(a_.r);
        SDL_SetRenderTarget(a_.r, target.get());
        face_->draw(*a_.g, *v);
        SDL_Surface* raw = SDL_RenderReadPixels(a_.r, nullptr);
        SDL_SetRenderTarget(a_.r, before);
        SDL_Surface* px = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
        SDL_DestroySurface(raw);
        if (px) for (int y = 0; y < H; y++) out.insert(out.end(), static_cast<const uint8_t*>(px->pixels) + y * px->pitch, static_cast<const uint8_t*>(px->pixels) + y * px->pitch + W * 4);
        SDL_DestroySurface(px);
        return out;
    };
    std::string bad;
    const auto up = picture(-1);
    int tried = 0;
    for (auto& h : face_->hits) {
        const auto down = picture(h.input);
        if (up.empty() || down.size() != up.size()) return "PROBLEM: no pictures";
        float size = std::max(5.f, std::min(h.box.w, h.box.h) / mm); // Alarm is a button like Game A on some units
        for (auto& s : face_->sizes) if (s.input == h.input) size = s.w;
        float x = h.box.x + h.box.w / 2, y = h.box.y + h.box.h / 2;
        for (auto& s : face_->sizes) if (s.input == h.input && s.at.x >= 0) { x = s.at.x; y = s.at.y; }
        int in = 0, out = 0;
        float far = 0;
        for (int b = 0; b < H; b++) for (int a = 0; a < W; a++) {
            const size_t i = (size_t(b) * W + a) * 4;
            if (std::max({std::abs(up[i] - down[i]), std::abs(up[i + 1] - down[i + 1]), std::abs(up[i + 2] - down[i + 2])}) < 9) continue;
            const float d = std::hypot(a - x, b - y) / mm;
            far = std::max(far, d);
            (d > std::max(size * .5f + 2.6f, size * .87f) ? out : in)++; // the ring and its shadow
        }
        tried++;
        char t[120];
        if (out > 0 || in < 20) { std::snprintf(t, sizeof t, " [%s: %d inside, %d outside, up to %.1f mm from its middle, %.1f mm large]", slot_name(info, slot_of(info, info.inputs[h.input])).c_str(), in, out, far, size); bad += t; }
    }
    return std::to_string(tried) + " buttons" + (bad.empty() ? " ok" : " PROBLEM" + bad);
}

// For --key touchtest: presses the middle of every button there is to touch and lets go again. Returns what went wrong.
std::string PlayScreen::touch_test() {
    const auto& info = *game_.info;
    std::string bad;
    const bool window = !(kind() < 2) || (chips_on_ == 1) == swapped();
    const auto menu = pad_menu_on_ >= 0 ? pad_menu_ : menu_box();
    if (pad_menu_on_ >= 0) { // it opens the menu, and no button is on it
        for (auto& h : piece_hits_) if (SDL_HasRectIntersectionFloat(&h.box, &menu)) bad += " [the menu button is on a button]";
        for (auto& [b, n] : chips_) if (SDL_HasRectIntersectionFloat(&b, &menu)) bad += " [the menu button is on a button]";
        pointer(window ? 1 : 601, menu.x + menu.w / 2, menu.y + menu.h / 2, true);
        if (!menu_.open) bad += " [the menu button does nothing]";
        menu_.open = false;
        release_all();
    } else if (menu_stays() && window) for (auto& h : piece_hits_) if (SDL_HasRectIntersectionFloat(&h.box, &menu)) bad += " [the menu button is on a button]";
    if (menu_stays() && window && pad_menu_on_ < 0) for (auto& [b, n] : chips_) if (SDL_HasRectIntersectionFloat(&b, &menu)) bad += " [the menu button is on a button]";
    std::string look = piece_hits_.empty() ? chips_.empty() ? "nothing" : "plain" : face_ && !face_->sizes.empty() ? "face" : "pieces";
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
        if (at.empty() && look == "face" && Face::rounds_game(info) && two_ < 2 && info.inputs[i].player == 1) continue; // one player: controller 2 can only pause
        if (at.empty() && look == "face" && split() && (info.inputs[i].action == Action::Alarm || info.inputs[i].action == Action::Acl)) continue; // left out there: they are in the menu
        if (at.empty()) { bad += " [" + name + " missing]"; continue; }
        for (auto& p : at) {
            pointer(id, p.x, p.y, true, true);
            if (info.inputs[i].action == Action::Acl) { // asks, and is not pressed
                if (!a_.panel || !a_.panel->erases || !touches_.empty() || !held_.empty()) bad += " [" + name + " does not ask]";
                a_.panel.reset();
                pointer(id, 0, 0, false);
                pointer(id, p.x, p.y, true); // a finger that only slides over it
                if (a_.panel) { bad += " [" + name + " asks when a finger slides over it]"; a_.panel.reset(); }
                pointer(id, 0, 0, false);
                continue;
            }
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
