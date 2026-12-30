#include "app.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace ui {
using gw::Action;
namespace {

constexpr int kPress = 16000, kLetGo = 11000; // how far a stick or trigger counts as a button
}

std::string PlayScreen::view_key() const { return std::string(game_.info->id) + (layout().device ? "" : "#screen"); }
std::string PlayScreen::saved_view() const {
    const auto v = a_.views.find(view_key());
    return v == a_.views.end() ? "" : v->second;
}

int PlayScreen::quality() const {
    if (a_.dual() || !layout().device) return 3000; // the LCD is shown close up
    return std::clamp(int(std::max(a_.w, a_.h) * 1.4f), 1600, 4096);
}

PlayScreen::PlayScreen(App& a, const Entry& e) : a_(a), game_{e.info, e.rom, e.art} {
    a.mark("game opening");
    a.save_game = [this] { save_state(); };
    const std::string view = saved_view();
    const int quality = loaded_quality_ = this->quality();
    a.loader->post([this, alive = alive_, app = &a, info = e.info, rom = e.rom, art = e.art, view, quality, only = !layout().device] {
        std::shared_ptr<GameData> d = load_game(*info, rom, art, view, quality, only);
        app->finish([this, alive, d, only] {
            if (!*alive) return;
            busy_ = false;
            if (!d->error.empty()) { error_ = d->error; return; }
            if (!d->warning.empty()) note(d->warning, 6);
            rom_note_ = d->rom_note;
            if (!rom_note_.empty() && a_.noted.insert(game_.rom).second) { a_.save_settings(); if (note_time_ <= 0) note(rom_note_, 6); } // once; later in Settings
            v_ = std::make_unique<GameView>(std::make_unique<GameData>(std::move(*d)));
            shown_device_ = !only;
            dress();
            a_.mark("game shown");
            std::ifstream f(std::filesystem::u8path(a_.state_path(*game_.info)), std::ios::binary);
            run_ = std::make_unique<Runner>(std::move(v_->data->machine), std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {}), a_.timing, a_.tap);
            run_->volume = a_.volume;
            if (!run_->sound_error().empty()) note("No sound: " + run_->sound_error(), 6);
            // The units show the time until a game is chosen, which newcomers cannot know
            if (note_time_ <= 0 && a_.starts < 3 && !guide_shown()) for (auto& h : hints()) if (h.text == "Game A" || h.key == "Game A") note("Press " + (h.text.empty() ? h.key : h.key + " (" + h.text + ")") + " to start", 6);
        });
    }, true);
}

PlayScreen::~PlayScreen() {
    *alive_ = false;
    a_.save_game = nullptr;
    release_all();
    save_state();
}

void PlayScreen::save_state() {
    if (!run_) return;
    const auto st = run_->save();
    const std::string path = a_.state_path(*game_.info), tmp = path + ".tmp";
    {
        std::ofstream f(std::filesystem::u8path(tmp), std::ios::binary);
        f.write(reinterpret_cast<const char*>(st.data()), std::streamsize(st.size()));
        if (!f) return;
    }
    std::error_code ec;
    std::filesystem::rename(std::filesystem::u8path(tmp), std::filesystem::u8path(path), ec);
}

// --- input -------------------------------------------------------------------

void PlayScreen::set(int input, int source, bool down) {
    if (!run_ || input < 0) return;
    auto& h = held_[input];
    const bool was = !h.empty();
    if (down) h.insert(source); else h.erase(source);
    if (was != !h.empty()) run_->set_input(input, !h.empty());
    if (const auto act = game_.info->inputs[input].action; down && !started_ && (act == Action::GameA || act == Action::GameB)) { started_ = true; a_.starts++; a_.second_dirty = true; }
}

void PlayScreen::release_all() {
    if (run_) run_->release_all();
    held_.clear();
    touches_.clear();
    axes_.clear();
    hold_.id = -1;
    layout_held_ = -1;
}

// Presses or lets go of everything this key or button stands for. Returns whether it means anything in this game.
bool PlayScreen::source(Device d, int src, int player, bool down) {
    bool any = false;
    const auto& g = *game_.info;
    for (int i = 0; i < g.input_count; i++) {
        const int slot = slot_of(g, g.inputs[i]);
        if (slot < 0 || (d == kPad && slot >= 100 && slot / 100 != player + 1)) continue; // each player has a controller
        if (!a_.controls.bound(g, d, slot, src)) continue;
        any = true;
        set(i, (d == kPad ? 2000 + player * 500 : 5000) + src, down);
    }
    return any;
}

void PlayScreen::pad(SDL_JoystickID id, int src, bool down) {
    a_.last_pad = id;
    const auto& g = *game_.info;
    if (down && a_.controls.bound(g, kPad, kSlotMenu, src)) { menu_open(); return; }
    if (down && a_.controls.bound(g, kPad, kSlotSwap, src)) { swap_screens(); return; }
    if (a_.controls.bound(g, kPad, kSlotLayout, src)) { // held, it swaps the screens: see tick()
        if (down) layout_held_ = 0;
        else if (layout_held_ >= 0) { layout_held_ = -1; next_layout(); }
        return;
    }
    source(kPad, src, two_player(g) && SDL_GetGamepadPlayerIndexForID(id) > 0 ? 1 : 0, down);
}

