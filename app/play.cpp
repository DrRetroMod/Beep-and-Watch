#include "app.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace ui {
using gw::Action;
namespace {

constexpr int kPress = 16000, kLetGo = 11000; // how far a stick or trigger counts as a button
}

std::string PlayScreen::view_key() const { return std::string(game_.info->id) + (a_.screen_only ? "#screen" : ""); }
std::string PlayScreen::saved_view() const {
    const auto v = a_.views.find(view_key());
    return v == a_.views.end() ? "" : v->second;
}

int PlayScreen::quality() const {
    if (a_.dual() || a_.screen_only) return 3000; // the LCD is shown close up
    return std::clamp(int(std::max(a_.w, a_.h) * 1.4f), 1600, 4096);
}

PlayScreen::PlayScreen(App& a, const Entry& e) : a_(a), game_{e.info, e.rom, e.art} {
    a.mark("game opening");
    const std::string view = saved_view();
    const int quality = loaded_quality_ = this->quality();
    a.loader->post([this, alive = alive_, app = &a, info = e.info, rom = e.rom, art = e.art, view, quality, only = a.screen_only] {
        std::shared_ptr<GameData> d = load_game(*info, rom, art, view, quality, only);
        app->finish([this, alive, d] {
            if (!*alive) return;
            busy_ = false;
            if (!d->error.empty()) { error_ = d->error; return; }
            if (!d->warning.empty()) { note_ = d->warning; note_time_ = 6; }
            v_ = std::make_unique<GameView>(std::make_unique<GameData>(std::move(*d)));
            v_->upload(a_.r);
            v_->make_edge(a_.r);
            a_.mark("game shown");
            std::ifstream f(std::filesystem::u8path(a_.state_path(*game_.info)), std::ios::binary);
            run_ = std::make_unique<Runner>(std::move(v_->data->machine), std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {}), a_.timing, a_.tap);
            run_->volume = a_.volume;
            if (!run_->sound_error().empty()) { note_ = "No sound: " + run_->sound_error(); note_time_ = 6; }
        });
    }, true);
}

PlayScreen::~PlayScreen() {
    *alive_ = false;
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
    if (down && a_.controls.bound(g, kPad, kSlotLibrary, src)) { closed = true; return; }
    if (down && a_.controls.bound(g, kPad, kSlotOptions, src)) { options(); return; }
    source(kPad, src, two_player(g) && SDL_GetGamepadPlayerIndexForID(id) > 0 ? 1 : 0, down);
}

void PlayScreen::pointer(int id, float x, float y, bool down) {
    int hit = -1;
    const bool window = id < 600; // 600 and up: fingers on the second display
    if (down && (!a_.dual() || window == a_.swap)) {
        for (auto& [b, i] : chips_) if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) hit = i;
        if (hit < 0 && v_ && !a_.screen_only) hit = v_->input_at(x, y);
    }
    const auto old = touches_.find(id);
    const int before = old == touches_.end() ? -1 : old->second;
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
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
        if (e.key.repeat) break;
        if (e.key.scancode == SDL_SCANCODE_ESCAPE || e.key.scancode == SDL_SCANCODE_AC_BACK) { closed = true; return; }
        if (e.key.scancode != SDL_SCANCODE_AC_BACK) a_.last_pad = 0;
        if (source(kKeys, e.key.scancode, 0, true)) return; // the user's own choice comes before the app's keys
        if (a_.controls.bound(*game_.info, kKeys, kSlotLibrary, e.key.scancode)) { closed = true; return; }
        if (a_.controls.bound(*game_.info, kKeys, kSlotOptions, e.key.scancode)) { options(); return; }
        switch (e.key.scancode) {
        case SDL_SCANCODE_TAB: if (a_.dual()) { a_.swap = !a_.swap; release_all(); a_.second_dirty = true; } return;
        case SDL_SCANCODE_V: change_view(); return;
        case SDL_SCANCODE_F: show_screen_only(!a_.screen_only); return;
        case SDL_SCANCODE_K: a_.show_keys = !a_.show_keys; return;
        case SDL_SCANCODE_M: a_.volume = a_.volume > 0 ? 0 : .7f; return;
        case SDL_SCANCODE_MINUS: a_.volume = std::max(0.f, a_.volume - .1f); return;
        case SDL_SCANCODE_EQUALS: a_.volume = std::min(1.f, a_.volume + .1f); return;
        default: return;
        }
    case SDL_EVENT_KEY_UP: source(kKeys, e.key.scancode, 0, false); break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP: pad(e.gbutton.which, e.gbutton.button, e.gbutton.down); break;
    case SDL_EVENT_GAMEPAD_REMOVED: release_all(); break; // whatever it held
    case SDL_EVENT_MOUSE_BUTTON_DOWN: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) pointer(0, a_.mx, a_.my, true); break;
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
    const bool want = away_ || edit_.open || bool(a_.panel);
    if (!run_ || want == resting_) return;
    resting_ = want;
    run_->pause(want);
}

