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

int RowList::frame(App& a_, const std::string& title, const std::string& beside, bool pause, const std::vector<Row>& rows, int& way) {
    auto& g = *a_.g;
    const float s = a_.s, row = 42 * s, pad = 14 * s;
    const int n = int(rows.size());
    const float bw = std::min(460 * s, a_.w - 24 * s), head = 62 * s, bh = std::min(head + n * row + pad, a_.h - 20 * s), view = bh - head - pad;
    const SDL_FRect b{std::round((a_.w - bw) / 2), std::round((a_.h - bh) / 2), bw, bh};
    g.outline(b, 14 * s, std::max(1.f, 1.5f * s), theme.ink, theme.back);
    // the title, beside a pause sign where the game itself has none
    float x = b.x + pad + 8 * s;
    if (pause) { for (int i : {0, 1}) g.round({x + i * 9 * s, b.y + 20 * s, 5 * s, 20 * s}, 1.5f * s, theme.ink); x += 26 * s; }
    g.text(title, x, b.y + 19 * s, 22 * s, theme.ink, Weight::SemiBold);
    const float after = x + g.text_width(title, 22 * s, Weight::SemiBold) + 14 * s, room = b.x + bw - pad - 8 * s - after;
    const std::string side = g.fit(beside, 15 * s, room);
    g.text(side, b.x + bw - pad - 8 * s - g.text_width(side, 15 * s), b.y + 24 * s, 15 * s, theme.soft);
    const float top = b.y + head;
    if (reveal) { scroll = std::clamp(scroll, sel * row + row - view, sel * row); reveal = false; }
    if (a_.pressed && a_.my > top && a_.my < top + view) { if (drag >= 0) scroll -= a_.my - drag; drag = a_.my; } else drag = -1;
    scroll = std::clamp(scroll, 0.f, std::max(0.f, n * row - view));
    const bool held = shut;
    if (held && !a_.pressed) shut = false;
    int hit = -1;
    way = 1;
    const SDL_Rect clip{int(b.x), int(top), int(bw), int(view + 1)};
    SDL_SetRenderClipRect(a_.r, &clip);
    for (int i = 0; i < n; i++) {
        const SDL_FRect c{b.x + pad, top + i * row - scroll, bw - 2 * pad, row - 5 * s};
        if (c.y + c.h < top || c.y > top + view) continue;
        const bool on = i == sel, hot = a_.hover(c) && a_.my > top && a_.my < top + view;
        g.round(c, 8 * s, on ? theme.ink : hot ? theme.raised : theme.back);
        const Color ink = on ? theme.back : theme.ink, soft = on ? theme.back : theme.soft;
        const float size = 17 * s, ty = c.y + (c.h - size) / 2, in = 12 * s;
        const float name = g.text_width(rows[i].text, size, Weight::SemiBold), mark = rows[i].sign ? 52 * s : 0;
        if (mark > 0) rows[i].sign({c.x + in, c.y + 3 * s, 38 * s, c.h - 6 * s}, ink);
        g.text(g.fit(rows[i].text, size, c.w - 2 * in - mark, Weight::SemiBold), c.x + in + mark, ty, size, ink, Weight::SemiBold);
        if (!rows[i].value.empty()) {
            float right = c.x + c.w - in;
            const float each = 34 * s;
            if (rows[i].steps) { // - 70% +
                const float gx = right - each / 2 - 5 * s, my = c.y + c.h / 2, line = 2 * s;
                g.fill({gx, my - line / 2, 10 * s, line}, ink); g.fill({gx + 5 * s - line / 2, my - 5 * s, line, 10 * s}, ink);
                right -= each;
                const float vw = std::max(54 * s, g.text_width(rows[i].value, size));
                g.text(rows[i].value, right - vw / 2 - g.text_width(rows[i].value, size) / 2, ty, size, soft);
                g.fill({right - vw - each / 2 - 5 * s, my - line / 2, 10 * s, line}, ink);
                if (hot && a_.mx < right - vw / 2) way = -1;
            } else {
                const std::string v = g.fit(rows[i].value, size, c.w - 3 * in - mark - name);
                g.text(v, right - g.text_width(v, size), ty, size, soft);
            }
        }
        if (hot && a_.clicked && !held) hit = i;
    }
    SDL_SetRenderClipRect(a_.r, nullptr);
    if (n * row > view + 1) { // there is more
        const float all = n * row, bar = view * view / all;
        g.round({b.x + bw - 8 * s, top + scroll / all * view, 3 * s, bar}, 1.5f * s, theme.soft);
    }
    if (hit >= 0 || held) a_.clicked = false;
    return hit;
}

