// The play screen's layouts, its menu, and the row with the names of the buttons.
#include "app.h"
#include <algorithm>
#include <cmath>

namespace ui {
using gw::Action;

// --- layouts -----------------------------------------------------------------

// Units with two screens side by side are treated like those with one when there are two displays: their picture runs
// from one screen to the other, which displays above each other would tear apart.
App::Layout PlayScreen::usual_layout() const {
    return a_.usual[kind_now()];
}

App::Layout PlayScreen::chosen_layout() const {
    const auto own = a_.layouts.find(layout_key());
    return own != a_.layouts.end() ? own->second : usual_layout();
}

App::Layout PlayScreen::pair_layout() const {
    const auto own = a_.layouts.find(std::string(game_.info->id) + "/" + std::to_string(pair_kind()));
    return own != a_.layouts.end() ? own->second : a_.usual[pair_kind()];
}

void PlayScreen::choose_below(App::Below b) {
    const int k = pair_kind();
    const auto l = App::with_below(k, pair_layout(), b);
    const std::string key = std::string(game_.info->id) + "/" + std::to_string(k);
    if (l == a_.usual[k]) a_.layouts.erase(key); else a_.layouts[key] = l;
    release_all();
    a_.save_settings();
    menu_.note = game_.art.empty() && b == App::Below::Device ? "No artwork of this device" : "";
    changed();
}

Screens PlayScreen::screens() {
    Screens p{kind_now(), game_.info->screen_count, a_.swapped(kind_now()), chosen_layout(), [this](const App::Layout& l) {
        set_layout(l);
        menu_.note = game_.art.empty() && (l.device || l.around || (kind_now() < 2 && l.beside == App::Beside::Device)) ? "No artwork of this device" : "";
    }};
    p.framed = kind_now() != 2 || !touch_now(false);
    p.across = pair_kind() == 0;
    p.wide = a_.window_w > a_.window_h;
    p.size = sideways_size(p.now);
    p.sizes = p.size > 0 && two_ < 2 && p.wide && !p.framed;
    if (a_.two()) { p.pair = pair_kind(); p.other = pair_layout(); p.choose = [this](App::Below b) { choose_below(b); }; }
    return p;
}

void PlayScreen::set_layout(const App::Layout& l) {
    if (l == usual_layout()) a_.layouts.erase(layout_key()); else a_.layouts[layout_key()] = l;
    release_all();
    a_.save_settings();
    changed();
}

void PlayScreen::next_layout() {
    auto p = screens();
    next_game_layout(p, 1);
    set_layout(p.now);
    note(game_name(p, p.now));
}

void PlayScreen::swap_screens() {
    if (!a_.dual()) return;
    a_.swap[0] = a_.swap[1] = !a_.swap[0];
    release_all();
    a_.save_settings();
    note("Screens swapped");
    changed();
}

void PlayScreen::changed() { a_.second_dirty = true; a_.redraw(); }
void PlayScreen::note(const std::string& text, float seconds) { note_ = text; note_time_ = seconds; changed(); }

// --- the menu ----------------------------------------------------------------

void PlayScreen::menu_open() {
    release_all();
    menu_ = {};
    menu_.open = true;
    note_time_ = 0;
    changed();
}

void PlayScreen::menu_close() {
    menu_.open = false;
    release_all();
    a_.save_settings();
    changed();
}

void PlayScreen::menu_go(Page p, const std::string& row) {
    menu_.page = p;
    menu_.list.sel = 0;
    menu_.list.on = row;
    menu_.list.scroll.to(0);
    menu_.list.reveal = true;
    menu_.note.clear();
    changed();
}

void PlayScreen::menu_back() {
    if (menu_.page == Page::Main) menu_close();
    else menu_go(Page::Main, menu_.page == Page::Screens ? "Screens & touch" : "Settings");
}

void PlayScreen::leave() {
    if (edit_.open && !edit_.leave()) return;
    menu_close();
}

void PlayScreen::to_start() {
    menu_close();
    if (!run_) return;
    run_->to_start();
    players(0);
    starting_ = 0; // see tick()
    a_.mark("restarting");
}

// Time and Alarm from the menu. On the unit they do nothing during a round, or end it: that is said, or asked first.
// The buttons of the unit itself stay as they are.
void PlayScreen::menu_press(int input) {
    if (!run_) return;
    const bool time = game_.info->inputs[input].action == Action::Time;
    auto what = Press::Free;
    const auto s = run_->save();
    if (auto* m = base_->data->trial.get(); m && s.size() > 12 && m->restore({s.begin() + 12, s.end()})) what = try_press(*m, game_.info->inputs[input].action);
    if (what == Press::EndsRound) {
        note_time_ = 0;
        App::Panel p;
        p.title = time ? "Show the clock?" : "Set the alarm?";
        p.lines = {"This ends your round."};
        p.choices = {{time ? "Show clock" : "Set alarm", [this, input] { menu_close(); tap(input); }}, {"Keep playing", [this] { menu_close(); }}};
        p.sel = 1;
        a_.open_panel(std::move(p));
        changed();
        return;
    }
    menu_close();
    if (what == Press::Nothing) note(time ? "This game shows its clock only between rounds" : "The alarm can only be set between rounds", 3);
    else tap(input);
}

void PlayScreen::reset() {
    if (!run_) return;
    run_->reset();
    starting_ = -1;
    players(0);
    save_state();
    if (menu_.open) menu_close();
    note("High score erased");
}

void PlayScreen::ask_reset() {
    if (!run_) return;
    release_all(); // nothing stays pressed behind the question
    note_time_ = 0;
    App::Panel p;
    p.title = "Erase the high score?";
    p.erases = true;
    p.lines = {std::string(game_.info->title) + " loses its high score" + (a_.follow_clock() ? " and its alarm" : ", its alarm and the time on its clock") + ", and the game ends. This is the ACL button of the unit. It cannot be undone.",
        "To keep them, choose Restart game in the menu instead."};
    p.choices = {{"Erase", [this] { reset(); }}, {"Cancel", [] {}}};
    p.sel = 1;
    a_.open_panel(std::move(p));
    changed();
}

std::vector<Row> PlayScreen::menu_rows() {
    std::vector<Row> r;
    const auto l = shown_layout(chosen_layout());
    const int k = kind_now();
    switch (menu_.page) {
    case Page::Main:
        r.push_back({Icon::Resume, "Resume", "", [this](int) { menu_close(); }, Row::Do, "", {}});
        r.push_back({Icon::Restart, "Restart game", "", [this](int) { to_start(); }, Row::Do, "", {}});
        r.push_back({Icon::Layout, "Screens & touch", game_name(screens(), l), [this](int) { menu_go(Page::Screens); }, Row::Open, "", {}});
        r.push_back({Icon::Controls, "Controls", "", [this](int) { edit_.start(game_.info); edit_.try_buttons = [this] { show_buttons(); }; changed(); }, Row::Open, "", {}});
        r.push_back({Icon::Settings, "Settings", "", [this](int) { menu_go(Page::Settings); }, Row::Open, "", {}});
        for (const Action a : {Action::Time, Action::Alarm}) // too rarely needed for buttons of a controller
            for (int i = 0; i < game_.info->input_count; i++) if (game_.info->inputs[i].action == a)
                r.push_back({a == Action::Time ? Icon::Clock : Icon::Bell, a == Action::Time ? "Show clock" : "Set alarm", "", [this, i](int) { menu_press(i); }, Row::Do, "", {}});
        r.push_back({Icon::Reset, "Erase high score", "", [this](int) { ask_reset(); }, Row::Open, "", {}});
        r.push_back({Icon::Exit, "Exit game", "", [this](int) { closed = true; left = a_.handed; }, Row::Do, "", {}});
        break;
    case Page::Screens: {
        std::vector<Row> more;
        if (v_ && !game_.art.empty()) if (const auto v = views(); !v.ready || v.order.size() > 1 || (v.now < 0 && !v.order.empty()) || menu_.list.on == "Artwork version") // it stays while it is the chosen row: the next press must not land on "Use for all"
            more.push_back({Icon::Picture, "Artwork version", v.ready ? v.name : "Loading...", [this](int way) { change_view(way); }, Row::Turn, "", {}});
        if (has_own_labels(*game_.info) && !game_.art.empty()) more.push_back({Icon::Hints, "Button labels", a_.own_labels.count(game_.info->id) ? "Japanese" : "English", [this](int) {
            if (!a_.own_labels.erase(game_.info->id)) a_.own_labels.insert(game_.info->id);
            if (auto* e = a_.entry(game_.info->id)) e->thumb_checked = false; // the library shows it as well
            a_.save_settings();
            changed();
        }, Row::Turn, "", {}});
        const auto p = screens();
        screens_rows(a_, r, p, &p, touch_rows(a_, p, look_now().touch[l.device]), [this] { swap_screens(); note_time_ = 0; }, more);
        r.push_back({Icon::Check, "Use for all games", "", [=](int) {
            a_.set_usual(k, chosen_layout());
            a_.layouts.erase(layout_key());
            if (k > 1 && a_.two()) { a_.set_usual(pair_kind(), pair_layout()); a_.layouts.erase(std::string(game_.info->id) + "/" + std::to_string(pair_kind())); }
            a_.save_settings();
            const int own = a_.own_layouts();
            menu_.note = own == 0 ? "Now used for all games" : own == 1 ? "1 game keeps its own" : std::to_string(own) + " games keep their own";
            changed();
        }, Row::Do, "", {}});
        r.push_back({Icon::Back, "Back", "", [this](int) { menu_back(); }, Row::Do, "", {}});
        break;
    }
    case Page::Settings: {
        const std::string own = "This game";
        r.push_back({Icon::Import, "Import artwork", "", [this](int) { a_.art_panel(a_.entry(game_.info->id)); changed(); }, Row::Open, own, {}});
        if (!rom_note_.empty()) r.push_back({Icon::File, "Music file", rom_older_ ? "Older version" : "Different version", [this](int) { a_.open_panel({"About this game's music", {rom_note_ + "."}, {{"Close", [] {}}}, 0}); changed(); }, Row::Open, own, {}});
        r.push_back(theme_row(a_));
        r.push_back(volume_row(a_));
        if (a_.guide_there()) { r.push_back(helper_row(a_)); if (a_.at_start != App::AtStart::Never) r.push_back(helper_shuts_row(a_)); }
        r.push_back({Icon::Back, "Back", "", [this](int) { menu_back(); }, Row::Do, "", {}});
        break;
    }
    }
    return r;
}

void PlayScreen::menu_move(int by) {
    menu_.list.move(menu_rows(), by);
    changed();
}

void PlayScreen::menu_act(int row, int way) {
    const auto rows = menu_rows();
    if (row < 0 || row >= int(rows.size())) return;
    menu_.list.select(rows, row);
    if (way) rows[size_t(row)].act(way);
    changed();
}

std::string PlayScreen::where() const {
    std::string held;
    for (auto& [i, who] : held_) if (!who.empty()) held += " held:" + std::string(game_.info->inputs[i].label);
    return std::string(game_.info->id) + (start_.open ? resting_ ? " start, stands still" : " start, RUNS" : "") + (start_.show ? " show" + std::to_string(start_.down.size()) : "") + (menu_.open ? " menu" + std::to_string(int(menu_.page)) : "") + (edit_.open ? edit_.waiting > 0 ? " controls waiting" : " controls" : "") + held + " volume " + std::to_string(int(std::lround(a_.volume * 100)));
}

std::string PlayScreen::menu_test() {
    std::string out;
    a_.cut.clear();
    const auto show = [&] { const auto draw = [&] { if (edit_.open) edit_.frame(); else menu_frame(); }; if (a_.dual()) a_.draw_second(draw); else draw(); }; // to see whether everything fits
    menu_open();
    for (const Page p : {Page::Main, Page::Screens, Page::Settings}) {
        menu_go(p);
        for (int i = 0; i < int(menu_rows().size()); i++) { menu_.list.select(menu_rows(), i); menu_.list.reveal = true; show(); }
        menu_go(p);
        out += (out.empty() ? "" : "; ") + std::string(p == Page::Main ? "menu " : p == Page::Screens ? "screens " : "settings ")
            + test_rows(menu_.list, [&] { return menu_rows(); }, [&](int way) { SDL_Event e{}; e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = way > 0 ? SDL_SCANCODE_RIGHT : SDL_SCANCODE_LEFT; menu_event(e); menu_.list.reveal = true; show(); });
    }
    menu_close();
    edit_.start(game_.info);
    edit_.try_buttons = [this] { show_buttons(); };
    show();
    edit_.leave();
    for (auto& t : a_.cut) out += "; CUT: " + t;
    return out;
}

std::string PlayScreen::page() const { return "game" + (start_.open ? std::string(start_.show ? " buttons" : " start") : "") + (menu_.open ? " menu" + std::to_string(int(menu_.page)) : "") + (edit_.open ? " controls" : ""); }

bool PlayScreen::menu_key(const SDL_Event& e) {
    if (e.type == SDL_EVENT_KEY_DOWN) return !e.key.repeat && (e.key.scancode == SDL_SCANCODE_ESCAPE || e.key.scancode == SDL_SCANCODE_AC_BACK || a_.controls.bound(*game_.info, kKeys, kSlotMenu, e.key.scancode));
    return e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && a_.controls.bound(*game_.info, kPad, kSlotMenu, e.gbutton.button);
}

bool PlayScreen::panel_key(const SDL_Event& e) {
    bool hit = menu_key(e);
    if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) for (const bool positive : {false, true}) { // a trigger
        const auto key = std::make_pair(e.gaxis.which, axis_source(e.gaxis.axis, positive));
        const bool was = axes_.count(key) > 0, on = (positive ? e.gaxis.value : -int(e.gaxis.value)) > (was ? kLetGo : kPress);
        if (on == was || !a_.controls.bound(*game_.info, kPad, kSlotMenu, key.second)) continue;
        if (on) axes_.insert(key); else axes_.erase(key);
        hit |= on;
    }
    if (!hit) return false;
    const auto no = a_.panel->choices.back().second;
    a_.panel.reset();
    no();
    leave();
    return true;
}

