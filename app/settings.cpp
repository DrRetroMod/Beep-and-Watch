// What the menu of a game and the settings of the library have in common: the box with rows, the rows for everything that is
// not about one game, the layouts by name, and the screen for changing the controls. Below that, the library's settings.
#include "app.h"
#include <algorithm>
#include <cmath>

namespace ui {

// --- layouts -----------------------------------------------------------------

// The first part is the game's own screen, the second what the other one shows.
std::string layout_name(int kind, bool two, const App::Layout& l) {
    const std::string what = l.device ? "Whole device" : two ? "LCDs" : "LCD";
    if (kind == 0) switch (l.beside) {
    case App::Beside::Buttons: if (!l.device && two) return "Side by side on top"; return what + " + touch buttons";
    case App::Beside::Device: return what + " + whole device";
    case App::Beside::Nothing: return what + " only";
    }
    if (kind == 1) {
        if (l.place == App::Place::Best) return "Best for each game";
        if (l.place == App::Place::Stacked) return "Both screens on top";
        if (l.place == App::Place::Side) return "Side by side on top";
        return (l.device ? "Whole device" : "Split at the hinge") + std::string(l.fill ? ", as large as possible" : l.device ? ", same size" : "");
    }
    return l.device ? what : what + " only";
}

// Every one differs from the next in one thing.
std::vector<App::Layout> layouts_of(int kind) {
    using B = App::Beside;
    if (kind == 0) return {{false, false, B::Buttons}, {false, false, B::Device}, {false, false, B::Nothing}, {true, false, B::Nothing}, {true, false, B::Buttons}};
    using P = App::Place;
    if (kind == 1) return {{false, false, B::Buttons, P::Stacked}, {false, false, B::Buttons, P::Side}, {false, false, B::Buttons, P::Split}, {false, true, B::Buttons, P::Split}, {true, false, B::Buttons, P::Split}, {true, true, B::Buttons, P::Split}};
    return {{true, false, B::Buttons}, {false, false, B::Buttons}};
}

// A small drawing of the two displays, or the only one.
void layout_sign(App& a_, int k, const App::Layout& l, SDL_FRect a, Color ink) {
    auto& g = *a_.g;
    const float t = std::max(1.f, a_.s * 1.3f);
    Color faint = ink;
    faint.a = 110;
    const auto line = [&](SDL_FRect b, Color c) { g.fill({b.x, b.y, b.w, t}, c); g.fill({b.x, b.y + b.h - t, b.w, t}, c); g.fill({b.x, b.y, t, b.h}, c); g.fill({b.x + b.w - t, b.y, t, b.h}, c); };
    const auto mid = [](SDL_FRect b, float w, float h, float y) { return SDL_FRect{b.x + b.w * (1 - w) / 2, b.y + (b.h * (1 - h)) * y, b.w * w, b.h * h}; };
    const auto unit = [&](SDL_FRect b) { line(b, ink); g.fill(mid(b, .5f, .46f, .5f), ink); };
    if (k >= 2) {
        const auto b = mid(a, .62f, .8f, .5f);
        line(b, faint);
        if (l.device) unit(mid(b, .76f, .68f, .5f)); else g.fill(mid(b, .8f, .74f, .5f), ink);
        return;
    }
    const float gap = 2 * a_.s, h = (a.h - gap) / 2;
    const SDL_FRect up{a.x, a.y, a.w, h}, down{a.x + a.w * .16f, a.y + h + gap, a.w * .68f, h};
    line(up, faint);
    line(down, faint);
    if (k == 1 && l.place == App::Place::Split) {
        for (int i : {0, 1}) {
            const auto& d = i ? down : up;
            const auto b = mid(d, l.fill && !i ? .74f : i ? .8f : .54f, .8f, i ? 0 : 1);
            if (l.device) unit(b); else g.fill(b, ink);
        }
        return;
    }
    const auto &game = a_.swapped(k) ? down : up, &other = a_.swapped(k) ? up : down;
    if (k == 1 && (l.place == App::Place::Stacked || l.place == App::Place::Best)) for (float y : {.12f, .88f}) g.fill(mid(game, .36f, .38f, y), ink);
    else if (l.place == App::Place::Side) for (float x : {.1f, .52f}) g.fill({game.x + game.w * x, game.y + game.h * .24f, game.w * .38f, game.h * .52f}, ink);
    else if (l.device) unit(mid(game, .62f, .72f, .5f)); else g.fill(mid(game, .7f, .74f, .5f), ink);
    if (l.beside == App::Beside::Device) unit(mid(other, .72f, .72f, .5f));
    if (l.beside == App::Beside::Buttons) for (float x : {.27f, .73f}) { const float r = other.h * .2f; g.round({other.x + other.w * x - r, other.y + other.h / 2 - r, 2 * r, 2 * r}, r, ink); }
}

// --- the box with rows -------------------------------------------------------

// Rows come and go with what is shown, while the chosen one stays chosen.
void RowList::follow(const std::vector<Row>& rows) {
    const int n = int(rows.size());
    if (!on.empty() && (sel < 0 || sel >= n || rows[size_t(sel)].text != on)) for (int i = 0; i < n; i++) if (rows[size_t(i)].text == on) { sel = i; reveal = true; break; }
    select(rows, std::clamp(sel, 0, std::max(0, n - 1)));
}

int RowList::frame(App& a_, const std::string& title, const std::string& beside, bool pause, const std::vector<Row>& rows, int& way) {
    auto& g = *a_.g;
    const float s = a_.s, row = 42 * s, pad = 14 * s, over = 30 * s;
    const int n = int(rows.size());
    if (!id) id = ++a_.modals;
    follow(rows);
    // where each row begins, below the title of its group
    std::vector<float> at(size_t(n) + 1, 0);
    float y0 = 0;
    const auto first = [&](int i) { return !rows[size_t(i)].group.empty() && (i == 0 || rows[size_t(i)].group != rows[size_t(i) - 1].group); };
    for (int i = 0; i < n; i++) { if (first(i)) y0 += over; else if (i && rows[size_t(i)].group.empty() && !rows[size_t(i) - 1].group.empty()) y0 += 10 * s; at[size_t(i)] = y0; y0 += row; }
    at[size_t(n)] = y0;
    const float bw = std::min(500 * s, a_.w - 24 * s), head = 62 * s, bh = std::min(head + y0 + pad, a_.h - 20 * s), view = bh - head - pad;
    const SDL_FRect b{std::round((a_.w - bw) / 2), std::round((a_.h - bh) / 2), bw, bh};
    a_.covers(id, b);
    g.outline(b, 14 * s, std::max(1.f, 1.5f * s), theme.ink, theme.back);
    // the title, beside a pause sign where the game itself has none
    float x = b.x + pad + 8 * s;
    if (pause) { for (int i : {0, 1}) g.round({x + i * 9 * s, b.y + 20 * s, 5 * s, 20 * s}, 1.5f * s, theme.ink); x += 26 * s; }
    g.text(title, x, b.y + 19 * s, 22 * s, theme.ink, Weight::SemiBold);
    const float after = x + g.text_width(title, 22 * s, Weight::SemiBold) + 14 * s, room = b.x + bw - pad - 8 * s - after;
    const std::string side = g.fit(beside, 15 * s, room);
    g.text(side, b.x + bw - pad - 8 * s - g.text_width(side, 15 * s), b.y + 24 * s, 15 * s, theme.soft);
    const float top = b.y + head;
    if (reveal && n) { // with the title of its group
        const float y = at[size_t(sel)];
        scroll = std::clamp(scroll, y + row - view, std::max(y + row - view, sel == 0 ? 0 : y - (first(sel) ? over : 0)));
        reveal = false;
    }
    if (a_.pressed && a_.my > top && a_.my < top + view) { if (drag >= 0) scroll -= a_.my - drag; drag = a_.my; } else drag = -1;
    scroll = std::clamp(scroll, 0.f, std::max(0.f, y0 - view));
    const bool held = shut;
    if (held && !a_.pressed) shut = false;
    int hit = -1;
    way = 1;
    const SDL_Rect clip{int(b.x), int(top), int(bw), int(view + 1)};
    SDL_SetRenderClipRect(a_.r, &clip);
    for (int i = 0; i < n; i++) {
        const Row& r = rows[size_t(i)];
        const SDL_FRect c{b.x + pad, top + at[size_t(i)] - scroll, bw - 2 * pad, row - 5 * s};
        if (first(i) && c.y > top && c.y - over < top + view) g.text(r.group, c.x + 12 * s, c.y - 20 * s, 13 * s, theme.soft, Weight::SemiBold);
        if (c.y + c.h < top || c.y > top + view) continue;
        const bool now = i == sel, hot = a_.hover(c) && a_.my > top && a_.my < top + view;
        g.round(c, 8 * s, now ? theme.ink : hot ? theme.raised : theme.back);
        const Color ink = now ? theme.back : theme.ink, soft = now ? theme.back : theme.soft;
        const float size = 17 * s, in = 12 * s, ty = c.y + (c.h - size) / 2, sign = 20 * s, small = 16 * s;
        float left = c.x + in;
        if (r.sign) { r.sign({left, c.y + 3 * s, 38 * s, c.h - 6 * s}, ink); left += 52 * s; }
        else if (r.icon != Icon::None) { g.icon(r.icon, left, c.y + (c.h - sign) / 2, sign, ink); left += sign + 12 * s; }
        const std::string name = g.fit(r.text, size, c.x + c.w - in - left, Weight::SemiBold);
        g.text(name, left, ty, size, ink, Weight::SemiBold);
        const float end = left + g.text_width(name, size, Weight::SemiBold) + 10 * s, right = c.x + c.w - in;
        // as large as fits between two places, but readable
        const auto value = [&](float from, float to, bool middle) {
            const float full = g.text_width(r.value, 16 * s), vs = std::clamp(16 * s * (to - from) / std::max(1.f, full), 12 * s, 16 * s);
            const std::string v = g.fit(r.value, vs, to - from);
            const float w = g.text_width(v, vs);
            g.text(v, middle ? from + (to - from - w) / 2 : to - w, c.y + (c.h - vs) / 2, vs, soft);
        };
        if (r.kind == Row::Turn || r.kind == Row::Steps) { // both ways to go stay in one place, whatever the value
            const bool steps = r.kind == Row::Steps;
            const float from = std::max(end, c.x + c.w * (steps ? .66f : .47f)), sy = c.y + (c.h - small) / 2;
            g.icon(steps ? Icon::Minus : Icon::Left, from, sy, small, soft);
            g.icon(steps ? Icon::Plus : Icon::Right, right - small, sy, small, soft);
            value(from + small + 5 * s, right - small - 5 * s, true);
            if (hot) way = a_.mx < from - 10 * s ? (steps ? 0 : 1) : a_.mx < (steps ? (from + right) / 2 : from + small + 14 * s) ? -1 : 1;
        } else if (r.kind == Row::Open) {
            g.icon(Icon::Right, right - small, c.y + (c.h - small) / 2, small, soft);
            if (!r.value.empty()) value(end, right - small - 8 * s, false);
        } else if (!r.value.empty()) value(end, right, false);
        if (hot && a_.clicked && !held) hit = i;
    }
    SDL_SetRenderClipRect(a_.r, nullptr);
    if (y0 > view + 1) { // there is more
        const float bar = view * view / y0;
        g.round({b.x + bw - 8 * s, top + scroll / y0 * view, 3 * s, bar}, 1.5f * s, theme.soft);
    }
    if (hit >= 0 || held) a_.clicked = false;
    if (hit >= 0) select(rows, hit);
    return hit;
}

// --- rows --------------------------------------------------------------------

static void shown(App& a) { a.second_dirty = true; a.redraw(); }

Row volume_row(App& a) { return {Icon::Volume, "Volume", a.volume > 0 ? std::to_string(int(std::lround(a.volume * 100))) + "%" : "Muted", [&a](int way) { a.volume = std::clamp(std::round(a.volume * 10 + way) / 10, 0.f, 1.f); shown(a); }, Row::Steps, "Sound", {}}; }
Row theme_row(App& a) { return {Icon::Theme, "Theme", a.mode == Mode::Light ? "Light" : a.mode == Mode::Dark ? "Dark" : "Same as device", [&a](int way) { a.next_mode(way); shown(a); }, Row::Turn, "Look", {}}; }
Row around_row(App& a, bool one) {
    const bool device = a.black && a.device_around;
    return {Icon::Around, "Around the game", !a.black ? "Match theme" : !device ? "Black" : one ? "Device" : "Device, one-screen games", [&a, device](int way) {
        const int now = ((!a.black ? 2 : device ? 1 : 0) + (way < 0 ? 2 : 1)) % 3;
        a.black = now < 2; a.device_around = now == 1;
        shown(a);
    }, Row::Turn, "Look", {}};
}
Row hints_row(App& a) { return {Icon::Hints, "Button hints", a.guide[a.dual()] ? "On" : "Off", [&a](int) { a.guide[a.dual()] = !a.guide[a.dual()]; shown(a); }, Row::Turn, "Controls", {}}; }
Row touch_row(App& a) { return {Icon::Touch, "Touch buttons", a.show_keys ? "Always" : "Without a controller", [&a](int) { a.show_keys = !a.show_keys; shown(a); }, Row::Turn, "Controls", {}}; }
Row style_row(App& a) { return {Icon::Style, "Touch button style", a.touch_look == App::TouchLook::Unit ? "Device controller" : a.touch_look == App::TouchLook::Panels ? "Device panels" : "Plain", [&a](int way) { a.touch_look = App::TouchLook((int(a.touch_look) + 3 + way) % 3); shown(a); }, Row::Turn, "Controls", {}}; }
Row unlit_row(App& a) {
    return {Icon::Lcd, "Unlit LCD shapes", a.ghost <= 0 ? "Off" : a.ghost < .07f ? "Faint" : "Strong", [&a](int way) {
        const int now = a.ghost <= 0 ? 0 : a.ghost < .07f ? 1 : 2;
        constexpr float to[] = {0, .04f, .12f};
        a.ghost = to[(now + 3 + way) % 3];
        shown(a);
    }, Row::Turn, "Look", {}};
}
Row displays_row(App& a) { return {Icon::Displays, "Use both screens", a.one_screen ? "Off" : "On", [&a](int) { a.one_screen = !a.one_screen; shown(a); }, Row::Turn, "Screens", {}}; }
Row clock_row(App& a) { return {Icon::Clock, "Set clocks automatically", a.set_clocks ? "On" : "Off", [&a](int) { a.set_clocks = !a.set_clocks; shown(a); }, Row::Turn, "Games", {}}; }
Row updates_row(App& a) { return {Icon::Clock, "Check for updates daily", a.update_auto ? "On" : "Off", [&a](int) { a.update_auto = !a.update_auto; shown(a); }, Row::Turn, "App", {}}; }
Row check_row(App& a) { return {Icon::Search, "Check for updates now", "", [&a](int) { a.check_updates(true); shown(a); }, Row::Open, "App", {}}; }
Row about_row(App& a) {
    return {Icon::About, "About Beep & Watch", kVersion, [&a](int) {
        a.open_panel({"Beep & Watch " + std::string(kVersion), {
            "An emulator for Game & Watch handhelds. Not connected to or approved by Nintendo; Game & Watch is a trademark of Nintendo.",
            "Copyright 2026 DrRetroMod. Free to use, all rights reserved.",
            "Thanks to the makers of MAME, whose work on these chips the emulation is built on (BSD-3-Clause), and to everyone who scans and draws the artwork of the devices.",
            "Also inside: SDL, stb, NanoSVG, pugixml and the Barlow typeface. Their licences are listed with the source code."},
            {{"Open the project's page", [] { SDL_OpenURL("https://github.com/" GW_PROJECT); }}, {"Close", [] {}}}, 1, false, 0, true});
        shown(a);
    }, Row::Open, "App", {}};
}

std::string test_rows(RowList& list, const std::function<std::vector<Row>()>& rows, const std::function<void(int)>& sideways) {
    std::string bad;
    int turned = 0;
    for (size_t i = 0; i < rows().size(); i++) for (const int way : {1, -1}) {
        const Row was = rows()[i];
        if (was.kind != Row::Turn && was.kind != Row::Steps) continue;
        list.select(rows(), int(i));
        std::vector<std::string> seen;
        const auto now = [&]() -> std::string { const auto r = rows(); list.follow(r); return r[size_t(list.sel)].text == was.text ? r[size_t(list.sel)].value : "(another row)"; };
        for (int n = 0; n < 40; n++) { // round once, noting what comes
            sideways(way);
            seen.push_back(now());
            if (seen.back() == was.value || seen.back() == "(another row)" || (was.kind == Row::Steps && seen.size() > 1 && seen.back() == seen[seen.size() - 2])) break;
        }
        const bool around = seen.back() == was.value;
        if (was.kind == Row::Turn && !around) bad += " [" + was.text + ": not around, " + seen.back() + "]";
        if (was.kind == Row::Steps) { seen.pop_back(); } // the end, which was reached twice
        for (size_t n = seen.size(); n-- > 0;) { // and back the same way
            if (now() != seen[n]) bad += " [" + was.text + ": " + now() + " instead of " + seen[n] + "]";
            sideways(-way);
        }
        if (now() != was.value) bad += " [" + was.text + ": ends at " + now() + ", was " + was.value + "]";
        turned++;
    }
    return std::to_string(turned / 2) + " rows" + (bad.empty() ? " ok" : " WRONG" + bad);
}

// --- changing the controls ---------------------------------------------------

// The game's own actions, then the app's.
std::vector<int> ControlsEditor::rows() const {
    auto s = general_ ? general_slots() : slots_of(*game_);
    s.insert(s.end(), std::begin(kAppSlots), std::end(kAppSlots));
    return s;
}

const std::vector<int> ControlsEditor::sources(Device d, int slot) const { return general_ ? a_.controls.usual(d, slot) : a_.controls.get(game_->id, d, slot); }

void ControlsEditor::start(const gw::GameInfo* game) {
    static const gw::GameInfo none = [] { gw::GameInfo g{}; g.id = g.title = ""; return g; }();
    general_ = !game;
    id_ = ++a_.modals;
    game_ = game ? game : &none;
    open = true;
    only_this = reveal = false;
    sel = 0;
    waiting = scroll = 0;
    drag = -1;
    note.clear();
}

bool ControlsEditor::event(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN: if (!e.key.repeat || !waiting) press(kKeys, e.key.scancode, 0); return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: press(kPad, e.gbutton.button, e.gbutton.which); return true;
    case SDL_EVENT_MOUSE_WHEEL: scroll -= e.wheel.y * 40 * a_.s; return true;
    case SDL_EVENT_TEXT_INPUT: case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: return true; // drawn and checked in frame()
    }
    return false;
}