void PlayScreen::show_screen_only(bool on) {
    a_.screen_only = on;
    release_all();
    a_.second_dirty = true;
    note_ = on ? "Showing the screen only" : "Showing the whole device";
    note_time_ = 2;
    if (v_) reload_art(game_.art);
}

// The LCD is shown larger now: load the artwork again in more detail if it was scaled down for the whole unit.
void PlayScreen::sharpen() { if (v_ && !busy_ && loaded_quality_ < quality()) reload_art(game_.art); }

void PlayScreen::options(int sel) {
    release_all();
    App::Panel p;
    p.title = "Options";
    p.sel = sel;
    // each setting changes at once and the menu stays open on it
    const auto add = [&](const std::string& text, std::function<void()> f) {
        const int at = int(p.choices.size());
        p.choices.push_back({text, [this, f, at] { f(); options(at); }});
    };
    add(a_.screen_only ? "Show: screen only" : "Show: whole device", [this] { show_screen_only(!a_.screen_only); });
    if (a_.second.w > 0) {
        add(a_.one_screen ? "Use: one screen" : "Use: both screens", [this] { a_.one_screen = !a_.one_screen; a_.second_dirty = true; sharpen(); });
        if (a_.dual()) {
            add(a_.swap ? "Buttons: on the top screen" : "Buttons: on the bottom screen", [this] { a_.swap = !a_.swap; a_.second_dirty = true; });
            if (game_.info->layout == gw::Layout::Vertical && !a_.screen_only)
                add(a_.close_up ? "Other screen: close-up" : "Other screen: half the device", [this] { a_.close_up = !a_.close_up; a_.second_dirty = true; });
        }
    }
#ifdef GW_MOBILE
    add(a_.show_keys ? "Touch buttons: shown" : "Touch buttons: only when needed", [this] { a_.show_keys = !a_.show_keys; a_.second_dirty = true; });
#else
    add(a_.show_keys ? "Key labels: shown" : "Key labels: hidden", [this] { a_.show_keys = !a_.show_keys; });
#endif
    add(a_.ghost <= 0 ? "Unlit LCD parts: hidden" : a_.ghost < .07f ? "Unlit LCD parts: faint" : "Unlit LCD parts: clear", [this] { a_.ghost = a_.ghost <= 0 ? .04f : a_.ghost < .07f ? .12f : 0; });
    if (v_ && v_->data->views.size() > 1) add("Artwork view: " + v_->data->views[v_->data->view].name, [this] { change_view(); });
    p.choices.push_back({"Import artwork", [this] { a_.art_panel(a_.entry(game_.info->id)); }});
    p.choices.push_back({"Change the controls", [this] { edit_ = {}; edit_.open = true; a_.second_dirty = true; }});
    p.choices.push_back({"Back to the game", [] {}});
    a_.open_panel(std::move(p));
}

// --- changing the controls ---------------------------------------------------

// The game's own actions, then the app's two.
std::vector<int> PlayScreen::edit_rows() const {
    auto s = slots_of(*game_.info);
    s.push_back(kSlotOptions);
    s.push_back(kSlotLibrary);
    return s;
}