// --- rows --------------------------------------------------------------------

static void shown(App& a) { a.second_dirty = true; a.redraw(); }

Row volume_row(App& a) { return {"Volume", a.volume > 0 ? std::to_string(int(std::lround(a.volume * 100))) + "%" : "Muted", [&a](int way) { a.volume = std::clamp(std::round(a.volume * 10 + way) / 10, 0.f, 1.f); shown(a); }, true, {}}; }
Row menus_row(App& a) { return {"Menus", a.mode == Mode::Light ? "Light" : a.mode == Mode::Dark ? "Dark" : "As the system", [&a](int) { a.next_mode(); shown(a); }, false, {}}; }
Row around_row(App& a) { return {"Around the game", a.black ? "Black" : "Light or dark, as the menus", [&a](int) { a.black = !a.black; shown(a); }, false, {}}; }
Row guide_row(App& a) { return {"Button guide", a.guide[a.dual()] ? "On" : "Off", [&a](int) { a.guide[a.dual()] = !a.guide[a.dual()]; shown(a); }, false, {}}; }
Row touch_row(App& a) { return {"Touch buttons", a.show_keys ? "Always" : "When needed", [&a](int) { a.show_keys = !a.show_keys; shown(a); }, false, {}}; }
Row look_row(App& a) { return {"Touch buttons look", a.touch_look == App::TouchLook::Unit ? "Device controller" : a.touch_look == App::TouchLook::Panels ? "Device panels" : "Plain", [&a](int way) { a.touch_look = App::TouchLook((int(a.touch_look) + 3 + way) % 3); shown(a); }, false, {}}; }
Row unlit_row(App& a) {
    return {"Unlit LCD parts", a.ghost <= 0 ? "Hidden" : a.ghost < .07f ? "Faint" : "Clear", [&a](int way) {
        const int now = a.ghost <= 0 ? 0 : a.ghost < .07f ? 1 : 2;
        constexpr float to[] = {0, .04f, .12f};
        a.ghost = to[(now + 3 + way) % 3];
        shown(a);
    }, false, {}};
}
Row displays_row(App& a) { return {"Displays", a.one_screen ? "Only one" : "Both", [&a](int) { a.one_screen = !a.one_screen; shown(a); }, false, {}}; }
Row updates_row(App& a) { return {"Look for updates", a.update_auto ? "Once a day" : "Off", [&a](int) { a.update_auto = !a.update_auto; shown(a); }, false, {}}; }
Row check_row(App& a) { return {"Check for updates", kVersion, [&a](int) { a.check_updates(true); shown(a); }, false, {}}; }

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
    const float s = a_.s, pad = 24 * s, foot = 64 * s, row = 44 * s, gap = 12 * s;
    const auto rows = this->rows();
    const int n = int(rows.size());
    const bool two = two_player(*game_);
    g.text(g.fit(general_ ? std::string("Controls for all games") : "Controls for " + std::string(game_->title), 24 * s, a_.w - 2 * pad, Weight::SemiBold), pad, 16 * s, 24 * s, theme.ink, Weight::SemiBold);
    std::string help = note;
    if (waiting > 0) help = "Press a key or controller button for \"" + slot_name(*game_, rows[sel]) + "\" (" + std::to_string(int(std::ceil(waiting))) + ")";
    else if (help.empty()) help = a_.pad() ? "Choose a line, then press the button you want." : "Choose a line, then press the key you want. You can also connect a controller.";
    g.text(g.fit(help, 16 * s, a_.w - 2 * pad), pad, 48 * s, 16 * s, waiting > 0 ? theme.alert : theme.soft, waiting > 0 ? Weight::SemiBold : Weight::Medium);
    const float top = 100 * s, view = a_.h - top - foot;
    cols = a_.w > 860 * s ? 2 : 1;
    const float cw = (a_.w - 2 * pad - gap * (cols - 1)) / cols;
    const int lines = (n + cols - 1) / cols;
    for (int c = 0; c < cols; c++) {
        const float x = pad + c * (cw + gap) + cw * .38f;
        float next = x;
#ifdef GW_MOBILE
        const bool keys = SDL_HasKeyboard();
#else
        const bool keys = true;
#endif
        if (keys) { g.text("Keyboard", x, 78 * s, 14 * s, theme.soft); next += cw * .24f; }
        g.text("Controller", next, 78 * s, 14 * s, theme.soft);
    }
    if (reveal && sel < n) { const float y = sel / cols * row; scroll = std::clamp(scroll, y + row - view, std::max(0.f, y)); }
    reveal = false;
    if (a_.pressed && a_.my > top && a_.my < top + view) { if (drag >= 0) scroll -= a_.my - drag; drag = a_.my; } else drag = -1;
    scroll = std::clamp(scroll, 0.f, std::max(0.f, lines * row - view));
    const SDL_Rect clip{0, int(top), int(a_.w), int(view)};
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
            const float w = b.x + b.w - m - x, use = d == kKeys ? b.w * .24f : w;
            const float full = g.text_width(t, 15 * s), size = full > use - 8 * s ? std::max(11 * s, 14.4f * s * (use - 8 * s) / full) : 15 * s; // long lists a little smaller
            g.text(g.fit(t.empty() ? "-" : t, size, use - 8 * s), x, ty + (15 * s - size) / 2, size, d == kPad && !a_.pad() ? theme.soft : theme.ink);
            x += use;
        }
    }
    SDL_SetRenderClipRect(a_.r, nullptr);
    const std::string text[] = {only_this ? "For: this game" : "For: all games", "Standard controls", "Done"};
    const float bw = std::min(190 * s, (a_.w - 2 * pad - 2 * gap) / 3), y = a_.h - foot + 12 * s;
    for (int i = general_ ? 1 : 0; i < 3; i++) if (a_.button({i == 2 ? a_.w - pad - bw : pad + (i - general_) * (bw + gap), y, bw, 38 * s}, text[i], sel == n + i)) hit = n + i;
    if (hit >= 0) { a_.clicked = false; pick(hit); }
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
        r.push_back(volume_row(a_));
        r.push_back(menus_row(a_));
        r.push_back(around_row(a_));
        r.push_back({"One-screen games", layout_name(one, false, a_.usual[one]), [this](int) { go(Page::One); }, false, {}});
        r.push_back({"Two-screen games", layout_name(two, true, a_.usual[two]), [this](int) { go(Page::Two); }, false, {}});
        r.push_back(guide_row(a_));