bool ControlsEditor::tick(float dt) { // the seconds are counted down on the screen
    if (waiting <= 0) return false;
    const float was = std::ceil(waiting);
    waiting = std::max(0.f, waiting - dt);
    return std::ceil(waiting) != was;
}

void ControlsEditor::close() {
    open = false;
    a_.save_controls();
    a_.second_dirty = true;
    a_.redraw();
}

bool ControlsEditor::leave() {
    a_.second_dirty = true;
    a_.redraw();
    if (waiting > 0) { waiting = 0; return false; }
    close();
    return true;
}

void ControlsEditor::pick(int i) {
    const auto rows = this->rows();
    const int n = int(rows.size());
    a_.second_dirty = true;
    sel = i;
    note.clear();
    if (i < n) { waiting = 8; return; }
    if (i == n && !general_) only_this = !only_this;
    if (i == n + 1) {
        a_.controls.reset(only_this ? game_->id : "");
        note = only_this ? "This game is back to its standard controls." : "All games are back to the standard controls.";
    }
    if (i == n + 2) close();
}

void ControlsEditor::press(Device d, int src, SDL_JoystickID id) {
    a_.second_dirty = true;
    const auto rows = this->rows();
    const int n = int(rows.size());
    if (d == kPad) a_.last_pad = id;
    if (waiting > 0) {
        if (d == kKeys && (src == SDL_SCANCODE_ESCAPE || src == SDL_SCANCODE_AC_BACK)) { waiting = 0; return; }
        if (d == kKeys && (src == SDL_SCANCODE_F2 || src == SDL_SCANCODE_F11)) return;
        const int slot = rows[sel];
        const std::string moved = a_.controls.assign(*game_, only_this, d, slot, src);
        waiting = 0;
        note = slot_name(*game_, slot) + " is now " + source_name(d, src, a_.pad()) + ".";
        if (!moved.empty() && moved != slot_name(*game_, slot)) note += " " + moved + " changed too.";
        a_.save_controls();
        return;
    }
    const auto move = [&](int by) { sel = std::clamp(sel + by, 0, n + 2); if (general_ && sel == n) sel += by < 0 ? -1 : 1; reveal = true; };
    const auto down = [&] { move(sel < n ? std::min(cols, n - sel) : 1); };
    const auto up = [&] { move(sel < n ? (sel >= cols ? -cols : 0) : sel == n ? -1 : n - 1 - sel); };
    if (d == kKeys) switch (src) {
    case SDL_SCANCODE_UP: up(); break;
    case SDL_SCANCODE_DOWN: down(); break;
    case SDL_SCANCODE_LEFT: move(-1); break;
    case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_TAB: move(1); break;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: pick(sel); break;
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: close(); break;
    default: break;
    }
    else switch (src) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: case axis_source(SDL_GAMEPAD_AXIS_LEFTY, false): up(); break;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: case axis_source(SDL_GAMEPAD_AXIS_LEFTY, true): down(); break;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: case axis_source(SDL_GAMEPAD_AXIS_LEFTX, false): move(-1); break;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: case axis_source(SDL_GAMEPAD_AXIS_LEFTX, true): move(1); break;
    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: pick(sel); break;
    case SDL_GAMEPAD_BUTTON_EAST: close(); break;
    default: break;
    }
}