void PlayScreen::edit_close() {
    edit_.open = false;
    a_.save_controls();
    a_.second_dirty = true;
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
    if (!v_ || busy_) return;
    const auto& d = *v_->data;
    // Only others of the kind that is shown now: the device, or the screen alone
    int to = d.view;
    do to = (to + 1) % int(d.views.size()); while (to != d.view && is_screen_view(d.views[to]) != is_screen_view(d.views[d.view]));
    if (to == d.view) { note_ = "This is the only view"; note_time_ = 2; return; }
    busy_ = true;
    auto next = std::make_shared<GameData>();
    next->views = d.views;
    next->view = to;
    const int quality = loaded_quality_ = this->quality();
    a_.loader->post([this, alive = alive_, app = &a_, next, art = game_.art, quality] {
        load_view_images(*next, art, quality);
        app->finish([this, alive, next] {
            if (!*alive) return;
            busy_ = false;
            auto& d = *v_->data;
            d.view = next->view;
            d.images = std::move(next->images);
            v_->upload(a_.r);
            v_->make_edge(a_.r);
            a_.views[view_key()] = note_ = d.views[d.view].name;
            note_time_ = 2;
            touches_.clear();
        });
    }, true);
}

// The artwork changed while the game is open: the machine carries on, only the pictures are replaced.
void PlayScreen::reload_art(const std::string& path) {
    busy_ = true;
    game_.art = path;
    auto next = std::make_shared<GameData>();
    next->info = game_.info;
    const int quality = loaded_quality_ = this->quality();
    const std::string view = saved_view();
    a_.loader->post([this, alive = alive_, app = &a_, next, path, view, quality, only = a_.screen_only] {
        load_art(*next, path, view, quality, only);
        app->finish([this, alive, next] {
            if (!*alive) return;
            busy_ = false;
            auto& d = *v_->data;
            d.views = std::move(next->views);
            d.view = next->view;
            d.images = std::move(next->images);
            release_all();
            v_->upload(a_.r);
            v_->make_edge(a_.r);
            a_.second_dirty = true;
            if (!next->warning.empty()) { note_ = next->warning; note_time_ = 6; }
        });
    }, true);
}

void PlayScreen::controls(SDL_FRect area, bool large) {
    auto& g = *a_.g;
    const float s = a_.s * (large ? 2.2f : 1), size = 14 * s, h = 28 * s, gap = 8 * s;
    chips_.clear();
    const bool two = two_player(*game_.info);
    struct Chip { std::string key, text; int input; float kw, w; };
    std::vector<std::vector<Chip>> rows(1);
    float x = 0;
    std::vector<float> widths;
    std::vector<int> order;
    for (int i = 0; i < game_.info->input_count; i++) order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&](int l, int r) {
        const auto &p = game_.info->inputs[l], &q = game_.info->inputs[r];
        return two && p.player != q.player ? p.player < q.player : p.action < q.action;
    });
    for (int pass = 0; pass < 2; pass++)
        for (int i : order) {
            const auto& in = game_.info->inputs[i];
            const bool system = in.action >= Action::GameA && in.action <= Action::Acl;
            if (in.action == Action::Cheat || system != (pass == 1)) continue;
            Chip c;
            const Device dev = a_.last_pad ? kPad : kKeys; // whichever was used last
            const auto bound = a_.controls.get(game_.info->id, dev, slot_of(*game_.info, in));
            c.text = slot_name(*game_.info, slot_of(*game_.info, in));
            c.key = bound.empty() ? c.text : source_name(dev, bound[0], a_.pad());
            if (two && !system) c.text = "P" + std::to_string(in.player + 1) + " " + c.text;
#ifdef GW_MOBILE
            if (dev == kKeys || large) c.key = c.text; // no keyboard to name
#endif
            c.input = i;
            c.kw = g.text_width(c.key, size, Weight::SemiBold) + 14 * s;
            c.w = c.kw + g.text_width(c.text, size) + 16 * s;
            if (c.text == c.key) { c.text.clear(); c.w = c.kw; }
            if (x > 0 && x + c.w > area.w) { widths.push_back(x - gap); rows.emplace_back(); x = 0; }
            x += c.w + gap;
            rows.back().push_back(c);
        }
    widths.push_back(x - gap);
    float y = large ? area.y + (area.h - rows.size() * (h + gap) + gap) / 2 : area.y + area.h - rows.size() * (h + gap);
    for (size_t r = 0; r < rows.size(); r++, y += h + gap) {
        float px = area.x + (area.w - widths[r]) / 2;
        for (auto& c : rows[r]) {
            const SDL_FRect b{px, y, c.w, h};
            const auto held = held_.find(c.input);
            const bool on = held != held_.end() && !held->second.empty();
            g.round(b, 6 * s, on ? theme.ink : a_.hover(b) ? theme.raised : theme.sunken);
            g.text(c.key, b.x + 7 * s, b.y + (h - size) / 2, size, on ? theme.back : theme.ink, Weight::SemiBold);
            if (!c.text.empty()) g.text(c.text, b.x + c.kw, b.y + (h - size) / 2, size, on ? theme.back : theme.soft);
            chips_.push_back({b, c.input});
            px += c.w + gap;
        }
    }
}