void PlayScreen::pointer(int id, float x, float y, bool down) {
    int hit = -1;
    const bool window = id < 600; // 600 and up: fingers on the second display
    const int display = a_.dual() && window == a_.swapped(kind()) ? 1 : 0;
    if (down) {
        if (display == chips_on_) for (auto& [b, i] : chips_) if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) hit = i;
        if (hit < 0 && display == chips_on_ && !piece_hits_.empty()) hit = GameView::pick(piece_hits_, *game_.info, x, y);
        if (hit < 0 && v_ && display == unit_on_) hit = (unit_ && unit_below() ? *unit_ : *v_).input_at(x, y);
    }
    const auto old = touches_.find(id);
    const int before = old == touches_.end() ? -1 : old->second;
    // A finger that rests anywhere else opens the menu
    if (id > 0) {
        if (!down || hit >= 0 || before >= 0) { if (hold_.id == id) hold_.id = -1; }
        else if (hold_.id < 0) hold_ = {id, x, y, 0};
        else if (hold_.id == id && std::abs(x - hold_.x) + std::abs(y - hold_.y) > 24 * (window ? a_.s : a_.second.scale)) hold_.time = -1e9f; // it moves: not until it is lifted
    }
    if (before == hit) return;
    if (before >= 0) set(before, 3000 + id, false);
    if (hit >= 0) { set(hit, 3000 + id, true); touches_[id] = hit; }
    else touches_.erase(id);
}

void PlayScreen::event(const SDL_Event& e) {
    // A stick or trigger pushed far enough is a button like any other
    if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
        for (const bool positive : {false, true}) {
            const int src = axis_source(e.gaxis.axis, positive), v = positive ? e.gaxis.value : -int(e.gaxis.value);
            const auto key = std::make_pair(e.gaxis.which, src);
            const bool was = axes_.count(key) > 0, on = v > (was ? kLetGo : kPress);
            if (on == was) continue;
            a_.redraw();
            if (on) axes_.insert(key); else axes_.erase(key);
            if (edit_.open) { if (on) edit_press(kPad, src, e.gaxis.which); }
            else if (menu_.open) { if (on) { SDL_Event b{}; b.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN; b.gbutton.which = e.gaxis.which; b.gbutton.button = SDL_GAMEPAD_BUTTON_INVALID & 0xff;
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) b.gbutton.button = positive ? SDL_GAMEPAD_BUTTON_DPAD_DOWN : SDL_GAMEPAD_BUTTON_DPAD_UP;
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) b.gbutton.button = positive ? SDL_GAMEPAD_BUTTON_DPAD_RIGHT : SDL_GAMEPAD_BUTTON_DPAD_LEFT;
                if (a_.controls.bound(*game_.info, kPad, kSlotMenu, src)) menu_close(); else menu_event(b); } }
            else pad(e.gaxis.which, src, on);
        }
        return;
    }
    if (edit_.open) switch (e.type) {
    case SDL_EVENT_KEY_DOWN: if (!e.key.repeat || !edit_.waiting) edit_press(kKeys, e.key.scancode, 0); return;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: edit_press(kPad, e.gbutton.button, e.gbutton.which); return;
    case SDL_EVENT_MOUSE_WHEEL: edit_.scroll -= e.wheel.y * 40 * a_.s; return;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: return; // the buttons are drawn and checked in edit_frame()
    }
    if (menu_.open && menu_event(e)) return;
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
        if (e.key.repeat) break;
        if (e.key.scancode == SDL_SCANCODE_ESCAPE || e.key.scancode == SDL_SCANCODE_AC_BACK) { menu_open(); return; }
        if (e.key.scancode != SDL_SCANCODE_AC_BACK) a_.last_pad = 0;
        if (source(kKeys, e.key.scancode, 0, true)) return; // the user's own choice comes before the app's keys
        if (a_.controls.bound(*game_.info, kKeys, kSlotMenu, e.key.scancode)) { menu_open(); return; }
        if (a_.controls.bound(*game_.info, kKeys, kSlotLayout, e.key.scancode)) { next_layout(); return; }
        if (a_.controls.bound(*game_.info, kKeys, kSlotSwap, e.key.scancode)) { swap_screens(); return; }
        switch (e.key.scancode) {
        case SDL_SCANCODE_V: change_view(); return;
        case SDL_SCANCODE_K: a_.guide[a_.dual()] = !a_.guide[a_.dual()]; changed(); return;
        case SDL_SCANCODE_M: a_.volume = a_.volume > 0 ? 0 : .7f; note(a_.volume > 0 ? "Sound on" : "Muted"); return;
        case SDL_SCANCODE_MINUS: case SDL_SCANCODE_EQUALS:
            a_.volume = std::clamp(a_.volume + (e.key.scancode == SDL_SCANCODE_MINUS ? -.1f : .1f), 0.f, 1.f);
            note("Volume " + std::to_string(int(std::lround(a_.volume * 100))) + "%");
            return;
        default: return;
        }
    case SDL_EVENT_KEY_UP: source(kKeys, e.key.scancode, 0, false); break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP: pad(e.gbutton.which, e.gbutton.button, e.gbutton.down); break;
    case SDL_EVENT_GAMEPAD_REMOVED: release_all(); break; // whatever it held
    case SDL_EVENT_MOUSE_MOTION: if (e.motion.which != SDL_TOUCH_MOUSEID) mouse_ = 2.5f; break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT && !(mouse_ > 0 && a_.hover(menu_box()))) pointer(0, a_.mx, a_.my, true); break;
    case SDL_EVENT_MOUSE_BUTTON_UP: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) pointer(0, a_.mx, a_.my, false); break;
    case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: pointer(1 + int(e.tfinger.fingerID % 500), e.tfinger.x * a_.w, e.tfinger.y * a_.h, true); break;
    case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED: pointer(1 + int(e.tfinger.fingerID % 500), 0, 0, false); break;
    // touching the second display takes focus from the window; the game carries on
    case SDL_EVENT_WINDOW_FOCUS_LOST: if (!a_.dual()) release_all(); break;
    case SDL_EVENT_WILL_ENTER_BACKGROUND: release_all(); away_ = true; rest(); save_state(); break;
    case SDL_EVENT_DID_ENTER_FOREGROUND: away_ = false; rest(); break;
    }
}