void ControlsEditor::frame() {
    auto& g = *a_.g;
    const float s = a_.s, in = 24 * s, foot = 64 * s, row = 44 * s, gap = 12 * s;
    const auto rows = this->rows();
    const int n = int(rows.size());
    const float bw = std::min(a_.w - 24 * s, 1000 * s);
    cols = bw > 830 * s ? 2 : 1;
    const int lines = (n + cols - 1) / cols;
    const float bh = std::min(a_.h - 20 * s, 100 * s + lines * row + foot);
    const SDL_FRect box{std::round((a_.w - bw) / 2), std::round((a_.h - bh) / 2), bw, bh};
    const float pad = box.x + in, wide = bw - 2 * in, y0 = box.y;
    a_.covers(id_, box);
    g.outline(box, 14 * s, std::max(1.f, 1.5f * s), theme.ink, theme.back);
    const bool two = two_player(*game_);
    g.text(g.fit(general_ ? std::string("Controls for all games") : "Controls for " + std::string(game_->title), 24 * s, wide, Weight::SemiBold), pad, y0 + 16 * s, 24 * s, theme.ink, Weight::SemiBold);
    std::string help = note;
    if (waiting > 0) help = "Press a key or controller button for \"" + slot_name(*game_, rows[sel]) + "\" (" + std::to_string(int(std::ceil(waiting))) + ")";
    else if (help.empty()) help = a_.pad() ? "Choose a line, then press the button you want." : "Choose a line, then press the key you want. You can also connect a controller.";
    g.text(g.fit(help, 16 * s, wide), pad, y0 + 48 * s, 16 * s, waiting > 0 ? theme.alert : theme.soft, waiting > 0 ? Weight::SemiBold : Weight::Medium);
    const float top = y0 + 100 * s, view = bh - 100 * s - foot;
    const float cw = (wide - gap * (cols - 1)) / cols;
    for (int c = 0; c < cols; c++) {
        const float x = pad + c * (cw + gap) + cw * .38f;
        float next = x;
#ifdef GW_MOBILE
        const bool keys = SDL_HasKeyboard();
#else
        const bool keys = true;
#endif
        if (keys) { g.text("Keyboard", x, y0 + 78 * s, 14 * s, theme.soft); next += cw * .24f; }
        g.text("Controller", next, y0 + 78 * s, 14 * s, theme.soft);
    }
    if (reveal && sel < n) { const float y = sel / cols * row; scroll = std::clamp(scroll, y + row - view, std::max(0.f, y)); }
    reveal = false;
    if (a_.pressed && a_.my > top && a_.my < top + view) { if (drag >= 0) scroll -= a_.my - drag; drag = a_.my; } else drag = -1;
    scroll = std::clamp(scroll, 0.f, std::max(0.f, lines * row - view));
    const SDL_Rect clip{int(box.x), int(top), int(bw), int(view)};
    int hit = -1;
    SDL_SetRenderClipRect(a_.r, &clip);
    for (int i = 0; i < n; i++) {
        const SDL_FRect b{pad + (i % cols) * (cw + gap), top + (i / cols) * row - scroll, cw, row - 6 * s};
        if (b.y > top + view || b.y + b.h < top) continue;
        const bool on = i == sel, wait = on && waiting > 0, hot = a_.hover(b) && a_.my > top && a_.my < top + view;
        if (on) g.outline(b, 6 * s, 2 * s, wait ? theme.alert : theme.ink, theme.raised); else g.round(b, 6 * s, hot ? theme.raised : theme.sunken);
        if (hot && a_.clicked) hit = i;
        std::string name = slot_name(*game_, rows[i]);
        if (two && rows[i] >= 100) name = "P" + std::to_string(rows[i] / 100) + " " + name;
        const float size = 16 * s, ty = b.y + (b.h - size) / 2, m = 12 * s;
        g.text(g.fit(name, size, b.w * .36f - m, Weight::SemiBold), b.x + m, ty, size, theme.ink, Weight::SemiBold);
        float x = b.x + b.w * .38f;
        for (const Device d : {kKeys, kPad}) {
#ifdef GW_MOBILE
            if (d == kKeys && !SDL_HasKeyboard()) continue;
#endif
            std::string t;
            for (int v : sources(d, rows[i])) t += (t.empty() ? "" : " / ") + source_name(d, v, a_.pad());
            if (d == kPad && rows[i] == kSlotSwap && t.empty()) for (int v : sources(d, kSlotLayout)) { t = "Hold " + source_name(d, v, a_.pad()); break; }
            if (d == kPad && t.empty() && (rows[i] == int(gw::Action::Time) || rows[i] == int(gw::Action::Alarm))) t = "In the menu";
            const float w = b.x + b.w - m - x, use = d == kKeys ? b.w * .24f : w;
            const float full = g.text_width(t, 15 * s), size = full > use - 8 * s ? std::max(11 * s, 14.4f * s * (use - 8 * s) / full) : 15 * s; // long lists a little smaller
            g.text(g.fit(t.empty() ? "-" : t, size, use - 8 * s), x, ty + (15 * s - size) / 2, size, d == kPad && !a_.pad() ? theme.soft : theme.ink);
            x += use;
        }
    }
    SDL_SetRenderClipRect(a_.r, nullptr);
    const std::string text[] = {only_this ? "For: this game" : "For: all games", "Standard controls", "Done"};
    const float w = std::min(190 * s, (wide - 2 * gap) / 3), y = y0 + bh - foot + 12 * s;
    for (int i = general_ ? 1 : 0; i < 3; i++) if (a_.button({i == 2 ? pad + wide - w : pad + (i - general_) * (w + gap), y, w, 38 * s}, text[i], sel == n + i)) hit = n + i;
    if (hit >= 0) { a_.clicked = false; pick(hit); }
}