void PlayScreen::toolbar() {
    auto& g = *a_.g;
    const float s = a_.s, pad = 14 * s, bh = 32 * s;
    if (a_.button({pad, 10 * s, 84 * s, bh}, "Library")) closed = true;
    float right = a_.w - pad;
    const auto place = [&](const char* text, float w, bool on = false) {
        right -= w * s;
        const bool hit = a_.button({right, 10 * s, w * s, bh}, text, on);
        right -= 8 * s;
        return hit;
    };
    const bool slim = a_.w < 760 * s;
    if (place("Options", 84)) options();
    if (place("View", 64)) change_view();
    if (!slim && place("Screen only", 108, a_.screen_only)) show_screen_only(!a_.screen_only);
    float mw = 0;
    if (a_.mode_button(right, 10 * s, bh, mw, slim)) a_.next_mode();
    right -= mw + 8 * s;
    if (a_.dual()) {
        if (place("Swap", 64)) { a_.swap = !a_.swap; release_all(); a_.second_dirty = true; }
    }
    // volume
    const SDL_FRect vol{right - 104 * s, 10 * s, 96 * s, bh};
    if (vol.x > pad + 96 * s) {
        g.round({vol.x, vol.y + bh / 2 - 2 * s, vol.w, 4 * s}, 2 * s, theme.sunken);
        g.round({vol.x, vol.y + bh / 2 - 2 * s, vol.w * a_.volume, 4 * s}, 2 * s, theme.ink);
        g.round({vol.x + vol.w * a_.volume - 7 * s, vol.y + bh / 2 - 7 * s, 14 * s, 14 * s}, 7 * s, a_.volume > 0 ? theme.ink : theme.alert);
        if (a_.pressed && a_.hover({vol.x - 8 * s, vol.y, vol.w + 16 * s, vol.h})) a_.volume = std::clamp((a_.mx - vol.x) / vol.w, 0.f, 1.f);
    }
    const std::string vt = a_.volume > 0 ? "Volume" : "Muted";
    float vx = vol.x - g.text_width(vt, 14 * s) - 14 * s;
    const float tx = pad + 100 * s;
    if (vx > tx) g.text(vt, vx, 19 * s, 14 * s, theme.soft); else vx = vol.x;
    const std::string title = note_time_ > 0 ? note_ : game_.info->title;
    if (vx - tx > 60 * s) g.text(g.fit(title, 18 * s, vx - tx - 16 * s, Weight::SemiBold), tx, 17 * s, 18 * s, theme.ink, Weight::SemiBold);
}

// What each display shows of a unit with two LCDs above each other: its half of the device, or of the picture of the LCDs.
gw::RectF PlayScreen::lcd_half(int i) const {
    if (a_.screen_only && !is_screen_view(v_->data->views[v_->data->view])) return v_->lcd_bounds(i);
    const auto b = v_->bounds();
    return {b.x, b.y + i * b.h / 2, b.w, b.h / 2};
}