// --- running -----------------------------------------------------------------

// The game waits while the app is away or something covers it.
void PlayScreen::rest() {
    const bool want = away_ || paused();
    if (!run_ || want == resting_) return;
    resting_ = want;
    run_->pause(want);
}

// --- changing the controls ---------------------------------------------------

// The game's own actions, then the app's.
std::vector<int> PlayScreen::edit_rows() const {
    auto s = slots_of(*game_.info);
    s.insert(s.end(), std::begin(kAppSlots), std::end(kAppSlots));
    return s;
}

void PlayScreen::edit_close() {
    edit_.open = false;
    a_.save_controls();
    menu_.shut = true; // the finger that pressed Done
    changed();
}

void PlayScreen::edit_pick(int i) {
    const auto rows = edit_rows();
    const int n = int(rows.size());
    a_.second_dirty = true;
    edit_.sel = i;
    edit_.note.clear();
    if (i < n) { edit_.waiting = 8; return; }
    if (i == n) edit_.only_this = !edit_.only_this;
    if (i == n + 1) {
        a_.controls.reset(edit_.only_this ? game_.info->id : "");
        edit_.note = edit_.only_this ? "This game is back to its standard controls." : "All games are back to the standard controls.";
    }
    if (i == n + 2) edit_close();
}

void PlayScreen::edit_press(Device d, int src, SDL_JoystickID id) {
    a_.second_dirty = true;
    const auto rows = edit_rows();
    const int n = int(rows.size());
    if (d == kPad) a_.last_pad = id;
    if (edit_.waiting > 0) {
        if (d == kKeys && (src == SDL_SCANCODE_ESCAPE || src == SDL_SCANCODE_AC_BACK)) { edit_.waiting = 0; return; }
        if (d == kKeys && (src == SDL_SCANCODE_F2 || src == SDL_SCANCODE_F11)) return;
        const int slot = rows[edit_.sel];
        const std::string moved = a_.controls.assign(*game_.info, edit_.only_this, d, slot, src);
        edit_.waiting = 0;
        edit_.note = slot_name(*game_.info, slot) + " is now " + source_name(d, src, a_.pad()) + ".";
        if (!moved.empty() && moved != slot_name(*game_.info, slot)) edit_.note += " " + moved + " changed too.";
        a_.save_controls();
        return;
    }
    const auto move = [&](int by) { edit_.sel = std::clamp(edit_.sel + by, 0, n + 2); edit_.reveal = true; };
    const auto down = [&] { move(edit_.sel < n ? std::min(edit_.cols, n - edit_.sel) : 1); };
    const auto up = [&] { move(edit_.sel < n ? (edit_.sel >= edit_.cols ? -edit_.cols : 0) : edit_.sel == n ? -1 : n - 1 - edit_.sel); };
    if (d == kKeys) switch (src) {
    case SDL_SCANCODE_UP: up(); break;
    case SDL_SCANCODE_DOWN: down(); break;
    case SDL_SCANCODE_LEFT: move(-1); break;
    case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_TAB: move(1); break;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: edit_pick(edit_.sel); break;
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: edit_close(); break;
    default: break;
    }
    else switch (src) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: case axis_source(SDL_GAMEPAD_AXIS_LEFTY, false): up(); break;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: case axis_source(SDL_GAMEPAD_AXIS_LEFTY, true): down(); break;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: case axis_source(SDL_GAMEPAD_AXIS_LEFTX, false): move(-1); break;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: case axis_source(SDL_GAMEPAD_AXIS_LEFTX, true): move(1); break;
    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: edit_pick(edit_.sel); break;
    case SDL_GAMEPAD_BUTTON_EAST: edit_close(); break;
    default: break;
    }
}