Row start_row(App& a) {
    return {Icon::Launch, "Start from other apps", "", [&a](int) {
#if defined(__ANDROID__)
        const std::string line = "am start -n app.beepwatch/.GwActivity -a android.intent.action.VIEW -d <address of the game file>";
        const std::string how = "A front end or launcher can open a game directly. In its entry for an emulator, use this line:";
#elif defined(GW_IOS)
        const std::string line = "beepwatch://play/gnw_dkong";
        const std::string how = "A shortcut or a link can open a game directly. Use the name of the game file:";
#else
        const char* base = SDL_GetBasePath(); // on the Mac the folder of its resources
        std::string at = base ? base : "";
#if defined(__APPLE__)
        if (const auto r = at.rfind("Resources/"); r != std::string::npos && r + 10 == at.size()) at = at.substr(0, r) + "MacOS/";
#endif
#ifdef _WIN32
        at += "BeepWatch.exe";
#else
        at += "BeepWatch";
#endif
        const std::string line = "\"" + at + "\" \"<game file>\"";
        const std::string how = "A front end or launcher can open a game directly. Give it this program and the game file:";
#endif
        a.open_panel({"Start from other apps", {how, line}, {{"Copy", [&a, line] { a.say(SDL_SetClipboardText(line.c_str()) ? "Copied." : "It could not be copied."); }}, {"Close", [] {}}}, 0});
    }, Row::Open, "Games", {}};
}