void PlayScreen::upper(SDL_FRect area) {
    a_.g->fill(area, theme.back);
    if (!v_) return;
    if (game_.info->layout == gw::Layout::Horizontal) { // both LCDs side by side, without the hinge between them
        const float gap = 6 * a_.s, w = (area.w - gap) / 2;
        for (int i = 0; i < 2; i++) {
            const auto lcd = v_->lcd_bounds(i);
            v_->draw(a_.r, {area.x + i * (w + gap), area.y, w, area.h}, &lcd, false);
        }
        return;
    }
    const auto b = v_->bounds();
    gw::RectF part;
    if (game_.info->layout == gw::Layout::Vertical) part = a_.close_up && !a_.screen_only ? v_->lcd_bounds(0) : lcd_half(0);
    else part = a_.screen_only && is_screen_view(v_->data->views[v_->data->view]) ? b : v_->lcd_bounds(-1);
    v_->draw(a_.r, area, &part, false);
}

// Only the LCDs, as large as they fit.
void PlayScreen::screens(SDL_FRect area) {
    const auto& view = v_->data->views[v_->data->view];
    const auto& items = view.items;
    if (is_screen_view(view) || std::none_of(items.begin(), items.end(), [](const gw::LayoutItem& i) { return i.screen >= 0; })) { v_->draw(a_.r, area, nullptr, false); return; }
    // This artwork has no such view: cut the LCDs out of the device
    const bool across = game_.info->layout == gw::Layout::Horizontal, down = game_.info->layout == gw::Layout::Vertical;
    const int n = across || down ? 2 : 1;
    const float gap = 6 * a_.s, w = across ? (area.w - gap) / 2 : area.w, h = down ? (area.h - gap) / 2 : area.h;
    for (int i = 0; i < n; i++) {
        const auto lcd = v_->lcd_bounds(n == 1 ? -1 : i);
        const float k = std::min(w / lcd.w, h / lcd.h); // against each other, not each in the middle of its half
        const float x = across ? (i ? area.x + w + gap : area.x + w - lcd.w * k) : area.x, y = down ? (i ? area.y + h + gap : area.y + h - lcd.h * k) : area.y;
        v_->draw(a_.r, {x, y, across ? lcd.w * k : w, down ? lcd.h * k : h}, &lcd, false);
    }
}

// The part with the buttons, plus key labels when wanted or when there are no buttons to press in the picture.
void PlayScreen::lower(SDL_FRect area) {
    if (!v_) return;
    const bool dual = a_.dual(), tall = game_.info->layout == gw::Layout::Vertical;
    if (dual && a_.screen_only && !tall) { controls(area, true); return; } // the LCDs are on the other screen
    const bool unit = !a_.screen_only && v_->has_button_art();
#if defined(GW_IOS)
    const bool needed = !unit && !a_.last_pad;
#elif defined(GW_MOBILE)
    const bool needed = !unit && (!SDL_HasGamepad() || (dual && !a_.screen_only));
#else
    const bool needed = !unit && dual;
#endif
    if (a_.show_keys || needed) {
        controls(area);
        if (!chips_.empty()) area.h = chips_.front().first.y - area.y - 10 * a_.s;
    } else chips_.clear();
    if (a_.screen_only) {
        if (!dual) { screens(area); return; }
        const auto lcd = lcd_half(1);
        v_->draw(a_.r, area, &lcd, false);
        return;
    }
    const auto b = v_->bounds();
    const gw::RectF half{b.x, b.y + b.h / 2, b.w, b.h / 2};
    v_->draw(a_.r, area, dual && tall ? &half : nullptr);
}

