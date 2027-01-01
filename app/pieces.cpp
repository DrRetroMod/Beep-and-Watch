// The buttons to touch: like those of the unit, from its picture, or drawn by the app in the same places.
#include "app.h"
#include <algorithm>
#include <cmath>

namespace ui {
using gw::Action;

static bool minor(const gw::GameInfo& info, int input) { return info.inputs[input].action >= Action::GameA; }

GameView* PlayScreen::unit_view() const { return layout().device ? v_ : unit_; }

// Whether the pictures of the unit are needed for the buttons, though it is not shown itself.
bool PlayScreen::pieces_wanted() const {
    if (layout().device) return false;
    return controller_display() || touch_needed(false) || kind() == 1;
}

// The display, or part of it, as the face of the unit. False: these pictures do not have what it takes, or the look is another one.
bool PlayScreen::face(SDL_FRect area, bool buttons, bool sides, const std::vector<SDL_FRect>& holes, const std::vector<SDL_FRect>& keep) {
    auto* v = unit_view();
    if (!v || !v->unit_box()) return false;
    const bool plain = shown_.style == App::TouchLook::Plain;
    const float dpi = names_dpi();
    Face::Want w;
    w.area = {std::round(area.x), std::round(area.y), std::floor(area.w), std::floor(area.h)};
    w.mm = dpi > 0 ? dpi / 25.4f : 6.3f * a_.s;
    w.buttons = buttons;
    w.sides = sides;
    w.menu = menu_among();
    w.holes = holes;
    w.keep = keep;
    w.two = two_ > 1;
    w.hinge = split() && holes.size() == 1 && keep.empty();
    std::string key = std::to_string(w.mm) + std::to_string(buttons) + std::to_string(sides) + std::to_string(layout().device) + std::to_string(w.two) + std::to_string(w.hinge) + (w.menu ? "" : "n");
    const auto add = [&](const SDL_FRect& b) { for (float f : {b.x, b.y, b.w, b.h}) key += " " + std::to_string(int(std::lround(f))); };
    add(w.area);
    for (auto& h : holes) add(h);
    key += "k";
    for (auto& k : keep) add(k);
    const bool between = sides && !layout().device; // the LCDs go into it: where, depends on what it leaves
    Lcds shape;
    if (between) shape = lcds_shape();
    if (const bool alone = game_.info->screen_count == 1; between && (!alone || (kind() == 2 && w.area.w > w.area.h && !w.two))) {
        w.between = alone ? Face::Between::Alone : shape.across ? Face::Between::Row : Face::Between::Stacked;
        w.lcds = [shape](SDL_FRect in) { return shape.in(in); };
        if (kind() >= 2 && !a_.dual()) w.cuts = a_.cuts;
        if (alone) w.size = sideways_size(layout());
        if (w.size) key += "size" + std::to_string(w.size);
        key += alone ? "alone" : shape.across ? "row" : "stack";
        for (auto& c : w.cuts) add(c);
    }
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
        const Color c = plain ? theme.back : unit_colour(sides);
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
    pad_menu_on_ = !w.menu ? -1 : kind() < 2 ? 1 : 0;
    pad_menu_ = face_->menu;
    lcd_places_.clear();
    if (sides) lcd_places_ = lcds(face_rest_);
    if (plain) {
        plain_face(*face_, *v, fade_);
    } else face_->draw(*a_.g, *v, true, fade_);
    return true;
}

// Large or small, for the games that have both sizes on a display held sideways; 0: the others.
int PlayScreen::sideways_size(const App::Layout& l) const {
    if (!Face::two_sizes(*game_.info)) return 0;
    if (l.size) return l.size;
    int most = 0;
    for (int i = 0; i < game_.info->input_count; i++) most += game_.info->inputs[i].action < Action::GameA;
    return most > 3 ? 2 : 1;
}

// The app's own button, where the face of the unit has it.
void PlayScreen::corner_menu(SDL_FRect all, bool draw) {
    if (!menu_among()) { pad_menu_on_ = -1; pad_menu_ = {}; return; }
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
    plain();
}

std::string PlayScreen::spots() const { return face_ && !piece_hits_.empty() ? face_->spots() + " FAMILY: " + face_->family() + "; LEFT OUT: " + face_->left_out() : ""; }

// For --key bodies: every button as it is seen and as it is touched, in mm from the top left.
std::string PlayScreen::bodies() const {
    if (piece_hits_.empty() || !face_) return "none";
    const float mm = face_->want().mm;
    std::string r = face_->family();
    char t[160];
    for (auto& b : face_->bodies) { std::snprintf(t, sizeof t, "; %d %s %d%s %.1f %.1f %.1f %.1f", b.input, slot_name(*game_.info, slot_of(*game_.info, game_.info->inputs[b.input])).c_str(), int(game_.info->inputs[b.input].action), b.cross ? "x" : "", b.box.x / mm, b.box.y / mm, b.box.w / mm, b.box.h / mm); r += t; }
    if (auto* v = unit_view()) for (auto& h : v->places()) if (h.shade.w > 0) { // the area to touch is around the button
        const float dx = h.box.x + h.box.w / 2 - h.shade.x - h.shade.w / 2, dy = h.box.y + h.box.h / 2 - h.shade.y - h.shade.h / 2;
        if (std::max(std::abs(dx), std::abs(dy)) > .2f * std::max(h.shade.w, h.shade.h)) { std::snprintf(t, sizeof t, " OFF %d %.3f %.3f", h.input, dx / h.shade.w, dy / h.shade.h); r += t; }
    }
    r += " HITS";
    for (auto& h : piece_hits_) { std::snprintf(t, sizeof t, "; %d %.2f %.2f %.2f %.2f", h.input, h.box.x, h.box.y, h.box.w, h.box.h); r += t; }
    std::snprintf(t, sizeof t, " MENU %d %.2f %.2f %.2f %.2f LCD", pad_menu_on_, pad_menu_.x, pad_menu_.y, pad_menu_.w, pad_menu_.h);
    r += t;
    for (auto& [i, b] : lcd_at_) { std::snprintf(t, sizeof t, "; %d %.2f %.2f %.2f %.2f", i, b.x, b.y, b.w, b.h); r += t; }
    r += " DRAWN" + face_->drawn();
    r += " SEEN"; // without what is under the frames
    for (auto& b : lcd_places_) { std::snprintf(t, sizeof t, "; %.2f %.2f %.2f %.2f", b.x, b.y, b.w, b.h); r += t; }
    return r;
}

std::string PlayScreen::sizes() const {
    std::string r;
    if (piece_hits_.empty() || !face_ || face_->sizes.empty()) return "no device controller";
    for (auto& s : face_->sizes) { char t[80]; std::snprintf(t, sizeof t, "%s%s %.1f", r.empty() ? "" : ", ", slot_name(*game_.info, slot_of(*game_.info, game_.info->inputs[s.input])).c_str(), s.w); r += t; }
    if (!face_->has_name) r += ", NAME MISSING";
    return r;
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
        if (shown_.style == App::TouchLook::Plain) plain_face(*face_, *v, 1); else face_->draw(*a_.g, *v);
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
    const auto spot = std::find_if(menu_spots_.begin(), menu_spots_.end(), [&](const auto& m) { return m.first == menu_display(); });
    if (a_.handheld() || pad_menu_on_ >= 0) { // it opens the menu, and no button is on it
        const bool among = pad_menu_on_ >= 0;
        if (!among && spot == menu_spots_.end()) return "PROBLEM [no menu button]";
        const auto menu = among ? pad_menu_ : spot->second;
        const int on = among ? pad_menu_on_ : menu_display();
        const auto meets = [&](const SDL_FRect& b) { return SDL_HasRectIntersectionFloat(&b, &menu); };
        if (on == chips_on_) { for (auto& h : piece_hits_) if (meets(h.box)) bad += " [the menu button is on a button]"; for (auto& [b, n] : chips_) if (meets(b)) bad += " [the menu button is on a button]"; }
        if (on == unit_on_) for (auto& h : (unit_ && unit_below() ? *unit_ : *v_).hits()) if (meets(h.box)) bad += " [the menu button is on a button of the unit]";
        if (!among && (menu.w < 48 * a_.s - 1 || menu.h < 48 * a_.s - 1) && !a_.dual()) bad += " [the menu button is too small]";
        pointer(!a_.dual() || (on == 1) == swapped() ? 1 : 601, menu.x + menu.w / 2, menu.y + menu.h / 2, true);
        if (!menu_.open) bad += " [the menu button does nothing]";
        menu_.open = false;
        release_all();
    }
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