// --- the settings of the library ---------------------------------------------

// The last part of a path, or of an address Android names a folder by.
static std::string folder_name(const std::string& path) {
    std::string p = path;
    if (p.rfind("content://", 0) == 0) {
        std::string t;
        for (size_t i = 0; i < p.size(); i++) {
            if (p[i] == '%' && i + 2 < p.size()) { t += char(std::strtol(p.substr(i + 1, 2).c_str(), nullptr, 16)); i += 2; }
            else t += p[i];
        }
        p = t;
    }
    while (p.size() > 1 && (p.back() == '/' || p.back() == '\\')) p.pop_back();
    const auto at = p.find_last_of("/\\:");
    return at == std::string::npos || at + 1 == p.size() ? p : p.substr(at + 1);
}

std::vector<Row> LibraryScreen::rows() {
    std::vector<Row> r;
    const int one = a_.dual() ? 0 : 2, two = one + 1;
    switch (page_) {
    case Page::Main:
        r.push_back(theme_row(a_));
        r.push_back(around_row(a_));
        r.push_back(unlit_row(a_));
        r.push_back(volume_row(a_));
        r.push_back({Icon::OneScreen, "One-screen games", layout_name(one, false, a_.usual[one]), [this](int) { go(Page::One); }, Row::Open, "Screens", {}});
        r.push_back({Icon::TwoScreens, "Two-screen games", layout_name(two, true, a_.usual[two]), [this](int) { go(Page::Two); }, Row::Open, "Screens", {}});
        if (a_.second.w > 0) r.push_back(displays_row(a_));
        r.push_back({Icon::Controls, "Buttons and keys", "", [this](int) { pushed_.clear(); edit_.start(nullptr); }, Row::Open, "Controls", {}});
#ifdef GW_MOBILE
        r.push_back(touch_row(a_));
        r.push_back(style_row(a_));
#else
        if (a_.as_touch || a_.dual()) r.push_back(style_row(a_));
#endif
        r.push_back(hints_row(a_));
        r.push_back({Icon::Folder, "Game folders", a_.folders.empty() ? "None" : std::to_string(a_.folders.size()), [this](int) { go(Page::Folders); }, Row::Open, "Games", {}});
        r.push_back({Icon::Import, "Import artwork", "", [this](int) { a_.art_panel(nullptr); }, Row::Open, "Games", {}});
        r.push_back(clock_row(a_));
        r.push_back(start_row(a_));
        r.push_back(updates_row(a_));
        r.push_back(check_row(a_));
        r.push_back(about_row(a_));
        break;
    case Page::One: case Page::Two: {
        const int k = page_ == Page::One ? one : two;
        auto all = layouts_of(k);
        if (k == 1) all.insert(all.begin(), {false, false, App::Beside::Buttons, App::Place::Best});
        for (auto& l : all) r.push_back({Icon::None, layout_name(k, page_ == Page::Two, l), layout_name(k, page_ == Page::Two, l) == layout_name(k, page_ == Page::Two, a_.usual[k]) ? "In use" : "", [this, k, l](int) {
            a_.usual[k] = l;
            const std::string end = "/" + std::to_string(k);
            int own = 0;
            for (auto& [who, x] : a_.layouts) own += who.size() > 2 && who.compare(who.size() - 2, 2, end) == 0;
            note_ = own == 0 ? "" : own == 1 ? "1 game keeps its own" : std::to_string(own) + " games keep their own";
        }, Row::Do, "", [this, k, l](SDL_FRect b, Color ink) { layout_sign(a_, k, l, b, ink); }});
        break;
    }
    case Page::Folders:
        for (auto& f : a_.folders) r.push_back({Icon::Folder, folder_name(f), "Remove", [this, f](int) {
            a_.open_panel({"Remove " + folder_name(f) + "?", {"Its games leave the library. The folder and your files stay as they are."}, {{"Remove from the library", [this, f] { a_.remove_folder(f); }}, {"Cancel", [] {}}}, 1});
        }, Row::Open, "", {}});
        r.push_back({Icon::Plus, "Add a folder", "", [this](int) { a_.message.clear(); open_folder_dialog(a_); }, Row::Open, "", {}});
        break;
    }
    r.push_back({Icon::Back, "Back", "", [this](int) { back(); }, Row::Do, "", {}});
    return r;
}