// The units show the time until a game is chosen, which newcomers cannot know.
void PlayScreen::start_hint(SDL_FRect area) {
    if (started_ || a_.starts >= 3 || a_.panel) return;
    int a = -1;
    for (int i = 0; i < game_.info->input_count; i++) if (game_.info->inputs[i].action == Action::GameA) a = i;
    if (a < 0) return;
    const Device dev = a_.last_pad ? kPad : kKeys;
    const auto bound = a_.controls.get(game_.info->id, dev, slot_of(*game_.info, game_.info->inputs[a]));
    const std::string start = slot_name(*game_.info, slot_of(*game_.info, game_.info->inputs[a]));
    std::string t = "Press " + start + " to start";
#ifdef GW_MOBILE
    const bool name = dev == kPad;
#else
    const bool name = true;
#endif
    if (name && !bound.empty()) t = "Press " + source_name(dev, bound[0], a_.pad()) + " (" + start + ") to start";
    auto& g = *a_.g;
    const float s = a_.s, size = 18 * s, w = g.text_width(t, size, Weight::SemiBold) + 36 * s;
    const SDL_FRect b{area.x + (area.w - w) / 2, area.y + 10 * s, w, 40 * s};
    g.round(b, 20 * s, theme.ink);
    g.text(t, b.x + 18 * s, b.y + (b.h - size) / 2, size, theme.back, Weight::SemiBold);
}

bool PlayScreen::tick(float dt) {
    bool news = false;
    if (note_time_ > 0 && (note_time_ -= dt) <= 0) news = true;
    if (edit_.waiting > 0) { // the seconds are counted down on the screen
        const float was = std::ceil(edit_.waiting);
        edit_.waiting = std::max(0.f, edit_.waiting - dt);
        news |= std::ceil(edit_.waiting) != was;
    }
    if (v_ && v_->update(run_->look(), a_.ghost)) news = a_.second_dirty = true;
    return news || (a_.dual() && a_.second_dirty);
}

void PlayScreen::frame() {
    auto& g = *a_.g;
    if (!a_.panel && !edit_.open) for (auto& t : a_.second_events) pointer(600 + t.id, t.x, t.y, t.phase != 2);
    if (!a_.notice.empty()) { note_ = std::move(a_.notice); note_time_ = 5; a_.notice.clear(); }
    if (v_ && !busy_) if (auto* e = a_.entry(game_.info->id); e && e->art != game_.art) reload_art(e->art);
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
    if (v_) {
        v_->edge = theme.edge;
        run_->volume = a_.volume;
    }
    const auto with_controls = [&] { a_.with_panel([&] {
        const float s = a_.s, bar = 52 * s, pad = 14 * s;
        if (edit_.open) { edit_frame(); return; }
        toolbar();
        if (error_.empty() && v_) { lower({pad, bar, a_.w - 2 * pad, a_.h - bar - pad}); start_hint({pad, bar, a_.w - 2 * pad, a_.h - bar - pad}); return; }
        const std::string t = !error_.empty() ? error_ : "Loading...";
        g.text(t, (a_.w - g.text_width(t, 20 * s)) / 2, a_.h / 2, 20 * s, error_.empty() ? theme.soft : theme.alert);
    }); };
    const auto display = [&] { upper({0, 0, a_.w, a_.h}); };
    if (!a_.dual()) { with_controls(); return; }

    // The second display is redrawn only when what it shows has changed.
    std::string now = std::to_string(a_.swap) + std::to_string(a_.close_up) + std::to_string(a_.screen_only) + std::to_string(edit_.open) + std::to_string(int(std::ceil(edit_.waiting))) + std::to_string(a_.show_keys) + std::to_string(a_.volume) + error_ + (a_.panel ? a_.panel->title + std::to_string(a_.panel->sel) : "") + (note_time_ > 0 ? note_ : "") + (v_ ? "v" + std::to_string(v_->data->view) : "");
    for (auto& [i, who] : held_) if (!who.empty()) now += "," + std::to_string(i);
    if (now != second_shown_) { second_shown_ = now; a_.second_dirty = true; }
    if (a_.swap) with_controls(); else display();
    if (a_.second_dirty) a_.draw_second([&] { if (a_.swap) display(); else with_controls(); });
}

} // namespace ui