#ifdef GW_MOBILE
        r.push_back(touch_row(a_));
        r.push_back(look_row(a_));
#else
        if (a_.as_touch || a_.dual()) r.push_back(look_row(a_));
#endif
        r.push_back(unlit_row(a_));
        if (a_.second.w > 0) r.push_back(displays_row(a_));
        r.push_back({"Controls", "", [this](int) { pushed_.clear(); edit_.start(nullptr); }, false, {}});
        r.push_back({"Import artwork", "", [this](int) { a_.art_panel(nullptr); }, false, {}});
        r.push_back({"Game folders", a_.folders.empty() ? "None" : std::to_string(a_.folders.size()), [this](int) { go(Page::Folders); }, false, {}});
        r.push_back(updates_row(a_));
        r.push_back(check_row(a_));
        break;
    case Page::One: case Page::Two: {
        const int k = page_ == Page::One ? one : two;
        auto all = layouts_of(k);
        if (k == 1) all.insert(all.begin(), {false, false, App::Beside::Buttons, App::Place::Best});
        for (auto& l : all) r.push_back({layout_name(k, page_ == Page::Two, l), layout_name(k, page_ == Page::Two, l) == layout_name(k, page_ == Page::Two, a_.usual[k]) ? "In use" : "", [this, k, l](int) {
            a_.usual[k] = l;
            const std::string end = "/" + std::to_string(k);
            int own = 0;
            for (auto& [who, x] : a_.layouts) own += who.size() > 2 && who.compare(who.size() - 2, 2, end) == 0;
            note_ = own == 0 ? "" : own == 1 ? "1 game keeps its own" : std::to_string(own) + " games keep their own";
        }, false, [this, k, l](SDL_FRect b, Color ink) { layout_sign(a_, k, l, b, ink); }});
        break;
    }
    case Page::Folders:
        for (auto& f : a_.folders) r.push_back({folder_name(f), "Remove", [this, f](int) {
            a_.open_panel({"Remove " + folder_name(f) + "?", {"Its games leave the library. The folder and your files stay as they are."}, {{"Remove from the library", [this, f] { a_.remove_folder(f); }}, {"Cancel", [] {}}}, 1});
        }, false, {}});
        r.push_back({"Add a folder", "", [this](int) { a_.message.clear(); open_folder_dialog(a_); }, false, {}});
        break;
    }
    r.push_back({"Back", "", [this](int) { back(); }, false, {}});
    return r;
}