void LibraryScreen::open_settings() {
    a_.message.clear();
    open_ = true;
    head_ = Head::None;
    go(Page::Main);
}

void LibraryScreen::go(Page p, int sel) {
    const bool shut = list_.shut;
    const int id = open_ && page_ != p ? list_.id : 0;
    page_ = p;
    list_ = {};
    list_.sel = sel;
    list_.reveal = true;
    list_.shut = shut;
    list_.id = id;
    note_.clear();
    if (p == Page::One || p == Page::Two) { // start at the one in use
        const auto r = rows();
        for (int i = 0; i < int(r.size()); i++) if (r[size_t(i)].value == "In use") list_.sel = i;
    }
}

void LibraryScreen::back() {
    a_.save_settings();
    a_.second_dirty = true;
    a_.redraw();
    if (page_ == Page::Main) { open_ = false; return; }
    const char* from = page_ == Page::One ? "One-screen games" : page_ == Page::Two ? "Two-screen games" : "Game folders";
    go(Page::Main);
    list_.sel = -1;
    list_.on = from;
}

void LibraryScreen::leave() {
    if (edit_.open && !edit_.leave()) return;
    open_ = false;
    a_.save_settings();
    a_.second_dirty = true;
    a_.redraw();
}

void LibraryScreen::act(int row, int way) {
    const auto r = rows();
    if (row < 0 || row >= int(r.size())) return;
    list_.select(r, row);
    if (way) r[size_t(row)].act(way);
    a_.save_settings();
    a_.redraw();
}