bool PlayScreen::menu_event(const SDL_Event& e) {
    const auto chosen = [&] { menu_.list.follow(menu_rows()); return menu_.list.sel; }; // what came or went since it was drawn
    const auto sideways = [&](int way) {
        const auto rows = menu_rows();
        if (const auto k = rows[size_t(chosen())].kind; k == Row::Turn || k == Row::Steps) menu_act(menu_.list.sel, way);
    };
    if (menu_key(e)) { if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) a_.last_pad = e.gbutton.which; menu_close(); return true; }
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
        switch (e.key.scancode) {
        case SDL_SCANCODE_UP: menu_move(-1); break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_TAB: menu_move(1); break;
        case SDL_SCANCODE_LEFT: sideways(-1); break;
        case SDL_SCANCODE_RIGHT: sideways(1); break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: if (!e.key.repeat) menu_act(chosen(), 1); break;
        case SDL_SCANCODE_BACKSPACE: if (!e.key.repeat) menu_back(); break;
        default: break;
        }
        return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        a_.last_pad = e.gbutton.which;
        switch (ui::menu_button(e.gbutton.button, e.gbutton.which)) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: menu_move(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: menu_move(1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: sideways(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: sideways(1); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: menu_act(chosen(), 1); break;
        case SDL_GAMEPAD_BUTTON_EAST: menu_back(); break;
        default: break;
        }
        return true;
    case SDL_EVENT_MOUSE_WHEEL: menu_.list.scroll.by(-e.wheel.y * 60 * a_.s); changed(); return true;
    case SDL_EVENT_TEXT_INPUT: case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: return true; // drawn and checked in menu_frame()
    }
    return false; // releases, and what the system reports
}