void PlayScreen::edit_frame() {
    auto& g = *a_.g;
    const float s = a_.s, pad = 24 * s, foot = 64 * s, row = 44 * s, gap = 12 * s;
    const auto rows = edit_rows();
    const int n = int(rows.size());
    const bool two = two_player(*game_.info);
    g.text(g.fit("Controls for " + std::string(game_.info->title), 24 * s, a_.w - 2 * pad, Weight::SemiBold), pad, 16 * s, 24 * s, theme.ink, Weight::SemiBold);
    std::string help = edit_.note;
    if (edit_.waiting > 0) help = "Press a key or controller button for \"" + slot_name(*game_.info, rows[edit_.sel]) + "\" (" + std::to_string(int(std::ceil(edit_.waiting))) + ")";
    else if (help.empty()) help = a_.pad() ? "Choose a line, then press the button you want." : "Choose a line, then press the key you want. You can also connect a controller.";
    g.text(g.fit(help, 16 * s, a_.w - 2 * pad), pad, 48 * s, 16 * s, edit_.waiting > 0 ? theme.alert : theme.soft, edit_.waiting > 0 ? Weight::SemiBold : Weight::Medium);
    const float top = 100 * s, view = a_.h - top - foot;
    edit_.cols = a_.w > 860 * s ? 2 : 1;
    const float cw = (a_.w - 2 * pad - gap * (edit_.cols - 1)) / edit_.cols;
    const int lines = (n + edit_.cols - 1) / edit_.cols;
    for (int c = 0; c < edit_.cols; c++) {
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
    if (edit_.reveal && edit_.sel < n) { const float y = edit_.sel / edit_.cols * row; edit_.scroll = std::clamp(edit_.scroll, y + row - view, std::max(0.f, y)); }
    edit_.reveal = false;
    if (a_.pressed && a_.my > top && a_.my < top + view) { if (edit_.drag >= 0) edit_.scroll -= a_.my - edit_.drag; edit_.drag = a_.my; } else edit_.drag = -1;
    edit_.scroll = std::clamp(edit_.scroll, 0.f, std::max(0.f, lines * row - view));
    const SDL_Rect clip{0, int(top), int(a_.w), int(view)};
    int hit = -1;
    SDL_SetRenderClipRect(a_.r, &clip);
    for (int i = 0; i < n; i++) {
        const SDL_FRect b{pad + (i % edit_.cols) * (cw + gap), top + (i / edit_.cols) * row - edit_.scroll, cw, row - 6 * s};
        if (b.y > top + view || b.y + b.h < top) continue;
        const bool on = i == edit_.sel, wait = on && edit_.waiting > 0, hot = a_.hover(b) && a_.my > top && a_.my < top + view;
        if (on) g.outline(b, 6 * s, 2 * s, wait ? theme.alert : theme.ink, theme.raised); else g.round(b, 6 * s, hot ? theme.raised : theme.sunken);
        if (hot && a_.clicked) hit = i;
        std::string name = slot_name(*game_.info, rows[i]);
        if (two && rows[i] >= 100) name = "P" + std::to_string(rows[i] / 100) + " " + name;
        const float size = 16 * s, ty = b.y + (b.h - size) / 2, m = 12 * s;
        g.text(g.fit(name, size, b.w * .36f - m, Weight::SemiBold), b.x + m, ty, size, theme.ink, Weight::SemiBold);
        float x = b.x + b.w * .38f;
        for (const Device d : {kKeys, kPad}) {
#ifdef GW_MOBILE
            if (d == kKeys && !SDL_HasKeyboard()) continue;
#endif
            std::string t;
            for (int v : a_.controls.get(game_.info->id, d, rows[i])) t += (t.empty() ? "" : " / ") + source_name(d, v, a_.pad());
            if (d == kPad && rows[i] == kSlotSwap && t.empty()) for (int v : a_.controls.get(game_.info->id, d, kSlotLayout)) { t = "Hold " + source_name(d, v, a_.pad()); break; }
            const float w = b.x + b.w - m - x, use = d == kKeys ? b.w * .24f : w;
            const float full = g.text_width(t, 15 * s), size = full > use - 8 * s ? std::max(11 * s, 14.4f * s * (use - 8 * s) / full) : 15 * s; // long lists a little smaller
            g.text(g.fit(t.empty() ? "-" : t, size, use - 8 * s), x, ty + (15 * s - size) / 2, size, d == kPad && !a_.pad() ? theme.soft : theme.ink);
            x += use;
        }
    }
    SDL_SetRenderClipRect(a_.r, nullptr);
    const std::string text[] = {edit_.only_this ? "For: this game" : "For: all games", "Standard controls", "Done"};
    const float bw = std::min(190 * s, (a_.w - 2 * pad - 2 * gap) / 3), y = a_.h - foot + 12 * s;
    for (int i = 0; i < 3; i++) if (a_.button({i == 2 ? a_.w - pad - bw : pad + i * (bw + gap), y, bw, 38 * s}, text[i], edit_.sel == n + i)) hit = n + i;
    if (hit >= 0) { a_.clicked = false; edit_pick(hit); }
}

void PlayScreen::change_view() {
    const bool unit = unit_ && unit_below(); // there the unit has more to choose from than the LCD
    if (!v_ || busy_ || unit_busy_) return;
    const auto& d = unit ? *unit_->data : *v_->data;
    // Only others of the kind that is shown now: the device, or the screen alone
    int to = d.view;
    do to = (to + 1) % int(d.views.size()); while (to != d.view && is_screen_view(d.views[to]) != is_screen_view(d.views[d.view]));
    if (to == d.view) { note("This is the only view"); return; }
    (unit ? unit_busy_ : busy_) = true;
    auto next = std::make_shared<GameData>();
    next->views = d.views;
    next->view = to;
    const int quality = unit ? 3000 : (loaded_quality_ = this->quality());
    a_.loader->post([this, alive = alive_, app = &a_, next, art = game_.art, quality, unit] {
        load_view_images(*next, art, quality);
        app->finish([this, alive, next, unit] {
            if (!*alive) return;
            (unit ? unit_busy_ : busy_) = false;
            if (unit && !unit_) return; // the artwork was changed meanwhile
            auto& d = unit ? *unit_->data : *v_->data;
            d.view = next->view;
            d.images = std::move(next->images);
            dress();
            a_.views[unit ? game_.info->id : view_key()] = d.views[d.view].name;
            note(d.views[d.view].name);
            touches_.clear();
        });
    }, true);
}

// The pictures of the whole unit, besides those of the LCD.
void PlayScreen::load_unit() {
    unit_busy_ = true;
    auto next = std::make_shared<GameData>();
    next->info = game_.info;
    const auto v = a_.views.find(game_.info->id);
    a_.loader->post([this, alive = alive_, app = &a_, next, path = game_.art, view = v == a_.views.end() ? std::string() : v->second] {
        load_art(*next, path, view, 3000, false);
        app->finish([this, alive, next, path] {
            if (!*alive) return;
            unit_busy_ = false;
            if (path != game_.art) return; // chosen again in frame()
            unit_ = std::make_unique<GameView>(std::make_unique<GameData>(std::move(*next)));
            unit_->follow(*v_);
            dress();
        });
    }, true);
}

// The artwork changed while the game is open: the machine carries on, only the pictures are replaced.
void PlayScreen::reload_art(const std::string& path) {
    busy_ = true;
    if (path != game_.art) unit_.reset();
    game_.art = path;
    auto next = std::make_shared<GameData>();
    next->info = game_.info;
    const int quality = loaded_quality_ = this->quality();
    const std::string view = saved_view();
    a_.loader->post([this, alive = alive_, app = &a_, next, path, view, quality, only = !layout().device] {
        load_art(*next, path, view, quality, only);
        app->finish([this, alive, next, only] {
            if (!*alive) return;
            busy_ = false;
            shown_device_ = !only;
            auto& d = *v_->data;
            d.views = std::move(next->views);
            d.view = next->view;
            d.images = std::move(next->images);
            release_all();
            dress();
            if (!next->warning.empty()) note(next->warning, 6);
        });
    }, true);
}

// Buttons to touch, where the thumbs had them on the unit: `left` and `right`, and Game A and so on in a row in `below`.
// With two players each side is one player's.
void PlayScreen::touch_buttons(SDL_FRect left, SDL_FRect right, SDL_FRect below) {
    auto& g = *a_.g;
    const auto& info = *game_.info;
    chips_.clear();
    piece_hits_.clear();
    const bool two = two_player(info);
    const auto draw = [&](SDL_FRect b, float radius, int input, float size) {
        const auto held = held_.find(input);
        const bool on = held != held_.end() && !held->second.empty();
        const std::string name = slot_name(info, slot_of(info, info.inputs[input]));
        g.outline(b, radius, std::max(1.f, 1.5f * a_.s), on ? theme.ink : theme.soft, on ? theme.ink : theme.raised);
        // One word below the other where the name is too long for one line
        std::vector<std::string> lines{name};
        const float most = b.w * .86f;
        if (g.text_width(name, size, Weight::SemiBold) > most && radius > b.h * .4f) {
            lines.clear();
            std::string word;
            for (std::istringstream in(name); in >> word;) {
                if (!lines.empty() && g.text_width(lines.back() + " " + word, size, Weight::SemiBold) <= most) lines.back() += " " + word; else lines.push_back(word);
            }
        }
        float full = 0;
        for (auto& t : lines) full = std::max(full, g.text_width(t, size, Weight::SemiBold));
        if (full > most) size *= most / full;
        if (lines.size() > 1) size = std::min(size, b.h * .74f / (1.12f * float(lines.size())));
        const float step = size * 1.12f;
        float y = b.y + (b.h - step * float(lines.size() - 1) - size) / 2;
        for (auto& t : lines) { g.text(t, b.x + (b.w - g.text_width(t, size, Weight::SemiBold)) / 2, y, size, on ? theme.back : theme.ink, Weight::SemiBold); y += step; }
        chips_.push_back({b, input});
    };
    // One thumb's buttons as a cross, or whatever part of it there is
    struct Spot { int input; float x, y; };
    const auto cluster = [&](SDL_FRect area, std::vector<Spot> spots) {
        if (spots.empty()) return;
        float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (auto& p : spots) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
        const float u = std::min({area.w / (x1 - x0 + 1.05f), area.h / (y1 - y0 + 1.05f), 118 * a_.s}), d = u * .95f;
        for (auto& p : spots) draw({area.x + area.w / 2 + (p.x - (x0 + x1) / 2) * u - d / 2, area.y + area.h / 2 + (p.y - (y0 + y1) / 2) * u - d / 2, d, d}, d / 2, p.input, points(7, 17 * a_.s));
    };
    const auto player = [&](int who, SDL_FRect l, SDL_FRect r) {
        std::vector<Spot> a, b;
        bool cross = false;
        for (int i = 0; i < info.input_count; i++) cross |= (!two || info.inputs[i].player == who) && (info.inputs[i].action == Action::Up || info.inputs[i].action == Action::Button1);
        for (int i = 0; i < info.input_count; i++) {
            if (two && info.inputs[i].player != who) continue;
            switch (info.inputs[i].action) {
            case Action::Up: case Action::LUp: a.push_back({i, 0, -1}); break;
            case Action::Down: case Action::LDown: a.push_back({i, 0, 1}); break;
            case Action::Left: case Action::LLeft: a.push_back({i, -1, 0}); break;
            case Action::LRight: a.push_back({i, 1, 0}); break;
            case Action::Right: if (cross) a.push_back({i, 1, 0}); else b.push_back({i, 0, 0}); break; // one button for each thumb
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
        const std::string id = info.id;
        const bool sideways_right = id == "gnw_mickdon" || id == "gnw_squish", sideways_left = id == "gnw_cgrab";
        if (sideways_right || sideways_left) {
            std::vector<Spot> all;
            all.swap(a);
            for (auto& p : all) ((p.y == 0) == sideways_right ? b : a).push_back(p);
        }
        // up and down alone sit next to each other, not with a gap for the middle
        for (auto* c : {&a, &b}) if (std::none_of(c->begin(), c->end(), [](const Spot& p) { return p.y == 0; })) for (auto& p : *c) p.y *= .52f;
        for (auto* c : {&a, &b}) if (std::none_of(c->begin(), c->end(), [](const Spot& p) { return p.x == 0; })) for (auto& p : *c) p.x *= .52f;
        cluster(l, a);
        cluster(r, b);
    };
    if (!two) player(0, left, right);
    else for (int who : {0, 1}) {
        const auto& h = who ? right : left;
        const float small = points(7, 14 * a_.s), t = small + 10 * a_.s;
        const std::string name = "Player " + std::to_string(who + 1);
        g.text(name, h.x + (h.w - g.text_width(name, small)) / 2, h.y, small, theme.soft);
        if (h.w > h.h) player(who, {h.x, h.y + t, h.w * .62f, h.h - t}, {h.x + h.w * .66f, h.y + t, h.w * .34f, h.h - t});
        else player(who, {h.x, h.y + t, h.w, (h.h - t) * .62f}, {h.x, h.y + t + (h.h - t) * .66f, h.w, (h.h - t) * .34f});
    }
    std::vector<int> row;
    for (Action act : {Action::GameA, Action::GameB, Action::Time, Action::Alarm, Action::Acl}) for (int i = 0; i < info.input_count; i++) if (info.inputs[i].action == act) row.push_back(i);
    const float gap = 8 * a_.s, w = std::min(104 * a_.s, (below.w - gap * (row.size() - 1)) / row.size()), h = std::min(below.h, 40 * a_.s);
    float x = below.x + (below.w - w * row.size() - gap * (row.size() - 1)) / 2;
    for (int i : row) { draw({x, below.y + below.h - h, w, h}, 8 * a_.s, i, points(7, 15 * a_.s)); x += w + gap; }
}

// The same in one area.
void PlayScreen::touch_buttons(SDL_FRect a) {
    chips_.clear();
    piece_hits_.clear();
    if ((pieces_wanted() && !unit_) || pieces(a, false)) return; // or their pictures are on the way
    const float row = std::min(52 * a_.s, a.h * .3f), gap = 20 * a_.s, w = (a.w - gap) / 2;
    touch_buttons({a.x, a.y, w, a.h - row}, {a.x + w + gap, a.y, w, a.h - row}, {a.x, a.y + a.h - row, a.w, row});
}

// --- pictures ----------------------------------------------------------------

void PlayScreen::dress() {
    v_->upload(a_.r);
    v_->measure(a_.r);
    v_->make_edge(a_.r);
    if (unit_) { unit_->upload(a_.r); unit_->make_edge(a_.r); }
    changed();
}

// Everything in one place: the unit, or its LCDs next to each other as on the unit.
void PlayScreen::whole(SDL_FRect area) {
    if (shown_device_) { v_->draw(a_.r, area); return; }
    const bool across = game_.info->layout == gw::Layout::Horizontal, down = game_.info->layout == gw::Layout::Vertical;
    const int n = game_.info->screen_count;
    const float gap = n > 1 ? std::round(6 * a_.s) : 0;
    float w = 0, h = 0;
    for (int i = 0; i < n; i++) {
        const auto& b = v_->opening(i).box;
        w = across ? w + b.w : std::max(w, b.w);
        h = down ? h + b.h : std::max(h, b.h);
    }
    const float k = std::min((area.w - (across ? gap : 0)) / w, (area.h - (down ? gap : 0)) / h);
    const float tw = w * k + (across ? gap : 0), th = h * k + (down ? gap : 0);
    float x = area.x + (area.w - tw) / 2, y = area.y + (area.h - th) / 2;
    for (int i = 0; i < n; i++) {
        const auto& b = v_->opening(i).box;
        const float bw = b.w * k, bh = b.h * k, bx = across ? x : area.x + (area.w - bw) / 2, by = down ? y : area.y + (area.h - bh) / 2;
        v_->draw_lcd(*a_.g, i, {std::round(bx), std::round(by), std::floor(bw), std::floor(bh)}, theme.back);
        if (across) x += bw + gap; else y += bh + gap;
    }
}

// The upper half stands on the lower edge of the upper display and the lower one hangs from the upper edge of the lower
// display, so that they meet where the displays do, both as large in the hand as the smaller of the two can be.
void PlayScreen::half(int i) {
    const auto l = layout();
    const auto part = [&](int n) {
        if (!shown_device_) return v_->opening(n).box;
        const auto b = v_->bounds();
        return gw::RectF{b.x, b.y + n * b.h / 2, b.w, b.h / 2};
    };
    float k[2], room[2] = {0, 0};
    float inches = 1e9f;
    Guide names;
    const float dpi[2] = {a_.swapped(kind()) ? a_.second.dpi : a_.second.main_dpi, (a_.swapped(kind()) ? a_.second.main_dpi : a_.second.dpi) * a_.match};
    for (int n = 0; n < 2; n++) {
        const bool window = (n == 1) == a_.swapped(kind());
        const float w = window ? a_.window_w : float(a_.second.w), h = window ? a_.window_h : float(a_.second.h), s = window ? a_.window_s : a_.second.scale;
        if (n == 1) {
            if (touch_needed(shown_device_ && v_->has_button_art())) room[1] = h * .42f;
            else if (guide_shown()) {
                const auto p = part(1);
                const float widest = w / p.w, tall = p.h * (l.fill ? widest : std::min(widest, inches * dpi[1])); // without the names
                names = guide_under(w - 32 * s, s, h, h - tall - 24 * s);
                room[1] = names.height + 24 * s;
            }
        }
        const auto p = part(n);
        k[n] = std::min(w / p.w, (h - room[n]) / p.h);
        inches = std::min(inches, k[n] / dpi[n]);
    }
    if (!l.fill) for (int n = 0; n < 2; n++) k[n] = inches * dpi[n];
    const auto p = part(i);
    const float w = std::floor(p.w * k[i] + .01f), h = std::floor(p.h * k[i] + .01f);
    const SDL_FRect box{std::floor((a_.w - w) / 2), i ? 0 : a_.h - h, w, h};
    if (shown_device_) v_->draw_part(a_.r, box, p, i == 1); else v_->draw_lcd(*a_.g, i, box, theme.back);
    if (i == 0) return;
    const SDL_FRect rest{16 * a_.s, h + 10 * a_.s, a_.w - 32 * a_.s, a_.h - h - 20 * a_.s};
    if (touch_needed(shown_device_ && v_->has_button_art())) { touch_buttons(rest); chips_on_ = 1; }
    else if (guide_shown()) draw_guide(names, rest);
}

// Whether there have to be buttons to touch besides the picture.
bool PlayScreen::touch_needed(bool on_unit) const {
#ifdef GW_MOBILE
    if (a_.show_keys) return true;
#if defined(GW_IOS)
    return !on_unit && !a_.last_pad; // it may report a controller that nobody holds
#else
    return !on_unit && !SDL_HasGamepad();
#endif
#else
    return a_.as_touch && !on_unit;
#endif
}

bool PlayScreen::menu_stays() const {
#ifdef GW_MOBILE
    return !a_.last_pad;
#else
    return a_.as_touch && !a_.last_pad;
#endif
}

void PlayScreen::game_display() {
    if (kind() == 1) { half(0); return; }
    const float m = shown_device_ ? 12 * a_.s : 0;
    if (shown_device_) unit_on_ = 0;
    whole({m, m, a_.w - 2 * m, a_.h - 2 * m});
}

void PlayScreen::other_display() {
    if (kind() == 1) { if (shown_device_) unit_on_ = 1; half(1); return; }
    const float m = 20 * a_.s;
    const SDL_FRect area{m, m, a_.w - 2 * m, a_.h - 2 * m};
    const auto l = layout();
    if (unit_below()) { // the unit, and under it whatever there has to be
        if (!unit_) return;
        SDL_FRect up = area, rest = area;
        const bool touch = touch_needed(unit_->has_button_art());
        const auto b = unit_->bounds();
        const auto names = guide_under(area.w, a_.s, area.h, area.h - b.h * std::min(area.w / b.w, area.h / b.h) - 16 * a_.s);
        rest.h = touch ? area.h * .42f : guide_shown() ? names.height : 0;
        rest.y = area.y + area.h - rest.h;
        if (rest.h > 0) up.h -= rest.h + 16 * a_.s;
        unit_on_ = 1;
        unit_->draw(a_.r, up);
        if (touch) { touch_buttons(rest); chips_on_ = 1; }
        else if (guide_shown()) draw_guide(names, rest);
        return;
    }
    if (l.beside == App::Beside::Buttons || touch_needed(shown_device_ && v_->has_button_art())) { touch_buttons(area); chips_on_ = 1; }
    else if (l.beside == App::Beside::Guide) draw_guide(guide(area.w, a_.s, area.h), area);
}

void PlayScreen::only_display() {
    const float m = shown_device_ ? 12 * a_.s : 0;
    SDL_FRect area{m, m, a_.w - 2 * m, a_.h - 2 * m};
    if (shown_device_) unit_on_ = 0;
    if (touch_needed(shown_device_ && v_->has_button_art())) {
        const float e = 14 * a_.s;
        if (a_.h > a_.w) { // upright: below the picture, which leaves the menu button free
            if (!shown_device_) area.y = menu_box().y + menu_box().h + 6 * a_.s;
            area.h = a_.h * (game_.info->layout == gw::Layout::Vertical ? .62f : .5f);
            touch_buttons({e, area.y + area.h + e, a_.w - 2 * e, a_.h - area.y - area.h - 2 * e});
        } else { // beside it
            chips_on_ = 0;
            chips_.clear();
            piece_hits_.clear();
            SDL_FRect all{e, e, a_.w - 2 * e, a_.h - 2 * e};
            if (pieces_wanted() && !unit_) return;
            if (pieces(all, true)) { whole(all); return; }
            const float row = 40 * a_.s, least = std::max(a_.w * .16f, 96 * a_.s);
            const auto b = shown_device_ ? v_->bounds() : v_->opening(0).box;
            const bool stacked = !shown_device_ && game_.info->layout == gw::Layout::Vertical;
            const float side = std::max(least, std::min(a_.w * .28f, (a_.w - (a_.h - row) * b.w / (b.h * (stacked ? 2 : 1))) / 2 - 2 * e)); // what a narrow picture leaves
            touch_buttons({e, a_.h * .3f, side - e, a_.h * .7f - e}, {a_.w - side, a_.h * .3f, side - e, a_.h * .7f - e}, {side + e, a_.h - row - 6 * a_.s, a_.w - 2 * side - 2 * e, row});
            area = {side + e, area.y, a_.w - 2 * side - 2 * e, a_.h - row - 12 * a_.s - area.y};
        }
        chips_on_ = 0;
    } else if (guide_shown()) {
        const auto g = guide_under(a_.w - 32 * a_.s, a_.s, a_.h, 0);
        area.h = a_.h - g.height - 20 * a_.s - area.y;
        draw_guide(g, {16 * a_.s, a_.h - g.height - 10 * a_.s, a_.w - 32 * a_.s, g.height});
    }
    whole(area);
}

// A few words that go away by themselves.
void PlayScreen::note_box() {
    if (note_time_ <= 0 || note_.empty() || paused()) return;
    auto& g = *a_.g;
    const float s = a_.s, size = 16 * s, pad = 16 * s;
    const std::string t = g.fit(note_, size, a_.w - 2 * pad - (menu_stays() ? 2 * (menu_box().x + menu_box().w + 4 * s) : 24 * s), Weight::SemiBold);
    const float w = g.text_width(t, size, Weight::SemiBold) + 2 * pad;
    const SDL_FRect b{std::round((a_.w - w) / 2), 14 * s, w, 36 * s};
    g.round(b, 18 * s, {theme.back.r, theme.back.g, theme.back.b, 225});
    g.text(t, b.x + pad, b.y + (b.h - size) / 2, size, theme.ink, Weight::SemiBold);
}

bool PlayScreen::tick(float dt) {
    bool news = false;
    if (note_time_ > 0 && (note_time_ -= dt) <= 0) news = a_.second_dirty = true;
    if (edit_.waiting > 0) { // the seconds are counted down on the screen
        const float was = std::ceil(edit_.waiting);
        edit_.waiting = std::max(0.f, edit_.waiting - dt);
        news |= std::ceil(edit_.waiting) != was;
    }
    if (mouse_ > 0 && !paused()) { const float was = mouse_; mouse_ = std::max(0.f, mouse_ - dt); news |= was < .5f || mouse_ < .5f; } // it fades at the end
    if (layout_held_ >= 0 && (layout_held_ += dt) > .5f) { layout_held_ = -1; swap_screens(); news = true; }
    if (hold_.id >= 0 && (hold_.time += dt) > .6f) { menu_open(true); news = true; }
    if (v_ && v_->update(run_->look(), a_.ghost)) news = a_.second_dirty = true;
    return news || (a_.dual() && a_.second_dirty);
}

void PlayScreen::frame() {
    auto& g = *a_.g;
    a_.window_w = a_.w; a_.window_h = a_.h; a_.window_s = a_.s;
    if (!paused()) for (auto& t : a_.second_events) pointer(600 + t.id, t.x, t.y, t.phase != 2);
    if (!a_.notice.empty()) { note(std::move(a_.notice), 5); a_.notice.clear(); }
    if (v_ && !busy_) {
        if (auto* e = a_.entry(game_.info->id); e && e->art != game_.art) reload_art(e->art);
        else if (shown_device_ != layout().device || loaded_quality_ * 1.3f < quality()) reload_art(game_.art); // the other pictures, or the same in more detail
        else if ((unit_below() || pieces_wanted()) && !unit_ && !unit_busy_) load_unit();
    }
    if (!a_.asks.empty() && !a_.panel) {
        App::Panel p;
        p.title = "Which game is this for?";
        note_time_ = 0;
        p.lines = {"The app could not tell which game " + a_.asks.front().name + " belongs to."};
        p.choices = {{"Use it for " + std::string(game_.info->title), [this] { a_.answer(game_.info->id); }}, {"Choose in the library", [this] { closed = true; }}, {"Skip it", [this] { a_.answer(""); }}};
        release_all();
        a_.open_panel(std::move(p));
    }
    rest();
    if (v_) run_->volume = a_.volume;
    // The game is drawn in quiet colours on black, or in those of the app; menus always in those of the app
    const auto game = [&](const std::function<void()>& draw) {
        const Palette keep = theme;
        if (a_.black) { theme = kDark; theme.back = {0, 0, 0}; theme.edge.a = 0; }
        g.fill({0, 0, a_.w, a_.h}, theme.back);
        if (v_) v_->edge = theme.edge;
        if (unit_) unit_->edge = theme.edge;
        if (error_.empty() && v_) draw();
        else {
            const std::string t = g.fit(!error_.empty() ? error_ : "Loading...", 20 * a_.s, a_.w - 32 * a_.s);
            g.text(t, (a_.w - g.text_width(t, 20 * a_.s)) / 2, a_.h / 2, 20 * a_.s, error_.empty() ? theme.soft : theme.alert);
        }
        theme = keep;
    };
    const auto dim = [&] { if (paused()) g.fill({0, 0, a_.w, a_.h}, {0, 0, 0, 150}); };
    const auto menus = [&] {
        if (!paused()) return;
        a_.with_panel([&] {
            if (edit_.open) { g.fill({0, 0, a_.w, a_.h}, theme.back); edit_frame(); }
            else if (menu_.open) menu_frame();
        });
    };
    const auto quiet = [&] { // the way into the menu
        if (paused()) return;
        if (menu_stays()) menu_button(.45f);
#ifndef GW_MOBILE
        else if (mouse_ > 0) menu_button(std::min(1.f, mouse_ / .5f));
#endif
    };
    // Drawing a display brings its buttons up to date; those on the other one stay as they are
    const auto forget = [&](int display) { if (chips_on_ == display) { chips_.clear(); piece_hits_.clear(); } if (unit_on_ == display) unit_on_ = -1; };
    if (!a_.dual()) {
        forget(0); forget(1);
        game([&] { only_display(); note_box(); quiet(); });
        dim();
        menus();
        return;
    }
    // The second display is redrawn only when what it shows has changed.
    std::string now = std::to_string(a_.swapped(kind())) + layout_name() + std::to_string(shown_device_) + std::to_string(edit_.open) + std::to_string(int(std::ceil(edit_.waiting))) + std::to_string(a_.show_keys) + std::to_string(int(a_.touch_look)) + std::to_string(unit_ != nullptr) + std::to_string(a_.guide[1]) + std::to_string(a_.black)
        + std::to_string(a_.volume) + error_ + (a_.panel ? a_.panel->title + std::to_string(a_.panel->sel) : "") + (note_time_ > 0 ? note_ : "") + (v_ ? "v" + std::to_string(v_->data->view) : "") + std::to_string(a_.last_pad != 0)
        + "m" + std::to_string(menu_.open) + std::to_string(int(menu_.page)) + std::to_string(menu_.sel) + std::to_string(int(menu_.scroll)) + menu_.note + std::to_string(a_.match) + std::to_string(theme.back.r)
        + std::to_string(int(a_.window_w)) + "x" + std::to_string(int(a_.window_h)) + std::to_string(mouse_ > 0 ? int(mouse_ * 60) * (mouse_ < .5f) + 1 : 0);
    for (auto& [i, who] : held_) if (!who.empty()) now += "," + std::to_string(i);
    if (now != second_shown_) { second_shown_ = now; a_.second_dirty = true; }
    const auto first = [&] { forget(0); game([&] { game_display(); note_box(); if (!a_.swapped(kind())) quiet(); }); dim(); if (paused()) pause_sign({0, 0, a_.w, a_.h}); };
    const auto other = [&] { forget(1); game([&] { other_display(); if (a_.swapped(kind())) quiet(); }); dim(); menus(); };
    if (a_.swapped(kind())) other(); else first();
    if (a_.second_dirty) a_.draw_second([&] { if (a_.swapped(kind())) first(); else other(); });
}

} // namespace ui