void LibraryScreen::settings_event(int key) {
    const auto r = rows();
    list_.follow(r);
    const auto sideways = [&](int way) { const auto k = r[size_t(list_.sel)].kind; if (k == Row::Turn || k == Row::Steps) act(list_.sel, way); };
    switch (key) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: list_.move(r, -1); break;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: list_.move(r, 1); break;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: sideways(-1); break;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: sideways(1); break;
    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: act(list_.sel, 1); break;
    case SDL_GAMEPAD_BUTTON_EAST: back(); break;
    default: break;
    }
}

std::string LibraryScreen::where() const {
    return std::string("list") + (open_ ? " settings" + std::to_string(int(page_)) : "") + (edit_.open ? edit_.waiting > 0 ? " controls waiting" : " controls" : "") + " volume " + std::to_string(int(std::lround(a_.volume * 100)));
}

std::string LibraryScreen::menu_test() {
    std::string out;
    open_ = true;
    for (const Page p : {Page::Main, Page::One, Page::Two, Page::Folders}) {
        go(p);
        out += (out.empty() ? "" : "; ") + std::string(p == Page::Main ? "settings " : p == Page::One ? "one-screen " : p == Page::Two ? "two-screen " : "folders ")
            + test_rows(list_, [&] { return rows(); }, [&](int way) { settings_event(way > 0 ? SDL_GAMEPAD_BUTTON_DPAD_RIGHT : SDL_GAMEPAD_BUTTON_DPAD_LEFT); });
    }
    go(Page::Main);
    open_ = false;
    return out;
}

void LibraryScreen::settings_frame() {
    int way = 1;
    const char* title = page_ == Page::Main ? "Settings" : page_ == Page::One ? "One-screen games" : page_ == Page::Two ? "Two-screen games" : "Game folders";
    const int hit = list_.frame(a_, title, note_, false, rows(), way);
    if (hit >= 0) act(hit, way);
    else if (a_.clicked && !list_.shut) a_.clicked = false;
}

} // namespace ui