void LibraryScreen::go(Page p, int sel) {
    const bool shut = list_.shut;
    page_ = p;
    list_ = {};
    list_.sel = sel;
    list_.reveal = true;
    list_.shut = shut;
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
    const auto r = rows();
    for (int i = 0; i < int(r.size()); i++) if (r[size_t(i)].text == from) list_.sel = i;
}

void LibraryScreen::act(int row, int way) {
    const auto r = rows();
    if (row < 0 || row >= int(r.size())) return;
    list_.sel = row;
    r[size_t(row)].act(way);
    list_.sel = std::clamp(list_.sel, 0, int(rows().size()) - 1);
    a_.save_settings();
    a_.redraw();
}

void LibraryScreen::settings_event(int key) {
    const auto r = rows();
    const int n = int(r.size());
    const auto move = [&](int by) { list_.sel = (list_.sel + by + n) % n; list_.reveal = true; };
    const auto sideways = [&](int way) { const auto& x = r[size_t(std::clamp(list_.sel, 0, n - 1))]; if (!x.value.empty() && !x.sign && (page_ == Page::Main && x.text != "One-screen games" && x.text != "Two-screen games" && x.text != "Game folders" && x.text != "Check for updates")) act(list_.sel, way); };
    switch (key) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: move(-1); break;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: move(1); break;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: sideways(-1); break;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: sideways(1); break;
    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: act(list_.sel, 1); break;
    case SDL_GAMEPAD_BUTTON_EAST: back(); break;
    default: break;
    }
}

void LibraryScreen::settings_frame() {
    int way = 1;
    const char* title = page_ == Page::Main ? "Settings" : page_ == Page::One ? "One-screen games" : page_ == Page::Two ? "Two-screen games" : "Game folders";
    const int hit = list_.frame(a_, title, note_.empty() && page_ == Page::Main ? "Crystal32 " + std::string(kVersion) : note_, false, rows(), way);
    if (hit >= 0) act(hit, way);
    else if (a_.clicked && !list_.shut) a_.clicked = false;
}

} // namespace ui
