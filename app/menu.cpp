// The play screen's layouts, its menu, and the row with the names of the buttons.
#include "app.h"
#include <algorithm>
#include <cmath>

namespace ui {
using gw::Action;

// --- layouts -----------------------------------------------------------------

// Units with two screens side by side are treated like those with one when there are two displays: their picture runs
// from one screen to the other, which displays above each other would tear apart.
int PlayScreen::kind() const {
    const bool two = game_.info->layout == gw::Layout::Vertical;
    return a_.dual() ? two : 2 + (game_.info->screen_count > 1);
}

App::Layout PlayScreen::layout() const {
    const auto own = a_.layouts.find(layout_key());
    return own != a_.layouts.end() ? own->second : a_.usual[kind()];
}

void PlayScreen::set_layout(const App::Layout& l) {
    if (l == a_.usual[kind()]) a_.layouts.erase(layout_key()); else a_.layouts[layout_key()] = l;
    release_all();
    a_.save_settings();
    changed();
}

// The first part is the game's own screen, the second what the other one shows.
std::string PlayScreen::layout_name(const App::Layout& l) const {
    const std::string what = l.device ? "Whole device" : game_.info->screen_count > 1 ? "LCDs" : "LCD";
    if (kind() == 0) switch (l.beside) {
    case App::Beside::Guide: return what + " + button guide";
    case App::Beside::Buttons: return what + " + touch buttons";
    case App::Beside::Device: return what + " + whole device";
    case App::Beside::Nothing: return what + " only";
    }
    if (kind() == 1) return what + (l.fill ? ", as large as possible" : ", same size");
    return l.device ? what : what + " only";
}

// Every one differs from the next in one thing.
std::vector<App::Layout> PlayScreen::all_layouts() const {
    using B = App::Beside;
    if (kind() == 0) return {{false, false, B::Guide}, {false, false, B::Device}, {false, false, B::Buttons}, {false, false, B::Nothing}, {true, false, B::Nothing}, {true, false, B::Buttons}, {true, false, B::Guide}};
    if (kind() == 1) return {{true, false, B::Guide}, {false, false, B::Guide}, {false, true, B::Guide}, {true, true, B::Guide}};
    return {{true, false, B::Guide}, {false, false, B::Guide}};
}

int PlayScreen::layout_index() const {
    const auto all = all_layouts();
    const std::string now = layout_name(); // which leaves out what does not matter here
    for (size_t i = 0; i < all.size(); i++) if (layout_name(all[i]) == now) return int(i);
    return 0;
}

void PlayScreen::next_layout() {
    const auto all = all_layouts();
    set_layout(all[size_t(layout_index() + 1) % all.size()]);
    note(layout_name());
}

// A small drawing of the two displays, or the only one.
void PlayScreen::layout_sign(const App::Layout& l, SDL_FRect a, Color ink) {
    auto& g = *a_.g;
    const float t = std::max(1.f, a_.s * 1.3f);
    Color faint = ink;
    faint.a = 110;
    const auto line = [&](SDL_FRect b, Color c) { g.fill({b.x, b.y, b.w, t}, c); g.fill({b.x, b.y + b.h - t, b.w, t}, c); g.fill({b.x, b.y, t, b.h}, c); g.fill({b.x + b.w - t, b.y, t, b.h}, c); };
    const auto mid = [](SDL_FRect b, float w, float h, float y) { return SDL_FRect{b.x + b.w * (1 - w) / 2, b.y + (b.h * (1 - h)) * y, b.w * w, b.h * h}; };
    const auto unit = [&](SDL_FRect b) { line(b, ink); g.fill(mid(b, .5f, .46f, .5f), ink); };
    const int k = kind();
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
    if (k == 1) {
        for (int i : {0, 1}) {
            const auto& d = i ? down : up;
            const auto b = mid(d, l.fill && !i ? .74f : i ? .8f : .54f, .8f, i ? 0 : 1);
            if (l.device) unit(b); else g.fill(b, ink);
        }
        return;
    }
    const auto &game = a_.swapped(k) ? down : up, &other = a_.swapped(k) ? up : down;
    if (l.device) unit(mid(game, .62f, .72f, .5f)); else g.fill(mid(game, .7f, .74f, .5f), ink);
    if (l.beside == App::Beside::Device) unit(mid(other, .72f, .72f, .5f));
    if (l.beside == App::Beside::Guide) for (float y : {.36f, .64f}) { const auto b = mid(other, .6f, 0, y); g.fill({b.x, b.y - t / 2, b.w, t}, ink); }
    if (l.beside == App::Beside::Buttons) for (float x : {.27f, .73f}) { const float r = other.h * .2f; g.round({other.x + other.w * x - r, other.y + other.h / 2 - r, 2 * r, 2 * r}, r, ink); }
}

void PlayScreen::swap_screens() {
    if (!a_.dual()) return;
    a_.swap[kind() == 1] = !a_.swap[kind() == 1];
    release_all();
    a_.save_settings();
    note("Screens swapped");
    changed();
}

void PlayScreen::changed() { a_.second_dirty = true; a_.redraw(); }
void PlayScreen::note(const std::string& text, float seconds) { note_ = text; note_time_ = seconds; changed(); }

// --- the menu ----------------------------------------------------------------

void PlayScreen::menu_open(bool held) {
    release_all();
    menu_ = {};
    menu_.open = true;
    menu_.shut = held; // the finger that opened it must not choose anything when it is lifted
    note_time_ = 0;
    changed();
}

void PlayScreen::menu_close() {
    menu_.open = false;
    release_all();
    a_.save_settings();
    changed();
}

void PlayScreen::menu_go(Page p, int sel) {
    menu_.page = p;
    menu_.sel = sel;
    menu_.scroll = 0;
    menu_.reveal = true;
    menu_.note.clear();
    changed();
}

void PlayScreen::menu_back() {
    if (menu_.page == Page::Main) menu_close();
    else menu_go(Page::Main, menu_.page == Page::Layout ? 1 : a_.dual() ? 3 : 2);
}

std::vector<PlayScreen::Row> PlayScreen::menu_rows() {
    std::vector<Row> r;
    const auto l = layout();
    const int k = kind();
    const auto change = [this](App::Layout n) { set_layout(n); menu_.note.clear(); };
    const auto onoff = [](bool on) { return std::string(on ? "On" : "Off"); };
    switch (menu_.page) {
    case Page::Main:
        r.push_back({"Resume", "", [this](int) { menu_close(); }});
        r.push_back({"Layout", "", [this](int) { menu_go(Page::Layout, layout_index()); }});
        if (a_.dual()) r.push_back({"Swap screens", "", [this](int) { swap_screens(); note_time_ = 0; }});
        r.push_back({"Settings", "", [this](int) { menu_go(Page::Settings); }});
        r.push_back({"Controls", "", [this](int) { edit_ = {}; edit_.open = true; changed(); }});
        r.push_back({"Library", "", [this](int) { closed = true; }});
        break;
    case Page::Layout: {
        const auto all = all_layouts();
        const int now = layout_index();
        for (int i = 0; i < int(all.size()); i++) r.push_back({layout_name(all[i]), i == now ? "In use" : "", [=](int) { change(all[i]); }, false, i});
        const std::string which = k == 0 ? "one-screen games" : k == 1 ? "two-screen games" : k == 2 ? "one-screen games" : "two-screen games";
        r.push_back({"Use for all " + which, "", [=](int) {
            a_.usual[k] = l;
            const std::string end = "/" + std::to_string(k);
            for (auto i = a_.layouts.begin(); i != a_.layouts.end();) i = i->first.size() > 2 && i->first.compare(i->first.size() - 2, 2, end) == 0 ? a_.layouts.erase(i) : std::next(i);
            a_.save_settings();
            menu_.note = "All " + which + " now look like this.";
            changed();
        }});
        r.push_back({"Back", "", [this](int) { menu_back(); }});
        break;
    }
    case Page::Settings:
        r.push_back({"Volume", a_.volume > 0 ? std::to_string(int(std::lround(a_.volume * 100))) + "%" : "Muted", [this](int way) { a_.volume = std::clamp(std::round(a_.volume * 10 + way) / 10, 0.f, 1.f); changed(); }, true});
        r.push_back({"Menus", a_.mode == Mode::Light ? "Light" : a_.mode == Mode::Dark ? "Dark" : "As the system", [this](int) { a_.next_mode(); changed(); }});
        r.push_back({"Around the game", a_.black ? "Black" : "Light or dark, as the menus", [this](int) { a_.black = !a_.black; changed(); }});
        if (k != 0 || unit_below()) r.push_back({"Button guide", onoff(a_.guide[a_.dual()]), [this](int) { a_.guide[a_.dual()] = !a_.guide[a_.dual()]; changed(); }});
#ifdef GW_MOBILE
        r.push_back({"Touch buttons", a_.show_keys ? "Always" : "When needed", [this](int) { a_.show_keys = !a_.show_keys; changed(); }});
#endif
#ifdef GW_MOBILE
        const bool touch = true;
#else
        const bool touch = a_.as_touch || (k == 0 && l.beside == App::Beside::Buttons);
#endif
        if (touch) r.push_back({"Touch buttons look", a_.touch_look == App::TouchLook::Large ? "Large device buttons" : a_.touch_look == App::TouchLook::Panels ? "Device panels" : "Plain", [this](int way) { a_.touch_look = App::TouchLook((int(a_.touch_look) + 3 + way) % 3); changed(); }});
        if (v_ && !busy_ && !unit_busy_) {
            int alike = 0;
            const auto& d = unit_below() && unit_ ? *unit_->data : *v_->data;
            for (auto& v : d.views) alike += is_screen_view(v) == is_screen_view(d.views[d.view]);
            if (alike > 1) r.push_back({"Artwork view", d.views[d.view].name, [this](int) { change_view(); }});
        }
        r.push_back({"Unlit LCD parts", a_.ghost <= 0 ? "Hidden" : a_.ghost < .07f ? "Faint" : "Clear", [this](int way) {
            const int now = a_.ghost <= 0 ? 0 : a_.ghost < .07f ? 1 : 2;
            constexpr float to[] = {0, .04f, .12f};
            a_.ghost = to[(now + 3 + way) % 3];
            changed();
        }});
        if (a_.second.w > 0) r.push_back({"Displays", a_.one_screen ? "Only one" : "Both", [this](int) { a_.one_screen = !a_.one_screen; release_all(); changed(); }});
        if (k == 1 && !l.fill) r.push_back({"Match size of the lower half", std::to_string(int(std::lround(a_.match * 100))) + "%", [this](int way) { a_.match = std::clamp(std::round(a_.match * 100 + way) / 100, .7f, 1.4f); changed(); }, true});
        if (!rom_note_.empty()) r.push_back({rom_note_.substr(0, rom_note_.find(' ')), "Not the usual dump", [this](int) { a_.open_panel({"About this game's files", {rom_note_ + "."}, {{"Close", [] {}}}, 0}); changed(); }});
        r.push_back({"Import artwork", "", [this](int) { a_.art_panel(a_.entry(game_.info->id)); changed(); }});
        r.push_back({"Look for updates", a_.update_auto ? "Once a day" : "Off", [this](int) { a_.update_auto = !a_.update_auto; changed(); }});
        r.push_back({"Check for updates", kVersion, [this](int) { a_.check_updates(true); changed(); }});
        r.push_back({"Back", "", [this](int) { menu_back(); }});
        break;
    }
    return r;
}

void PlayScreen::menu_move(int by) {
    const int n = int(menu_rows().size());
    menu_.sel = (menu_.sel + by + n) % n;
    menu_.reveal = true;
    changed();
}

void PlayScreen::menu_act(int row, int way) {
    auto rows = menu_rows();
    if (row < 0 || row >= int(rows.size())) return;
    const auto page = menu_.page;
    menu_.sel = row;
    rows[row].act(way);
    if (menu_.page == page) menu_.sel = std::min(menu_.sel, int(menu_rows().size()) - 1);
    changed();
}

bool PlayScreen::menu_event(const SDL_Event& e) {
    const auto sideways = [&](int way) {
        const auto rows = menu_rows();
        if (menu_.sel < int(rows.size()) && !rows[menu_.sel].value.empty() && rows[menu_.sel].layout < 0) menu_act(menu_.sel, way);
    };
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
        switch (e.key.scancode) {
        case SDL_SCANCODE_UP: menu_move(-1); break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_TAB: menu_move(1); break;
        case SDL_SCANCODE_LEFT: sideways(-1); break;
        case SDL_SCANCODE_RIGHT: sideways(1); break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: if (!e.key.repeat) menu_act(menu_.sel, 1); break;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: if (!e.key.repeat) menu_back(); break;
        default: if (!e.key.repeat && a_.controls.bound(*game_.info, kKeys, kSlotMenu, e.key.scancode)) menu_close();
        }
        return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        a_.last_pad = e.gbutton.which;
        switch (e.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: menu_move(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: menu_move(1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: sideways(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: sideways(1); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: menu_act(menu_.sel, 1); break;
        case SDL_GAMEPAD_BUTTON_EAST: menu_back(); break;
        default: if (a_.controls.bound(*game_.info, kPad, kSlotMenu, e.gbutton.button)) menu_close();
        }
        return true;
    case SDL_EVENT_MOUSE_WHEEL: menu_.scroll -= e.wheel.y * 30 * a_.s; changed(); return true;
    case SDL_EVENT_TEXT_INPUT: case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: return true; // drawn and checked in menu_frame()
    }
    return false; // releases, and what the system reports
}

void PlayScreen::menu_frame() {
    auto& g = *a_.g;
    const float s = a_.s, row = 42 * s, pad = 14 * s;
    const auto rows = menu_rows();
    const int n = int(rows.size());
    const float bw = std::min(460 * s, a_.w - 24 * s), head = 62 * s, bh = std::min(head + n * row + pad, a_.h - 20 * s), view = bh - head - pad;
    const SDL_FRect b{std::round((a_.w - bw) / 2), std::round((a_.h - bh) / 2), bw, bh};
    g.outline(b, 14 * s, std::max(1.f, 1.5f * s), theme.ink, theme.back);
    // the title, beside a pause sign where the game itself has none
    float x = b.x + pad + 8 * s;
    if (!a_.dual()) { for (int i : {0, 1}) g.round({x + i * 9 * s, b.y + 20 * s, 5 * s, 20 * s}, 1.5f * s, theme.ink); x += 26 * s; }
    const std::string title = menu_.page == Page::Main ? "Paused" : menu_.page == Page::Layout ? "Layout" : "Settings";
    const float tw = g.text(title, x, b.y + 19 * s, 22 * s, theme.ink, Weight::SemiBold);
    (void)tw;
    const float after = x + g.text_width(title, 22 * s, Weight::SemiBold) + 14 * s, room = b.x + bw - pad - 8 * s - after;
    const std::string side = g.fit(!menu_.note.empty() ? menu_.note : std::string(game_.info->title), 15 * s, room);
    g.text(side, b.x + bw - pad - 8 * s - g.text_width(side, 15 * s), b.y + 24 * s, 15 * s, theme.soft);
    const float top = b.y + head;
    if (menu_.reveal) { menu_.scroll = std::clamp(menu_.scroll, menu_.sel * row + row - view, menu_.sel * row); menu_.reveal = false; }
    if (a_.pressed && a_.my > top && a_.my < top + view) { if (menu_.drag >= 0) menu_.scroll -= a_.my - menu_.drag; menu_.drag = a_.my; } else menu_.drag = -1;
    menu_.scroll = std::clamp(menu_.scroll, 0.f, std::max(0.f, n * row - view));
    const bool shut = menu_.shut;
    if (shut && !a_.pressed) menu_.shut = false;
    int hit = -1, way = 1;
    const SDL_Rect clip{int(b.x), int(top), int(bw), int(view + 1)};
    SDL_SetRenderClipRect(a_.r, &clip);
    for (int i = 0; i < n; i++) {
        const SDL_FRect c{b.x + pad, top + i * row - menu_.scroll, bw - 2 * pad, row - 5 * s};
        if (c.y + c.h < top || c.y > top + view) continue;
        const bool on = i == menu_.sel, hot = a_.hover(c) && a_.my > top && a_.my < top + view;
        g.round(c, 8 * s, on ? theme.ink : hot ? theme.raised : theme.back);
        const Color ink = on ? theme.back : theme.ink, soft = on ? theme.back : theme.soft;
        const float size = 17 * s, ty = c.y + (c.h - size) / 2, in = 12 * s;
        const float name = g.text_width(rows[i].text, size, Weight::SemiBold), sign = rows[i].layout < 0 ? 0 : 52 * s;
        if (sign > 0) layout_sign(all_layouts()[size_t(rows[i].layout)], {c.x + in, c.y + 3 * s, 38 * s, c.h - 6 * s}, ink);
        g.text(g.fit(rows[i].text, size, c.w - 2 * in - sign, Weight::SemiBold), c.x + in + sign, ty, size, ink, Weight::SemiBold);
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
                const std::string v = g.fit(rows[i].value, size, c.w - 3 * in - sign - name);
                g.text(v, right - g.text_width(v, size), ty, size, soft);
            }
        }
        if (hot && a_.clicked && !shut) hit = i;
    }
    SDL_SetRenderClipRect(a_.r, nullptr);
    if (n * row > view + 1) { // there is more
        const float all = n * row, bar = view * view / all;
        g.round({b.x + bw - 8 * s, top + menu_.scroll / all * view, 3 * s, bar}, 1.5f * s, theme.soft);
    }
    if (hit >= 0) { a_.clicked = false; menu_act(hit, way); }
    else if (shut) a_.clicked = false;
}

void PlayScreen::pause_sign(SDL_FRect area) {
    const float s = a_.s, h = 84 * s, w = 24 * s, gap = 20 * s, x = std::round(area.x + area.w / 2 - gap / 2 - w), y = std::round(area.y + (area.h - h) / 2);
    a_.g->round({x - 34 * s, y - 32 * s, 2 * w + gap + 68 * s, h + 64 * s}, 30 * s, {0, 0, 0, 150});
    for (int i : {0, 1}) a_.g->round({x + i * (w + gap), y, w, h}, 6 * s, {236, 240, 230, 235});
}

// Three short lines in a corner.
void PlayScreen::menu_button(float alpha) {
    const float s = a_.s;
    const auto b = menu_box();
    const bool hot = a_.hover(b);
    const auto with = [&](Color c, float k) { c.a = uint8_t(255 * k); return c; };
    a_.g->round(b, 8 * s, with(theme.back, alpha * .7f));
    for (int i = 0; i < 3; i++) a_.g->round({b.x + 11 * s, b.y + (11 + i * 6) * s, 18 * s, 2 * s}, s, with(theme.ink, hot ? 1 : alpha));
    if (hot && a_.clicked) { a_.clicked = false; menu_open(); }
}

// --- the names of the buttons ------------------------------------------------

bool PlayScreen::guide_shown() const { return kind() == 0 && !unit_below() ? layout().beside == App::Beside::Guide : a_.guide[a_.dual()]; }

std::vector<PlayScreen::Hint> PlayScreen::hints() const {
    const auto& g = *game_.info;
#ifdef GW_MOBILE
    const Device dev = a_.last_pad || !SDL_HasKeyboard() ? kPad : kKeys;
#else
    const Device dev = a_.last_pad ? kPad : kKeys; // whichever was used last
#endif
    const auto bound = a_.controls.all(g, dev);
    const auto first = [&](int slot) { const auto b = bound.find(dev == kPad && slot >= 100 ? slot % 100 : slot); return b == bound.end() || b->second.empty() ? -1 : b->second[0]; };
    std::vector<Hint> out;
    const bool two = two_player(g);
    std::vector<int> slots;
    for (int s : slots_of(g)) if (!(two && dev == kPad && s >= 200) && s % 100 != int(Action::Alarm) && s % 100 != int(Action::Acl)) slots.push_back(s); // both controllers are alike
    // Directions on the matching four buttons are one thing
    std::set<int> done;
    for (const int player : {0, 1, 2}) {
        const int base = player * 100;
        const int pads[] = {SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
        const int arrows[] = {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT}, letters[] = {SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D};
        const Action acts[] = {Action::Up, Action::Down, Action::Left, Action::Right};
        const char* plain[] = {"Up", "Down", "Left", "Right"};
        for (const int* set : {dev == kPad ? pads : arrows, dev == kPad ? pads : letters}) {
            std::vector<int> found;
            bool all = true;
            for (int i = 0; i < 4; i++) {
                const int s = base + int(acts[i]);
                if (std::find(slots.begin(), slots.end(), s) == slots.end() || slot_name(g, s) != plain[i]) continue; // others keep a name of their own
                found.push_back(s);
                all &= first(s) == set[i];
            }
            if (found.size() < 2 || !all || done.count(found[0])) continue;
            done.insert(found.begin(), found.end());
            const std::string who = two && dev == kKeys ? "P" + std::to_string(player) + " " : "";
            out.push_back({dev == kPad ? "D-pad" : set == letters ? found.size() == 4 ? "WASD" : first(found[0]) == SDL_SCANCODE_A ? "A D" : "W S" : "Arrows", who + pad_name(g)});
        }
    }
    for (int s : slots) {
        if (done.count(s)) continue;
        std::string name = slot_name(g, s);
        if (two && dev == kKeys && s >= 100) name = "P" + std::to_string(s / 100) + " " + name;
        if (const int b = first(s); b >= 0) out.push_back({source_name(dev, b, a_.pad()), name});
    }
    if (dev == kPad) { if (const int b = first(kSlotMenu); b >= 0) out.push_back({source_name(dev, b, a_.pad()), "Menu"}); }
    else out.push_back({"Esc", "Menu"});
    return out;
}

float PlayScreen::names_dpi() const {
    if (a_.second.w <= 0) return 0;
    return !a_.dual() || a_.swapped(kind()) ? a_.second.main_dpi : a_.second.dpi;
}

// As few rows as possible, and those about equally long.
PlayScreen::Guide PlayScreen::guide_rows(const std::vector<Hint>& items, float size, float width, int most) const {
    auto& g = *a_.g;
    const size_t n = items.size();
    std::vector<float> to(n + 1, 0);
    for (size_t i = 0; i < n; i++) to[i + 1] = to[i] + g.text_width(items[i].key, size, Weight::SemiBold) + g.text_width(items[i].text, size) + size * 3.1f;
    const auto wide = [&](size_t a, size_t z) { return to[z] - to[a] - size * 1.4f; };
    Guide best;
    std::vector<float> least(n + 1, 0); // the longest row, for the items from i on in `rows` rows
    std::vector<std::vector<size_t>> cut;
    for (int rows = 1; rows <= std::min(most, int(n)); rows++) {
        std::vector<float> now(n + 1, 1e9f);
        cut.emplace_back(n + 1, n);
        for (size_t i = 0; i < n; i++) {
            if (rows == 1) { now[i] = wide(i, n); continue; }
            for (size_t c = i + 1; c < n; c++) if (const float w = std::max(wide(i, c), least[c]); w < now[i]) { now[i] = w; cut.back()[i] = c; }
        }
        least = now;
        if (least[0] > width) continue;
        size_t at = 0;
        for (int r = rows - 1; r >= 0; r--) { const size_t end = cut[size_t(r)][at]; best.rows.emplace_back(items.begin() + std::ptrdiff_t(at), items.begin() + std::ptrdiff_t(end)); at = end; }
        best.size = size;
        best.height = rows * size * 1.9f + (rows - 1) * size * .8f;
        break;
    }
    return best;
}

PlayScreen::Guide PlayScreen::guide(float width, float scale, float height) const {
    const auto items = hints();
    for (float size = points(10, 21 * scale);; size *= .95f) if (auto d = guide_rows(items, size, width, 4); (d.size > 0 && d.height <= height) || size < 4) return d;
}

// Large enough to read in the hand, unless the picture would become noticeably smaller for it.
PlayScreen::Guide PlayScreen::guide_under(float width, float scale, float height, float free) const {
    const auto items = hints();
    Guide small;
    for (float size = 15 * scale; small.size <= 0 && size > 4; size *= .95f) small = guide_rows(items, size, width, 2);
    const float room = std::max(free, small.height + height * .03f);
    for (float size = points(7, 15 * scale); size > small.size; size *= .95f) if (auto d = guide_rows(items, size, width, 3); d.size > 0 && d.height <= room) return d;
    return small;
}

void PlayScreen::draw_guide(const Guide& d, SDL_FRect area) {
    auto& g = *a_.g;
    const float size = d.size, h = size * 1.9f;
    float y = std::round(area.y + (area.h - d.height) / 2);
    for (auto& row : d.rows) {
        float w = -size * 1.4f;
        for (auto& i : row) w += g.text_width(i.key, size, Weight::SemiBold) + g.text_width(i.text, size) + size * 3.1f;
        float x = std::round(area.x + (area.w - w) / 2);
        for (auto& i : row) {
            const float kw = g.text_width(i.key, size, Weight::SemiBold) + size * 1.1f;
            g.outline({x, y, kw, h}, size * .4f, std::max(1.f, size * .07f), theme.soft, theme.back);
            g.text(i.key, x + size * .55f, y + (h - size) / 2, size, theme.ink, Weight::SemiBold);
            x += kw + size * .6f;
            g.text(i.text, x, y + (h - size) / 2, size, theme.soft);
            x += g.text_width(i.text, size) + size * 1.4f;
        }
        y += h + size * .8f;
    }
}

} // namespace ui