void PlayScreen::menu_frame() {
    const std::string title = menu_.page == Page::Main ? "Paused" : menu_.page == Page::Screens ? "Screens & touch" : "Settings";
    int way = 1;
    menu_.list.drawing = nullptr;
    menu_.list.aside = menu_.page == Page::Screens && !a_.dual();
    if (menu_.page == Page::Screens) menu_.list.drawing = [this](SDL_FRect b) { screens_drawing(a_, screens(), b); };
    const int hit = menu_.list.frame(a_, title, !menu_.note.empty() ? menu_.note : std::string(game_.info->title), !a_.dual(), menu_rows(), way);
    if (hit >= 0) menu_act(hit, way);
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

void PlayScreen::seen_lcd(const GameView& v, int screen, SDL_FRect box) {
    const auto o = v.opening(screen).box, all = v.lcd_bounds(screen);
    const float k = box.w / o.w, t = box.h / o.h;
    lcd_at_.push_back({screen, {box.x + (all.x - o.x) * k, box.y + (all.y - o.y) * t, all.w * k, all.h * t}});
}

void PlayScreen::seen(const GameView& v, const gw::RectF& r, SDL_FRect box, bool buttons) {
    const float k = std::min(box.w / r.w, box.h / r.h), ox = box.x + (box.w - r.w * k) / 2 - r.x * k, oy = box.y + (box.h - r.h * k) / 2 - r.y * k;
    const SDL_FRect to{box.x + (box.w - r.w * k) / 2, box.y + (box.h - r.h * k) / 2, r.w * k, r.h * k};
    const auto at = [&](const gw::RectF& b) { return SDL_FRect{ox + b.x * k, oy + b.y * k, b.w * k, b.h * k}; };
    unit_at_.push_back(to);
    for (int i = 0; i < game_.info->screen_count; i++) if (const auto b = at(v.lcd_bounds(i)); SDL_HasRectIntersectionFloat(&b, &to)) lcd_at_.push_back({i, b});
    if (buttons) for (auto& h : v.places()) on_unit_.push_back(at({h.box.x, h.box.y, h.box.w, h.box.h}));
}

// The top left corner, or the closest place to it where the button covers no character, no button of the unit and not the camera.
// It lies beside the picture rather than on it.
SDL_FRect PlayScreen::free_corner(SDL_FRect& touch) const {
    const float s = a_.s, w = 40 * s, h = 36 * s, reach = 48 * s;
    const bool window = !a_.dual();
    const float edge = std::max(10 * s, window ? a_.corner * .3f : 0.f), step = 4 * s;
    std::vector<SDL_FRect> hard = on_unit_, signs;
    if (window) hard.insert(hard.end(), a_.cuts.begin(), a_.cuts.end());
    for (auto& [i, b] : lcd_at_) if (size_t(i) < base_->data->panels.size()) {
        const auto& p = *base_->data->panels[size_t(i)];
        const float kx = b.w / p.width(), ky = b.h / p.height();
        for (auto& r : p.places()) signs.push_back({b.x + r.x0 * kx, b.y + r.y0 * ky, (r.x1 - r.x0) * kx, (r.y1 - r.y0) * ky});
    }
    const auto hand = [&](const SDL_FRect& b) {
        const float tw = std::max(reach, b.w), th = std::max(reach, b.h);
        return SDL_FRect{std::clamp(b.x + (b.w - tw) / 2, 0.f, std::max(0.f, a_.w - tw)), std::clamp(b.y + (b.h - th) / 2, 0.f, std::max(0.f, a_.h - th)), tw, th};
    };
    const auto on = [](const SDL_FRect& b, const std::vector<SDL_FRect>& all) {
        float sum = 0;
        for (auto& o : all) if (SDL_FRect c; SDL_GetRectIntersectionFloat(&b, &o, &c)) sum += c.w * c.h;
        return sum / (b.w * b.h);
    };
    std::vector<SDL_FRect> lcds;
    for (auto& l : lcd_at_) lcds.push_back(l.second);
    SDL_FRect best{edge, edge, w, h};
    float least = 1e18f;
    for (float y = edge; y + h + edge <= a_.h; y += step) for (float x = edge; x + w + edge <= a_.w; x += step) {
        const SDL_FRect b{std::round(x), std::round(y), w, h};
        float cost = std::hypot(x - edge, y - edge) / s;
        if (cost >= least) break; // further to the right it only gets more
        const SDL_FRect t = hand(b);
        if (const float c = on(t, hard); c > 0) cost += 1e5f * (1 + c);
        if (const float c = on(b, unit_at_); c > 0) cost += 60 * c; // on the unit there is no better place than its corner
        if (const float c = on(b, lcds); c > 0) cost += 2e3f * c;
        if (cost < least) if (const float c = on(b, signs); c > 0) cost += 1e4f * (1 + c);
        if (cost < least) least = cost, best = b;
    }
    touch = hand(best);
    return best;
}

void PlayScreen::menu_corner(int display) {
    if (display != menu_display() || pad_menu_on_ == display || !base_) return;
    auto& at = corner_at_[display];
    std::string key = std::to_string(a_.w) + "x" + std::to_string(a_.h) + " " + std::to_string(a_.s) + " " + std::to_string(a_.corner);
    const auto add = [&](const SDL_FRect& b) { for (float f : {b.x, b.y, b.w, b.h}) key += " " + std::to_string(int(f)); };
    for (auto& c : a_.cuts) add(c);
    for (auto& [i, b] : lcd_at_) { key += "l" + std::to_string(i); add(b); }
    for (auto* l : {&on_unit_, &unit_at_}) { key += "u"; for (auto& b : *l) add(b); }
    if (key != at.key) { at.box = free_corner(at.touch); at.key = key; }
    menu_spots_.push_back({display, at.touch});
    const float s = a_.s, line = std::max(1.f, 1.4f * s);
    const bool dark = display == 1 && a_.dual() && below() == App::Below::Black; // nothing else is lit there
    const Color back{20, 22, 20, 150}, ink{240, 243, 234, uint8_t(dark ? 100 : 225)}, rim{240, 243, 234, uint8_t(dark ? 45 : 110)}; // the same on every ground
    const auto& b = at.box;
    a_.g->round(b, 10 * s, rim);
    a_.g->round({b.x + line, b.y + line, b.w - 2 * line, b.h - 2 * line}, 10 * s - line, back);
    for (int i : {-1, 0, 1}) a_.g->round({b.x + b.w / 2 - 9 * s, b.y + b.h / 2 + i * 6 * s - s, 18 * s, 2 * s}, s, ink);
}

// --- the names of the buttons ------------------------------------------------

bool PlayScreen::guide_shown() const {
    if (split() && !layout().device) { // with a controller the lower half is as on the unit
        if (shown_.pad) return false;
    }
    return (kind() >= 2 || split() || unit_below()) && shown_.names;
}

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
    if (dev == kPad && a_.back_key) out.push_back({"Back", "Menu"});
    else if (dev == kPad) { if (const int b = first(kSlotMenu); b >= 0) out.push_back({source_name(dev, b, a_.pad()), "Menu"}); }
    else out.push_back({"Esc", "Menu"});
    return out;
}

float PlayScreen::names_dpi() const {
    if (a_.second.w <= 0) return 0;
    if (kind() >= 2) return a_.dual() && swapped() ? a_.second.dpi : a_.second.main_dpi;
    return swapped() ? a_.second.main_dpi : a_.second.dpi;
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
            if (i.text == "Menu") menu_spots_.push_back({a_.dual() ? 1 : 0, {x - size * .5f, y - size * .5f, g.text_width(i.key, size, Weight::SemiBold) + g.text_width(i.text, size) + size * 2.7f, h + size}});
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
