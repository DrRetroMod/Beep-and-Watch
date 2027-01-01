// What the menu of a game and the settings of the library have in common: the box with rows, the rows for everything that is
// not about one game, the layouts by name, and the screen for changing the controls. Below that, the library's settings.
#include "app.h"
#include <algorithm>
#include <cmath>

namespace ui {

// --- the box with rows -------------------------------------------------------

// Rows come and go with what is shown, while the chosen one stays chosen.
void RowList::follow(const std::vector<Row>& rows) {
    const int n = int(rows.size());
    if (on == "Top screen" || on == "Bottom screen") for (auto& r : rows) if (r.text != on && (r.text == "Top screen" || r.text == "Bottom screen")) { on = r.text; break; } // the same row, see below_row()
    if (!on.empty() && (sel < 0 || sel >= n || rows[size_t(sel)].text != on)) for (int i = 0; i < n; i++) if (rows[size_t(i)].text == on) { sel = i; reveal = true; break; }
    select(rows, std::clamp(sel, 0, std::max(0, n - 1)));
}

int RowList::frame(App& a_, const std::string& title, const std::string& beside, bool pause, const std::vector<Row>& rows, int& way) {
    auto& g = *a_.g;
    const float s = a_.s, row = 42 * s, pad = 14 * s, over = 30 * s;
    const bool narrow = a_.w < 430 * s; // a name and its choices do not fit beside each other: they go below it
    const auto tall = [&](const Row& r) { return narrow && (r.kind == Row::Turn || r.kind == Row::Steps) ? 62 * s : row; };
    const int n = int(rows.size());
    if (!id) id = ++a_.modals;
    follow(rows);
    // where each row begins, below the title of its group
    std::vector<float> at(size_t(n) + 1, 0);
    float y0 = 0;
    const auto first = [&](int i) { return !rows[size_t(i)].group.empty() && (i == 0 || rows[size_t(i)].group != rows[size_t(i) - 1].group); };
    for (int i = 0; i < n; i++) { if (first(i)) y0 += over; else if (i && rows[size_t(i)].group.empty() && !rows[size_t(i) - 1].group.empty()) y0 += 10 * s; at[size_t(i)] = y0; y0 += tall(rows[size_t(i)]); }
    at[size_t(n)] = y0;
    // A drawing goes above the rows, or beside them where that leaves them too little room
    const float most = a_.h - 20 * s, title_h = 62 * s, picture = std::clamp(most - title_h - y0 - pad, 84 * s, 112 * s);
    const bool beside_rows = drawing && title_h + picture + y0 + pad > most + 1 && a_.w > 530 * s;
    const float column = beside_rows ? std::min(170 * s, a_.w * .27f) : 0;
    const float bw = std::min((aside ? 500 : 560) * s + column, a_.w - 24 * s), head = title_h + (drawing && !beside_rows ? picture : 0), bh = std::min(head + y0 + pad, most), view = bh - head - pad;
    SDL_FRect b{std::round((a_.w - bw) / 2), std::round((a_.h - bh) / 2), bw, bh};
    if (aside && a_.w > a_.h) b.x = a_.w - bw - 12 * s; else if (aside) b.y = a_.h - bh - 12 * s; // to see the game change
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
    if (drawing) drawing(beside_rows ? SDL_FRect{b.x + pad + 4 * s, top, column - 12 * s, std::min(view, 220 * s)} : SDL_FRect{b.x + pad, b.y + title_h - 4 * s, bw - 2 * pad, picture - 10 * s});
    if (reveal && n) { // with the title of its group
        const float y = at[size_t(sel)];
        scroll.to(std::clamp(scroll.at, y + tall(rows[size_t(sel)]) - view, std::max(y + tall(rows[size_t(sel)]) - view, sel == 0 ? 0 : y - (first(sel) ? over : 0))));
        reveal = false;
    }
    scroll.step(a_, top, view, y0 - view);
    int hit = -1;
    way = 1;
    const SDL_Rect clip{int(b.x), int(top), int(bw), int(view + 1)};
    SDL_SetRenderClipRect(a_.r, &clip);
    for (int i = 0; i < n; i++) {
        const Row& r = rows[size_t(i)];
        const SDL_FRect c{b.x + pad + column, top + at[size_t(i)] - scroll.at, bw - 2 * pad - column, tall(r) - 5 * s};
        const bool under = narrow && c.h > row; // its choices on a second line
        if (first(i) && c.y > top && c.y - over < top + view) g.text(r.group, c.x + 12 * s, c.y - 20 * s, 13 * s, theme.soft, Weight::SemiBold);
        if (c.y + c.h < top || c.y > top + view) continue;
        const bool now = i == sel, hot = a_.hover(c) && a_.my > top && a_.my < top + view;
        g.round(c, 8 * s, now ? theme.ink : hot ? theme.raised : theme.back);
        const Color ink = now ? theme.back : theme.ink, soft = now ? theme.back : theme.soft;
        const float size = 17 * s, in = 12 * s, line = under ? 34 * s : c.h, ty = c.y + (line - size) / 2, sign = 20 * s, small = 16 * s;
        float left = c.x + in;
        if (r.sign) { r.sign({left, c.y + 3 * s, 38 * s, c.h - 6 * s}, ink); left += 52 * s; }
        else if (r.icon != Icon::None) { g.icon(r.icon, left, c.y + (line - sign) / 2, sign, ink); left += sign + 12 * s; }
        const std::string name = a_.whole(r.text, size, c.x + c.w - in - left, Weight::SemiBold);
        g.text(name, left, ty, size, ink, Weight::SemiBold);
        const float end = left + g.text_width(name, size, Weight::SemiBold) + 10 * s, right = c.x + c.w - in;
        // as large as fits between two places, but readable
        const auto value = [&](float from, float to, bool middle) {
            const float full = g.text_width(r.value, 16 * s), vs = std::clamp(16 * s * (to - from) / std::max(1.f, full), 12 * s, 16 * s);
            if (r.kind == Row::Open && full * vs > (to - from) * 16 * s) return; // it is only a reminder: whole or not at all
            const std::string v = a_.whole(r.value, vs, to - from + 1);
            const float w = g.text_width(v, vs);
            g.text(v, middle ? from + (to - from - w) / 2 : to - w, under ? c.y + 39 * s - vs / 2 : c.y + (c.h - vs) / 2, vs, soft);
        };
        if (r.kind == Row::Turn || r.kind == Row::Steps) { // both ways to go stay in one place, whatever the value
            const bool steps = r.kind == Row::Steps;
            const float from = under ? c.x + in + 32 * s : std::max(end, c.x + c.w * (steps ? .66f : .47f)), sy = under ? c.y + 39 * s - small / 2 : c.y + (c.h - small) / 2;
            g.icon(steps ? Icon::Minus : Icon::Left, from, sy, small, soft);
            g.icon(steps ? Icon::Plus : Icon::Right, right - small, sy, small, soft);
            value(from + small + 5 * s, right - small - 5 * s, true);
            if (hot) way = a_.mx < from - 10 * s ? (steps ? 0 : 1) : a_.mx < (steps ? (from + right) / 2 : from + small + 14 * s) ? -1 : 1;
        } else if (r.kind == Row::Open) {
            g.icon(Icon::Right, right - small, c.y + (c.h - small) / 2, small, soft);
            if (!r.value.empty()) value(end, right - small - 8 * s, false);
        } else if (!r.value.empty()) value(end, right, false);
        if (hot && a_.clicked) hit = i;
    }
    SDL_SetRenderClipRect(a_.r, nullptr);
    if (y0 > view + 1) { // there is more
        const float bar = view * view / y0;
        g.round({b.x + bw - 8 * s, top + scroll.at / y0 * view, 3 * s, bar}, 1.5f * s, theme.soft);
    }
    if (hit >= 0) a_.clicked = false;
    if (hit >= 0) select(rows, hit);
    return hit;
}

// --- rows --------------------------------------------------------------------

static void shown(App& a) { a.second_dirty = true; a.redraw(); }

Row volume_row(App& a) { return {Icon::Volume, "Volume", a.volume > 0 ? std::to_string(int(std::lround(a.volume * 100))) + "%" : "Muted", [&a](int way) { a.volume = std::clamp(std::round(a.volume * 10 + way) / 10, 0.f, 1.f); shown(a); }, Row::Steps, "Sound", {}}; }
Row theme_row(App& a) { return {Icon::Theme, "Light / dark mode", a.mode == Mode::Light ? "Light" : a.mode == Mode::Dark ? "Dark" : "Same as system", [&a](int way) { a.next_mode(way); shown(a); }, Row::Turn, "Look", {}}; }
Row hints_row(App& a) { return {Icon::Hints, "Button names on screen", a.guide[a.dual()] ? "On" : "Off", [&a](int) { a.guide[a.dual()] = !a.guide[a.dual()]; shown(a); }, Row::Turn, "Controls", {}}; }
Row helper_row(App& a) {
    return {Icon::Controls, "Show controls guide", a.at_start == App::AtStart::First ? "First time" : a.at_start == App::AtStart::Always ? "Every time" : "Never", [&a](int way) { a.at_start = App::AtStart((int(a.at_start) + 3 + way) % 3); shown(a); }, Row::Turn, "Controls", {}};
}
Row helper_shuts_row(App& a) {
    return {Icon::Clock, "Hide controls guide", a.start_shuts ? "After " + std::to_string(a.start_shuts) + " seconds" : a.handheld() ? "On button press" : "On key or button press", [&a](int way) {
        constexpr int to[] = {0, 3, 5};
        a.start_shuts = to[((a.start_shuts == 0 ? 0 : a.start_shuts == 3 ? 1 : 2) + 3 + way) % 3];
        shown(a);
    }, Row::Turn, "Controls", {}};
}
Row touch_row(App& a, bool split) { return {Icon::Touch, "Show touch buttons", (split ? a.split_keys : a.show_keys) ? "Always" : "Only without a controller", [&a, split](int) { bool& on = split ? a.split_keys : a.show_keys; on = !on; shown(a); }, Row::Turn, "Controls", {}}; }
Row style_row(App& a) { return {Icon::Style, "Touch button style", a.touch_look == App::TouchLook::Unit ? "Like the device" : "Plain", [&a](int) { a.touch_look = a.touch_look == App::TouchLook::Unit ? App::TouchLook::Plain : App::TouchLook::Unit; shown(a); }, Row::Turn, "Controls", {}}; }
Row unlit_row(App& a) {
    return {Icon::Lcd, "Unlit characters", a.ghost <= 0 ? "Off" : a.ghost < .07f ? "Faint" : "Strong", [&a](int way) {
        const int now = a.ghost <= 0 ? 0 : a.ghost < .07f ? 1 : 2;
        constexpr float to[] = {0, .04f, .12f};
        a.ghost = to[(now + 3 + way) % 3];
        shown(a);
    }, Row::Turn, "", {}};
}
Row clock_row(App& a) { return {Icon::Clock, "Set clocks automatically", a.set_clocks ? "On" : "Off", [&a](int) { a.set_clocks = !a.set_clocks; shown(a); }, Row::Turn, "Games", {}}; }
Row updates_row(App& a) { return {Icon::Clock, "Check for updates daily", a.update_auto ? "On" : "Off", [&a](int) { a.update_auto = !a.update_auto; shown(a); }, Row::Turn, "App", {}}; }
Row check_row(App& a) { return {Icon::Search, "Check for updates now", "", [&a](int) { a.check_updates(true); shown(a); }, Row::Open, "App", {}}; }
Row about_row(App& a) {
    return {Icon::About, "About Beep & Watch", kVersion, [&a](int) {
        a.open_panel({"Beep & Watch " + std::string(kVersion), {
            "An emulator for Game & Watch handhelds. Not connected to or approved by Nintendo; Game & Watch is a trademark of Nintendo.",
            "Copyright 2026 DrRetroMod. Free to use, all rights reserved.",
            "Thanks to the makers of MAME, whose work on these chips the emulation is built on (BSD-3-Clause), and to everyone who scans and draws the artwork of the devices.",
            "Also inside: SDL, stb, NanoSVG, pugixml and the Barlow typeface."},
            {{"Licences", [&a] { a.licences(); }}, {"Open the project's page", [] { SDL_OpenURL("https://github.com/" GW_PROJECT); }}, {"Close", [] {}}}, 2, false, 0, true});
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
        for (int n = 0; n < 80; n++) { // round once, noting what comes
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

constexpr int kLetterRow = 95; // not a slot: what is printed on the controller

// The game's own actions, then the app's.
std::vector<int> ControlsEditor::rows() const {
    auto s = general_ ? general_slots() : slots_of(*game_);
    s.insert(s.end(), std::begin(kAppSlots), std::end(kAppSlots));
    if (a_.helper_pad()) s.push_back(kLetterRow);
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
    waiting = 0;
    scroll.to(0);
    note.clear();
}

bool ControlsEditor::event(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN: if (!e.key.repeat || !waiting) press(kKeys, e.key.scancode, 0); return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: press(kPad, e.gbutton.button, e.gbutton.which); return true;
    case SDL_EVENT_MOUSE_WHEEL: scroll.by(-e.wheel.y * 60 * a_.s); return true;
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
    if (i < n && rows[size_t(i)] == kLetterRow) { next_letters(a_); return; }
    if (i < n) { waiting = 8; return; }
    const auto f = feet();
    if (i >= n + int(f.size())) return;
    const Foot foot = f[size_t(i - n)];
    if (foot == Foot::Which) only_this = !only_this;
    if (foot == Foot::Show) try_buttons();
    if (foot == Foot::Standard) {
        const std::string who = only_this ? game_->id : "";
        const auto back = [this, who] {
            a_.controls.reset(who);
            a_.save_controls();
            note = who.empty() ? "All games are back to the standard controls." : "This game is back to its standard controls.";
        };
        if (!a_.controls.changed(who)) back();
        else a_.open_panel({"Reset controls?", {who.empty() ? "All your changes to the controls are lost, also those for single games." : "Your changes to the controls of " + std::string(game_->title) + " are lost. Those for all games stay."}, {{"Reset", back}, {"Cancel", [] {}}}, 1});
    }
    if (foot == Foot::Done) close();
}

std::vector<ControlsEditor::Foot> ControlsEditor::feet() const {
    std::vector<Foot> f;
    if (!general_) f.push_back(Foot::Which);
    f.push_back(Foot::Standard);
    if (!general_ && try_buttons && a_.guide_there()) f.push_back(Foot::Show);
    f.push_back(Foot::Done);
    return f;
}

void next_letters(App& a) {
    SDL_Gamepad* p = SDL_GetGamepadFromID(a.helper_pad());
    set_letters(p, Letters((int(letters_of(p)) + 1) % 6));
    a.save_settings();
    shown(a);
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
    const auto move = [&](int by) { sel = std::clamp(sel + by, 0, n + int(feet().size()) - 1); reveal = true; };
    const auto down = [&] { move(sel < n ? std::min(cols, n - sel) : 1); };
    const auto up = [&] { move(sel < n ? (sel >= cols ? -cols : 0) : sel == n ? -1 : n - 1 - sel); }; // from the buttons below to the last row
    if (d == kKeys) switch (src) {
    case SDL_SCANCODE_UP: up(); break;
    case SDL_SCANCODE_DOWN: down(); break;
    case SDL_SCANCODE_LEFT: move(-1); break;
    case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_TAB: move(1); break;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: pick(sel); break;
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: case SDL_SCANCODE_BACKSPACE: close(); break;
    default: break;
    }
    else switch (menu_button(src, id)) {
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
    const float s = a_.s, in = 24 * s, row = 44 * s, gap = 12 * s;
    const bool split = a_.w < 520 * s && feet().size() > 3;
    const float foot = (split ? 110 : 64) * s;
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
    if (reveal && sel < n) { const float y = sel / cols * row; scroll.to(std::clamp(scroll.at, y + row - view, std::max(0.f, y))); }
    reveal = false;
    scroll.step(a_, top, view, lines * row - view);
    const SDL_Rect clip{int(box.x), int(top), int(bw), int(view)};
    int hit = -1;
    SDL_SetRenderClipRect(a_.r, &clip);
    for (int i = 0; i < n; i++) {
        const SDL_FRect b{pad + (i % cols) * (cw + gap), top + (i / cols) * row - scroll.at, cw, row - 6 * s};
        if (b.y > top + view || b.y + b.h < top) continue;
        const bool on = i == sel, wait = on && waiting > 0, hot = a_.hover(b) && a_.my > top && a_.my < top + view;
        if (on) g.outline(b, 6 * s, 2 * s, wait ? theme.alert : theme.ink, theme.raised); else g.round(b, 6 * s, hot ? theme.raised : theme.sunken);
        if (hot && a_.clicked) hit = i;
        std::string name = rows[i] == kLetterRow ? "" : rows[i] == kSlotMenu ? "Open menu" : rows[i] == kSlotLayout ? "Next screen layout" : slot_name(*game_, rows[i]);
        if (two && rows[i] >= 100) name = "P" + std::to_string(rows[i] / 100) + " " + name;
        const float size = 16 * s, ty = b.y + (b.h - size) / 2, m = 12 * s;
        if (rows[i] == kLetterRow) {
            const std::string t = "Button letters", v = letters_name(SDL_GetGamepadFromID(a_.helper_pad()));
            const float w = g.text(t, b.x + m, ty, size, theme.ink, Weight::SemiBold), room = b.w - 3 * m - w, full = g.text_width(v, 15 * s), small = 15 * s * std::min(1.f, room / full);
            g.text(v, b.x + b.w - m - g.text_width(v, small), ty + (15 * s - small) / 2, small, theme.ink);
            continue;
        }
        const float name_room = b.w * .37f - m, ns = std::clamp(size * name_room / std::max(1.f, g.text_width(name, size, Weight::SemiBold)), 11 * s, size);
        g.text(a_.whole(name, ns, name_room, Weight::SemiBold), b.x + m, b.y + (b.h - ns) / 2, ns, theme.ink, Weight::SemiBold);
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
    // As wide as their words need, on two lines where one is too narrow
    const auto f = feet();
    const auto word = [&](Foot k) -> std::string { return k == Foot::Which ? only_this ? "Applies to: this game" : "Applies to: all games" : k == Foot::Standard ? "Reset controls" : k == Foot::Show ? "Controls guide" : "Done"; };
    for (size_t i = 0; i < f.size();) {
        const size_t end = split ? std::min(f.size(), i + 2) : f.size();
        float all = 0;
        for (size_t k = i; k < end; k++) all += g.text_width(word(f[k]), 15 * s, Weight::SemiBold);
        const float inner = wide - (end - i - 1) * gap, more = std::min(28 * s, (inner - all) / (end - i)), k0 = std::min(1.f, inner / (all + (end - i) * 16 * s)), size = 15 * k0;
        float x = pad;
        for (; i < end; i++) {
            const float w = g.text_width(word(f[i]), size * s, Weight::SemiBold) + (k0 < 1 ? 16 * s * k0 : std::max(16 * s, more));
            if (f[i] == Foot::Done) x = pad + wide - w;
            if (a_.button({x, y0 + bh - foot + 12 * s + (split && i > 1 ? 46 * s : 0), w, 38 * s}, word(f[i]), sel == n + int(i), size)) hit = n + int(i);
            x += w + gap;
        }
    }
    if (hit >= 0) { a_.clicked = false; pick(hit); }
}

Row start_row(App& a) {
    return {Icon::Launch, "Start games from other apps", "", [&a](int) {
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
        a.open_panel({"Start games from other apps", {how, line}, {{"Copy", [&a, line] { a.say(SDL_SetClipboardText(line.c_str()) ? "Copied." : "It could not be copied."); }}, {"Close", [] {}}}, 0});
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

Screens LibraryScreen::screens(bool two) {
    const int k = (a_.dual() ? 0 : 2) + two;
    const auto own = [this] {
        const int own = a_.own_layouts();
        note_ = own == 0 ? "" : own == 1 ? "1 game keeps its own" : std::to_string(own) + " games keep their own";
        shown(a_);
    };
    Screens p{k, two ? 2 : 1, a_.swapped(k), a_.usual[k], [this, k, own](const App::Layout& l) { a_.set_usual(k, l); own(); }};
    p.wide = a_.window_w > a_.window_h;
    p.sizes = !two && p.wide && a_.handheld() && (a_.show_keys || !a_.has_pad());
    p.size = p.now.size;
    if (a_.two()) {
        p.pair = two;
        p.other = a_.usual[two];
        p.choose = [this, two, own](App::Below b) {
            const auto l = App::with_below(two, a_.usual[two], b);
            if (two) a_.usual[1] = l; else a_.set_usual(0, l); // those with two screens have a row of their own
            own();
        };
    }
    return p;
}

std::vector<Row> LibraryScreen::rows() {
    std::vector<Row> r;
    switch (page_) {
    case Page::Main:
        r.push_back(theme_row(a_));
        r.push_back(volume_row(a_));
        r.push_back({Icon::Layout, "Screens & touch", game_name(screens(false), screens(false).now), [this](int) { go(Page::Screens); }, Row::Open, "Screens", {}});
        r.push_back({Icon::Controls, "Controls", "", [this](int) { pushed_.clear(); edit_.start(nullptr); }, Row::Open, "Controls", {}});
        if (a_.guide_there()) { r.push_back(helper_row(a_)); if (a_.at_start != App::AtStart::Never) r.push_back(helper_shuts_row(a_)); }
        r.push_back({Icon::Folder, "Game folders", a_.folders.empty() ? "None" : std::to_string(a_.folders.size()), [this](int) { go(Page::Folders); }, Row::Open, "Games", {}});
        r.push_back({Icon::Import, "Import artwork", "", [this](int) { a_.art_panel(nullptr); }, Row::Open, "Games", {}});
        r.push_back(clock_row(a_));
        r.push_back(start_row(a_));
        if (!a_.games.empty()) r.push_back({Icon::Hints, "Show the tour again", "", [this](int) { leave(); open_ = false; tour_go_again(); }, Row::Do, "", {}});
        r.push_back(updates_row(a_));
        r.push_back(check_row(a_));
        r.push_back(about_row(a_));
        break;
    case Page::Screens: {
        const auto one = screens(false), two = screens(true);
        const auto touch = [&](const Screens& p) {
            if (p.lcd_split() && a_.split_keys) return touch_rows(a_, p, true);
            return touch_rows(a_, p, a_.handheld() && (a_.show_keys || (!p.now.device && !a_.has_pad())));
        };
        const auto t1 = touch(one), t2 = touch(two);
        screens_rows(a_, r, one, &two, {t1.style || t2.style, t1.show || t2.show, t1.names || t2.names}, [this] { a_.swap[0] = a_.swap[1] = !a_.swap[0]; a_.second_dirty = true; a_.redraw(); });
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
    const int id = open_ && page_ != p ? list_.id : 0;
    page_ = p;
    list_ = {};
    list_.sel = sel;
    list_.reveal = true;
    list_.id = id;
    note_.clear();
}

void LibraryScreen::back() {
    a_.save_settings();
    a_.second_dirty = true;
    a_.redraw();
    if (page_ == Page::Main) { open_ = false; return; }
    const char* from = page_ == Page::Screens ? "Screens & touch" : "Game folders";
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

std::string LibraryScreen::page() const { return "list" + (open_ ? " settings" + std::to_string(int(page_)) : "") + (edit_.open ? " controls" : "") + (a_.asks.empty() ? "" : " asks" + std::to_string(a_.asks.size())); }

std::string LibraryScreen::menu_test() {
    std::string out;
    a_.cut.clear();
    open_ = true;
    for (const Page p : {Page::Main, Page::Screens, Page::Folders}) {
        go(p);
        for (int i = 0; i < int(rows().size()); i++) { list_.select(rows(), i); list_.reveal = true; settings_frame(); }
        go(p);
        out += (out.empty() ? "" : "; ") + std::string(p == Page::Main ? "settings " : p == Page::Screens ? "screens " : "folders ")
            + test_rows(list_, [&] { return rows(); }, [&](int way) { settings_event(way > 0 ? SDL_GAMEPAD_BUTTON_DPAD_RIGHT : SDL_GAMEPAD_BUTTON_DPAD_LEFT); list_.reveal = true; settings_frame(); });
    }
    go(Page::Main);
    open_ = false;
    edit_.start(nullptr);
    edit_.frame();
    edit_.leave();
    for (auto& t : a_.cut) out += "; CUT: " + t;
    return out;
}

void LibraryScreen::settings_frame() {
    int way = 1;
    const char* title = page_ == Page::Main ? "Settings" : page_ == Page::Screens ? "Screens & touch" : "Game folders";
    list_.drawing = nullptr;
    if (page_ == Page::Screens) list_.drawing = [this](SDL_FRect b) { // of the kind of game whose row is chosen
        const auto r = rows();
        screens_drawing(a_, screens(list_.sel >= 0 && list_.sel < int(r.size()) && r[size_t(list_.sel)].group == "Two-screen games"), b);
    };
    const int hit = list_.frame(a_, title, note_, false, rows(), way);
    if (hit >= 0) act(hit, way);
    else a_.clicked = false;
}

} // namespace ui
