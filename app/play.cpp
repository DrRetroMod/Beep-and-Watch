#include "app.h"
#include "helper.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <tuple>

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
            run_ = std::make_unique<Runner>(std::move(v_->data->machine), std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {}), a_.timing, a_.tap, std::move(v_->data->twin), a_.follow_clock());
            run_->volume = a_.volume;
            if (f) if (const auto n = a_.players.find(game_.info->id); n != a_.players.end()) two_ = n->second;
            if (!run_->sound_error().empty()) note("No sound: " + run_->sound_error(), 6);
            // The units show the time until a game is chosen, which newcomers cannot know
#ifdef GW_MOBILE
            const bool fingers = !a_.last_pad;
#else
            const bool fingers = false;
#endif
            start_open();
            if (!start_.open && note_time_ <= 0 && a_.starts < 3 && !guide_shown()) for (auto& h : hints()) if (h.text == "Game A" || h.key == "Game A") note("Press " + (fingers ? "Game A" : h.text.empty() ? h.key : h.key + " (" + h.text + ")") + " to start", 6);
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

// Games that two people can play at once, each with buttons of their own
static bool for_two(const gw::GameInfo& g) { return two_player(g) || std::string(g.id).rfind("gnw_judge", 0) == 0; }

void PlayScreen::players(int n) {
    if (n == two_) return;
    two_ = n;
    if (n) a_.players[game_.info->id] = n; else a_.players.erase(game_.info->id);
    a_.save_settings();
    a_.second_dirty = true;
}

void PlayScreen::tap(int input) { // the play thread makes even this long enough
    set(input, 4000, true);
    set(input, 4000, false);
}

void PlayScreen::set(int input, int source, bool down) {
    if (!run_ || input < 0) return;
    if (game_.info->inputs[input].action == Action::Acl) { if (down) ask_reset(); return; } // it clears everything, so it never gets to the unit unasked
    auto& h = held_[input];
    const bool was = !h.empty();
    if (down) h.insert(source); else h.erase(source);
    if (was != !h.empty()) run_->set_input(input, !h.empty());
    if (const auto act = game_.info->inputs[input].action; down && for_two(*game_.info) && (act == Action::GameA || act == Action::GameB)) players(act == Action::GameA ? 1 : 2);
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
    const int id = (d == kPad ? 2000 + player * 500 : 5000) + src;
    if (!down) { // whatever it pressed, even if it would be something else by now
        for (int i = 0; i < g.input_count; i++) if (const auto h = held_.find(i); h != held_.end() && h->second.count(id)) { set(i, id, false); any = true; }
        return any;
    }
    const bool alone = two_ == 1, judge = for_two(g) && !two_player(g); // after Game A everything is player 1
    for (int i = 0; i < g.input_count; i++) {
        const int slot = slot_of(g, g.inputs[i]);
        if (slot < 0) continue;
        bool on = a_.controls.bound(g, d, slot, src);
        if (slot >= 100) {
            if (alone) on = slot < 200 && (on || (d == kKeys && a_.controls.bound(g, d, slot + 100, src)));
            else if (d == kPad) on = on && slot / 100 == player + 1; // each player has a controller
        } else if (judge && !alone && d == kPad && player) { // the unit has a pair of buttons for each player: the second controller is all for the right one
            if (slot == int(Action::LUp) || slot == int(Action::LDown)) on = false;
            else if (slot == int(Action::RUp) || slot == int(Action::RDown)) on = on || a_.controls.bound(g, d, slot - int(Action::RUp) + int(Action::LUp), src);
        }
        if (!on) continue;
        any = true;
        set(i, id, true);
        if (paused()) return true; // it was ACL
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
    source(kPad, src, for_two(g) && SDL_GetGamepadPlayerIndexForID(id) > 0 ? 1 : 0, down);
}

// Where one stick points up, down, left and right, a slanted push means the stronger direction, and that one stays until
// the other is clearly stronger. Returns whether this was such a stick.
bool PlayScreen::stick(const SDL_GamepadAxisEvent& e) {
    if (e.axis > SDL_GAMEPAD_AXIS_RIGHTY) return false;
    const int ax = e.axis / 2 * 2, ay = ax + 1;
    const auto& g = *game_.info;
    const auto means = [&](int axis) {
        for (int s : slots_of(g)) for (const bool positive : {false, true}) if (a_.controls.bound(g, kPad, s, axis_source(axis, positive))) return true;
        return false;
    };
    raw_[{e.which, e.axis}] = e.value;
    if (!means(ax) || !means(ay)) return false;
    auto* pad = SDL_GetGamepadFromID(e.which); // both as they are now, or the one reported first would count for a moment
    const int x = pad ? SDL_GetGamepadAxis(pad, SDL_GamepadAxis(ax)) : raw_[{e.which, ax}], y = pad ? SDL_GetGamepadAxis(pad, SDL_GamepadAxis(ay)) : raw_[{e.which, ay}];
    const auto held = [&](int axis) { return axes_.count({e.which, axis_source(axis, false)}) || axes_.count({e.which, axis_source(axis, true)}); };
    const bool hx = held(ax), hy = held(ay);
    const auto far = [](int v, bool was) { return std::abs(v) > (was ? kLetGo : kPress); };
    bool on_x = far(x, hx), on_y = far(y, hy);
    if (on_x && on_y) {
        const float more = std::abs(float(x)) / std::max(1.f, std::abs(float(y)));
        on_x = hx && !hy ? more > .8f : hy && !hx ? more > 1.25f : more >= 1;
        on_y = !on_x;
    }
    const std::pair<int, bool> now[] = {{axis_source(ax, false), on_x && x < 0}, {axis_source(ax, true), on_x && x > 0}, {axis_source(ay, false), on_y && y < 0}, {axis_source(ay, true), on_y && y > 0}};
    for (const bool press : {false, true}) for (auto& [src, on] : now) { // first let go, then press
        const auto key = std::make_pair(e.which, src);
        if (on != press || on == (axes_.count(key) > 0)) continue;
        a_.redraw();
        if (on) axes_.insert(key); else axes_.erase(key);
        this->pad(e.which, src, on);
        if (menu_.open) return true; // it was the user's button for the menu
    }
    return true;
}

void PlayScreen::pointer(int id, float x, float y, bool down, bool first) {
    if (shut_.count(id)) { if (!down) shut_.erase(id); return; }
    int hit = -1;
    const bool window = id < 600; // 600 and up: fingers on the second display
    const int display = a_.dual() && window == a_.swapped(kind()) ? 1 : 0;
    if (down && touches_.find(id) == touches_.end() && !(hold_.id == id && id > 0)) { // a finger or the mouse that comes down on the way into the menu
        const auto on = [&](const SDL_FRect& b) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; };
        bool menu = display == pad_menu_on_ && on(pad_menu_);
        for (auto& [d, b] : menu_spots_) menu |= d == display && on(b);
        if (menu) { menu_open(true); return; }
    }
    if (down) {
        if (display == chips_on_) for (auto& [b, i] : chips_) if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) hit = i;
        if (hit < 0 && display == chips_on_ && !piece_hits_.empty()) hit = GameView::pick(piece_hits_, *game_.info, x, y);
        if (hit < 0 && v_ && display == unit_on_) hit = (unit_ && unit_below() ? *unit_ : *v_).input_at(x, y);
    }
    if (hit >= 0 && game_.info->inputs[hit].action == Action::Acl) { // asks first, and only when it is really pressed, not when a finger slides over it
        if (first) { touches_.erase(id); ask_reset(id); return; }
        hit = -1;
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

// --- before the game begins --------------------------------------------------

void PlayScreen::start_open() {
    if (!run_ || !a_.helper_pad() || a_.at_start == App::AtStart::Never || (a_.at_start == App::AtStart::First && a_.start_shown.count(game_.info->id))) return;
    start_ = {};
    start_.open = true;
    start_.left = float(a_.start_shuts);
    if (a_.start_shown.insert(game_.info->id).second) a_.save_settings();
    int n = 0; // what is held already, on the way here from the list, does not close it
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    for (int i = 0; i < n; i++) if (auto* p = SDL_GetGamepadFromID(ids[i])) for (int x = 0; x < SDL_GAMEPAD_AXIS_COUNT; x++) for (const bool positive : {false, true})
        if (const int v = SDL_GetGamepadAxis(p, SDL_GamepadAxis(x)); (positive ? v : -v) > kPress) axes_.insert({ids[i], axis_source(x, positive)});
    SDL_free(ids);
    rest();
    changed();
}

void PlayScreen::start_close() {
    start_ = {};
    a_.clicked = false;
    changed();
}

// Whatever closes it does nothing in the game: a press ends here, a stick counts as pushed already, a finger is ignored until it is lifted.
bool PlayScreen::start_event(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN: if (!e.key.repeat) start_close(); return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: a_.last_pad = e.gbutton.which; start_close(); return true;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        for (const bool positive : {false, true}) {
            const auto key = std::make_pair(e.gaxis.which, axis_source(e.gaxis.axis, positive));
            const bool was = axes_.count(key) > 0, on = (positive ? e.gaxis.value : -int(e.gaxis.value)) > (was ? kLetGo : kPress);
            if (on == was) continue;
            if (!on) { axes_.erase(key); continue; }
            axes_.insert(key);
            a_.last_pad = e.gaxis.which;
            start_close();
        }
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) { shut_.insert(0); start_close(); } return true;
    case SDL_EVENT_FINGER_DOWN: shut_.insert(1 + int(e.tfinger.fingerID % 500)); start_close(); return true;
    case SDL_EVENT_GAMEPAD_REMOVED: if (!a_.helper_pad()) start_close(); return false;
    }
    return false; // releases, and what the system reports
}

// From the menu: every button lights up and does nothing else. What opens the menu closes it.
void PlayScreen::show_buttons() {
    release_all();
    start_ = {};
    start_.open = start_.show = true;
    menu_.list.shut = true;
    changed();
}

SDL_FRect PlayScreen::letters_box(float* size) const {
    const float s = a_.s, text = std::max(a_.second.w > 0 ? helper_text(a_.second.main_dpi) : 0, 14 * s), h = std::max(text * 1.5f, 34 * s), edge = std::min(24 * s, a_.h * .035f);
    const float w = std::min(a_.w - 2 * edge, text * 22);
    if (size) *size = text;
    return {(a_.w - w) / 2, a_.h - 2 * edge - std::max(text, std::min(17 * s, a_.w * .042f)) - h, w, h};
}
bool PlayScreen::show_event(const SDL_Event& e) {
    const auto on_letters = [&](float x, float y) {
        const auto b = letters_box();
        if (x < b.x || y < b.y || x >= b.x + b.w || y >= b.y + b.h) return false;
        next_letters(a_);
        changed();
        return true;
    };
    const auto close = [&] { start_close(); menu_.list.shut = a_.pressed; };
    const auto turn = [&](int src, bool on) {
        if (on && a_.controls.bound(*game_.info, kPad, kSlotMenu, src)) { close(); return; }
        if (on ? start_.down.insert(src).second : start_.down.erase(src) > 0) changed();
    };
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
        if (!e.key.repeat && (e.key.scancode == SDL_SCANCODE_ESCAPE || e.key.scancode == SDL_SCANCODE_AC_BACK || a_.controls.bound(*game_.info, kKeys, kSlotMenu, e.key.scancode))) close();
        return true;
    case SDL_EVENT_KEY_UP: return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if (e.gbutton.down) a_.last_pad = e.gbutton.which;
        turn(e.gbutton.button, e.gbutton.down);
        return true;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        for (const bool positive : {false, true}) {
            const int src = axis_source(e.gaxis.axis, positive);
            const bool was = start_.down.count(src) > 0, on = (positive ? e.gaxis.value : -int(e.gaxis.value)) > (was ? kLetGo : kPress);
            if (on != was) turn(src, on);
            if (!start_.open) break;
        }
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) { const float k = SDL_GetWindowPixelDensity(a_.window); if (on_letters(e.button.x * k, e.button.y * k)) return true; shut_.insert(0); start_close(); menu_.list.shut = true; } return true;
    case SDL_EVENT_FINGER_DOWN: if (on_letters(e.tfinger.x * a_.w, e.tfinger.y * a_.h)) return true; shut_.insert(1 + int(e.tfinger.fingerID % 500)); start_close(); menu_.list.shut = true; return true;
    case SDL_EVENT_GAMEPAD_REMOVED: if (!a_.helper_pad()) close(); return false;
    }
    return false;
}

void PlayScreen::helper_page(const std::string& below) {
    auto& g = *a_.g;
    const float s = a_.s, pad = 24 * s, least = std::max(a_.second.w > 0 ? helper_text(start_.open || !a_.swapped(kind()) ? a_.second.main_dpi : a_.second.dpi) : 0, 14 * s), big = std::max(least, std::min(34 * s, a_.w * .07f)), small = std::max(least, std::min(17 * s, a_.w * .042f));
    g.fill({0, 0, a_.w, a_.h}, theme.back);
    const auto centre = [&](const std::string& t, float y, float size, Color c, Weight w) { while (size > 6 && g.text_width(t, size, w) > a_.w - 2 * pad) size *= .97f; g.text(t, (a_.w - g.text_width(t, size, w)) / 2, y, size, c, w); };
    const float edge = std::min(pad, a_.h * .035f);
    centre(game_.info->title, edge, big, theme.ink, Weight::SemiBold);
    if (!below.empty()) centre(below, a_.h - edge - small, small, theme.soft, Weight::Medium);
    const float top = edge + big + 8 * s, low = start_.show ? a_.h - letters_box().y + 8 * s : below.empty() ? edge : edge + small + 8 * s;
    if (const auto id = a_.helper_pad()) draw_helper(g, helper_for(*game_.info, a_.controls, SDL_GetGamepadFromID(id), a_.back_key), {pad, top, a_.w - 2 * pad, a_.h - top - low}, least, start_.down, check_);
}

std::string PlayScreen::helper_test() {
    std::string out;
    const Controls keep = a_.controls;
    for (const bool show : {false, true}) for (int round = 0; round < 4; round++) {
        a_.controls = keep;
        if (round) mix_controls(a_.controls, *game_.info, round);
        HelperCheck c;
        check_ = &c;
        start_ = {};
        start_.open = true;
        start_.show = show;
        start_frame();
        const float least = a_.second.w > 0 ? helper_text(a_.second.main_dpi) : 14 * a_.s;
        const std::string bad = helper_problems(helper_for(*game_.info, a_.controls, SDL_GetGamepadFromID(a_.helper_pad()), a_.back_key), a_.controls, *game_.info, c, {0, 0, a_.w, show ? letters_box().y : a_.h}, least);
        if (!bad.empty()) out += "\n  " + std::string(show ? "to try, " : "") + std::string(round ? "changed " + std::to_string(round) : "usual") + bad;
    }
    a_.controls = keep;
    check_ = nullptr;
    start_ = {};
    return out.empty() ? "helper ok" : "helper" + out;
}

void PlayScreen::start_frame() {
    a_.modal = {}; // the box underneath is not there now: the press that closes this is not one beside it
    std::string t = "Press any button to start";
    if (start_.show) {
        const auto all = a_.controls.all(*game_.info, kPad);
        const auto menu = all.find(kSlotMenu);
        t = a_.back_key ? "Press the buttons to try them. Back closes this." : menu != all.end() && !menu->second.empty() ? "Press the buttons to try them. " + source_name(kPad, menu->second[0], SDL_GetGamepadFromID(a_.helper_pad())) + " closes this." : "Press the buttons to try them. Tap to close this.";
    }
    helper_page(t);
    if (!start_.show) return;
    float size = 0;
    const auto b = letters_box(&size);
    const std::string label = "Letters: " + letters_name(SDL_GetGamepadFromID(a_.helper_pad()));
    size *= std::min(1.f, (b.w - 20 * a_.s) / a_.g->text_width(label, size, Weight::SemiBold));
    a_.g->outline(b, 8 * a_.s, std::max(1.f, 1.5f * a_.s), theme.ink, theme.back);
    a_.g->text(label, b.x + (b.w - a_.g->text_width(label, size, Weight::SemiBold)) / 2, b.y + (b.h - size) / 2, size, theme.ink, Weight::SemiBold);
}

// The menu's own page or the controls are open: the names go next to them. Other pages change how the game looks, so there the game stays.
bool PlayScreen::helper_beside() const {
    return a_.dual() && !start_.open && run_ && a_.helper_pad() && (edit_.open || (menu_.open && menu_.page == Page::Main));
}

void PlayScreen::event(const SDL_Event& e) {
    if (start_.open && (start_.show ? show_event(e) : start_event(e))) return;
    // A stick or trigger pushed far enough is a button like any other
    if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
        if (!edit_.open && !menu_.open && stick(e.gaxis)) return;
        for (const bool positive : {false, true}) {
            const int src = axis_source(e.gaxis.axis, positive), v = positive ? e.gaxis.value : -int(e.gaxis.value);
            const auto key = std::make_pair(e.gaxis.which, src);
            const bool was = axes_.count(key) > 0, on = v > (was ? kLetGo : kPress);
            if (on == was) continue;
            a_.redraw();
            if (on) axes_.insert(key); else axes_.erase(key);
            if (edit_.open) { if (on) edit_.press(kPad, src, e.gaxis.which); }
            else if (menu_.open) { if (on) { SDL_Event b{}; b.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN; b.gbutton.which = e.gaxis.which; b.gbutton.button = SDL_GAMEPAD_BUTTON_INVALID & 0xff;
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) b.gbutton.button = positive ? SDL_GAMEPAD_BUTTON_DPAD_DOWN : SDL_GAMEPAD_BUTTON_DPAD_UP;
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) b.gbutton.button = positive ? SDL_GAMEPAD_BUTTON_DPAD_RIGHT : SDL_GAMEPAD_BUTTON_DPAD_LEFT;
                if (a_.controls.bound(*game_.info, kPad, kSlotMenu, src)) menu_close(); else menu_event(b); } }
            else pad(e.gaxis.which, src, on);
        }
        return;
    }
    if (edit_.open) {
        const bool used = edit_.event(e);
        if (!edit_.open) { menu_.list.shut = a_.pressed; changed(); }
        if (used) return;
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
    case SDL_EVENT_MOUSE_BUTTON_DOWN: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT && !(mouse_ > 0 && a_.hover(menu_box()))) pointer(0, a_.mx, a_.my, true, true); break;
    case SDL_EVENT_MOUSE_BUTTON_UP: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) pointer(0, a_.mx, a_.my, false); break;
    case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: pointer(1 + int(e.tfinger.fingerID % 500), e.tfinger.x * a_.w, e.tfinger.y * a_.h, true, e.type == SDL_EVENT_FINGER_DOWN); break;
    case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED: pointer(1 + int(e.tfinger.fingerID % 500), 0, 0, false); break;
    // touching the second display takes focus from the window; the game carries on
    case SDL_EVENT_WINDOW_FOCUS_LOST: if (!a_.dual()) release_all(); break;
    case SDL_EVENT_WILL_ENTER_BACKGROUND: release_all(); away_ = true; rest(); save_state(); break;
    case SDL_EVENT_DID_ENTER_FOREGROUND: away_ = false; rest(); break;
    }
}

// --- test --------------------------------------------------------------------

std::string PlayScreen::input_test() {
    if (!run_) return "no game";
    const auto& g = *game_.info;
    std::string bad;
    int checks = 0;
    SDL_Joystick* joy[2] = {};
    SDL_Gamepad* pads[2] = {};
    for (int i = 0; i < 2; i++) {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
        joy[i] = SDL_OpenJoystick(id);
        pads[i] = SDL_OpenGamepad(id);
        if (!joy[i] || !pads[i]) return "no virtual controllers";
        SDL_SetGamepadPlayerIndex(pads[i], i);
        for (int x : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) SDL_SetJoystickVirtualAxis(joy[i], x, SDL_JOYSTICK_AXIS_MIN); // let go
    }
    const auto pump = [&] {
        SDL_UpdateGamepads();
        SDL_Event e;
        while (SDL_PeepEvents(&e, 1, SDL_GETEVENT, SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_GAMEPAD_BUTTON_UP) > 0) event(e);
    };
    const auto press = [&](Device d, int src, int player, bool down) {
        if (d == kKeys) { SDL_Event e{}; e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP; e.key.scancode = SDL_Scancode(src); e.key.down = down; event(e); return; }
        if (src >= 100) SDL_SetJoystickVirtualAxis(joy[player], (src - 100) / 2, Sint16(!down ? (src >= axis_source(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, false) ? SDL_JOYSTICK_AXIS_MIN : 0) : (src - 100) % 2 ? 32000 : -32000));
        else SDL_SetJoystickVirtualButton(joy[player], src, down);
        pump();
    };
    const auto push = [&](int x, int y) { SDL_SetJoystickVirtualAxis(joy[0], SDL_GAMEPAD_AXIS_LEFTX, Sint16(x)); SDL_SetJoystickVirtualAxis(joy[0], SDL_GAMEPAD_AXIS_LEFTY, Sint16(y)); pump(); };
    const auto held = [&] { std::set<int> s; for (auto& [i, h] : held_) if (!h.empty()) s.insert(slot_of(g, g.inputs[i])); return s; };
    const auto expect = [&](std::set<int> want, const std::string& what) {
        checks++;
        const auto is = held();
        if (is == want) return;
        bad += "\n  " + what + ": holds";
        for (int s : is) bad += " " + slot_name(g, s) + "/" + std::to_string(s);
        bad += ", not";
        for (int s : want) bad += " " + slot_name(g, s) + "/" + std::to_string(s);
    };
    release_all();
    pump();
    const int acl = int(Action::Acl);
    players(two_player(g) ? 2 : 0);
    for (int s : slots_of(g)) for (const Device d : {kPad, kKeys}) {
        if (s == acl || s % 100 == int(Action::GameA) || s % 100 == int(Action::GameB)) continue; // below; and these change who plays
        const auto all = a_.controls.get(g.id, d, s);
        const int p = s >= 200 ? 1 : 0;
        const std::string n = slot_name(g, s) + (d == kPad ? " pad " : " key ");
        for (int src : all) { press(d, src, p, true); expect({s}, n + std::to_string(src)); press(d, src, p, false); expect({}, n + std::to_string(src) + " let go"); }
        if (all.size() > 1) { // two ways at once, one let go
            press(d, all[0], p, true); press(d, all[1], p, true); press(d, all[0], p, false); expect({s}, n + "still held by the other"); press(d, all[1], p, false); expect({}, n + "both let go");
        }
    }
    const auto slots = slots_of(g);
    const auto has = [&](int s) { return std::find(slots.begin(), slots.end(), s) != slots.end(); };
    const int o = two_player(g) ? 100 : 0, up = o + int(Action::Up), down = o + int(Action::Down), left = o + int(Action::Left), right = o + int(Action::Right);
    if (has(up) && has(down) && has(left) && has(right) && a_.controls.bound(g, kPad, left, axis_source(SDL_GAMEPAD_AXIS_LEFTX, false))) {
        push(20000, 30000); expect({down}, "slanted, mostly down");
        push(29000, 28000); expect({down}, "just past the middle: still down");
        push(31000, 20000); expect({right}, "clearly right");
        push(25000, 27000); expect({right}, "just past the middle: still right");
        push(-30000, -9000); expect({left}, "over to the left");
        push(0, 0); expect({}, "stick let go");
        press(kPad, SDL_GAMEPAD_BUTTON_DPAD_UP, 0, true); press(kPad, SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0, true); expect({up, left}, "D-pad: both");
        press(kPad, SDL_GAMEPAD_BUTTON_DPAD_UP, 0, false); press(kPad, SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0, false); expect({}, "D-pad let go");
    }
    if (two_player(g)) {
        const int hit = int(Action::Button1);
        players(1);
        press(kPad, SDL_GAMEPAD_BUTTON_SOUTH, 1, true); expect({100 + hit}, "alone: the second controller is player 1");
        players(2); press(kPad, SDL_GAMEPAD_BUTTON_SOUTH, 1, false); expect({}, "let go after the game changed");
        press(kPad, SDL_GAMEPAD_BUTTON_SOUTH, 1, true); expect({200 + hit}, "two: the second controller is player 2");
        players(1); press(kPad, SDL_GAMEPAD_BUTTON_SOUTH, 1, false); expect({}, "let go after the game changed back");
        press(kKeys, SDL_SCANCODE_RETURN, 0, true); expect({100 + hit}, "alone: player 2's keys"); press(kKeys, SDL_SCANCODE_RETURN, 0, false);
        press(kKeys, SDL_SCANCODE_LEFT, 0, true); expect({left}, "alone: player 2's arrows"); press(kKeys, SDL_SCANCODE_LEFT, 0, false);
        expect({}, "keys let go");
    } else if (for_two(g)) {
        const int L = int(Action::LUp), R = int(Action::RUp);
        for (const int n : {0, 2}) { players(n); press(kPad, SDL_GAMEPAD_BUTTON_DPAD_UP, 1, true); expect({R}, "second controller"); press(kPad, SDL_GAMEPAD_BUTTON_DPAD_UP, 1, false); }
        players(1); press(kPad, SDL_GAMEPAD_BUTTON_DPAD_UP, 1, true); expect({L}, "alone: the second controller is like the first"); press(kPad, SDL_GAMEPAD_BUTTON_DPAD_UP, 1, false);
    } else { // one player: any controller
        for (int s : slots) if (const auto all = a_.controls.get(g.id, kPad, s); !all.empty() && s < 100 && s != int(Action::GameA) && s != int(Action::GameB)) { press(kPad, all[0], 1, true); expect({s}, "second controller"); press(kPad, all[0], 1, false); break; }
    }
    if (for_two(g)) for (const auto& [s, n] : {std::pair<int, int>{int(Action::GameA), 1}, {int(Action::GameB), 2}}) {
        const auto src = a_.controls.get(g.id, kPad, s)[0];
        press(kPad, src, 0, true); press(kPad, src, 0, false);
        const auto saved = a_.players.find(g.id);
        checks++;
        if (two_ != n || saved == a_.players.end() || saved->second != n) bad += "\n  the number of players is not kept";
    }
    if (has(acl)) { // it always asks first, whatever it is pressed with
        const int key = a_.controls.get(g.id, kKeys, acl)[0];
        run_->pause(true); // so that nothing else can change either
        const auto still = run_->save();
        const auto asked = [&](const char* how, bool answer) {
            checks++;
            const bool there = a_.panel && a_.panel->title.rfind("Reset ", 0) == 0;
            if (there != answer) bad += std::string("\n  reset by ") + how + (answer ? ": does not ask" : ": still asks");
        };
        const auto key_event = [&](int code, bool repeat = false) { SDL_Event e{}; e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = SDL_Scancode(code); e.key.down = true; e.key.repeat = repeat; if (!a_.panel_event(e)) event(e); };
        press(kKeys, key, 0, true); asked("key", true); expect({}, "reset: does not reach the unit");
        key_event(key, true); key_event(SDL_SCANCODE_RETURN, true); asked("key", true); // held down
        press(kKeys, key, 0, false); asked("key", true);
        key_event(SDL_SCANCODE_RETURN); asked("key", false); // Cancel is chosen
        for (const int out : {int(SDL_SCANCODE_ESCAPE), int(SDL_SCANCODE_AC_BACK)}) { press(kKeys, key, 0, true); press(kKeys, key, 0, false); key_event(out); asked("key", false); }
        const auto controls = a_.controls;
        a_.controls.assign(g, true, kPad, acl, SDL_GAMEPAD_BUTTON_LEFT_STICK); // a button someone has given it
        for (const int out : {SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_SOUTH}) {
            press(kPad, SDL_GAMEPAD_BUTTON_LEFT_STICK, 0, true); asked("controller", true); expect({}, "reset: does not reach the unit");
            press(kPad, SDL_GAMEPAD_BUTTON_LEFT_STICK, 0, false);
            SDL_Event e{}; e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN; e.gbutton.button = Uint8(out); a_.panel_event(e); asked("controller", false);
        }
        a_.controls = controls;
        checks++;
        if (run_->save() != still) bad += "\n  the question alone changed something";
        two_ = 1;
        press(kKeys, key, 0, true); press(kKeys, key, 0, false); key_event(SDL_SCANCODE_UP); key_event(SDL_SCANCODE_RETURN); asked("key", false);
        checks++;
        if (run_->save() == still || two_) bad += "\n  the reset does not reset";
        resting_ = false; run_->pause(false);
    }
    release_all();
    for (int i = 0; i < 2; i++) { const auto id = SDL_GetJoystickID(joy[i]); SDL_CloseGamepad(pads[i]); SDL_CloseJoystick(joy[i]); SDL_DetachVirtualJoystick(id); }
    return bad.empty() ? "input ok, " + std::to_string(checks) + " checks" : "input FAILED" + bad;
}

// --- running -----------------------------------------------------------------

// The game waits while the app is away or something covers it.
void PlayScreen::rest() {
    const bool want = away_ || paused();
    if (!run_ || want == resting_) return;
    resting_ = want;
    run_->pause(want);
}

// Those of the kind that is shown now: the device, or the screen alone. Compared once for each, when somebody asks.
PlayScreen::Views PlayScreen::views() {
    Views out{unit_ && unit_below(), false, {}, -1, ""}; // there the unit has more to choose from than the LCD
    if (!v_) return out;
    const auto& d = out.unit ? *unit_->data : *v_->data;
    const int now = want_ >= 0 && want_ < int(d.views.size()) ? want_ : d.view;
    const bool screen = is_screen_view(d.views[size_t(now)]);
    out.name = version_name(d.views[size_t(now)].name);
    auto& known = versions_[screen];
    if (known.state == 0) {
        known.state = 1;
        auto from = std::make_shared<GameData>();
        from->info = d.info;
        from->views = d.views;
        a_.loader->post([this, alive = alive_, app = &a_, from, screen, art = game_.art] {
            auto found = versions_of(*from, screen, art);
            app->finish([this, alive, found = std::move(found), screen, art] {
                if (!*alive || art != game_.art) return;
                versions_[screen] = {2, found};
                if (std::exchange(next_version_, false)) change_view();
                changed();
            });
        });
    }
    out.ready = known.state == 2;
    out.order = known.all;
    for (size_t i = 0; i < out.order.size(); i++) if (out.order[i].view == now || out.order[i].name == out.name) { out.now = int(i); out.name = out.order[i].name; break; }
    return out;
}

// The name is there at once, the pictures follow; those of the versions passed on the way are never fetched.
void PlayScreen::change_view(int way) {
    if (!v_ || (unit_below() && !unit_)) return;
    const auto v = views();
    if (!v.ready) { next_version_ = true; return; }
    const int n = int(v.order.size());
    if (n < 2 && v.now >= 0) { note("There is no other version of this picture"); return; }
    if (n < 1) return;
    const auto& to = v.order[size_t(v.now < 0 ? 0 : (v.now + n + way) % n)]; // one chosen earlier, which is not offered any more, stays until then
    want_ = to.view;
    a_.views[v.unit ? game_.info->id : view_key()] = (v.unit ? *unit_ : *v_).data->views[size_t(want_)].name;
    note(to.name);
    load_view();
}

std::string PlayScreen::versions_test() {
    std::string r;
    for (const bool screen : {false, true}) {
        std::string how, names;
        for (auto& x : versions_of(*v_->data, screen, game_.art, &how)) names += (names.empty() ? "" : " | ") + x.name;
        r += std::string(screen ? "; screen: " : "device: ") + names + "  <" + how + " >";
    }
    return r;
}

void PlayScreen::load_view() {
    const bool unit = unit_ && unit_below();
    if (want_ < 0 || !v_ || busy_ || unit_busy_) return; // comes here again afterwards
    const auto& d = unit ? *unit_->data : *v_->data;
    if (want_ == d.view || want_ >= int(d.views.size())) { want_ = -1; return; }
    (unit ? unit_busy_ : busy_) = true;
    auto next = std::make_shared<GameData>();
    next->views = d.views;
    next->view = want_;
    const int quality = unit ? 3000 : (loaded_quality_ = this->quality());
    a_.loader->post([this, alive = alive_, app = &a_, next, art = game_.art, quality, unit] {
        load_view_images(*next, art, quality);
        app->finish([this, alive, next, unit] {
            if (!*alive) return;
            (unit ? unit_busy_ : busy_) = false;
            if (unit && !unit_) return; // the artwork was changed meanwhile
            if (want_ < 0 || want_ == next->view) { // otherwise there is a newer wish
                auto& d = unit ? *unit_->data : *v_->data;
                d.view = next->view;
                d.images = std::move(next->images);
                want_ = -1;
                dress();
                touches_.clear();
            }
            load_view();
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
    want_ = -1; // the view chosen last is loaded with it
    if (path != game_.art) unit_.reset();
    for (auto& k : versions_) k = {};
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
        if (measuring_) { chips_.push_back({b, input}); return; }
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
        if (!measuring_) g.text(name, h.x + (h.w - g.text_width(name, small)) / 2, h.y, small, theme.ink);
        if (h.w > h.h) player(who, {h.x, h.y + t, h.w * .62f, h.h - t}, {h.x + h.w * .66f, h.y + t, h.w * .34f, h.h - t});
        else player(who, {h.x, h.y + t, h.w, (h.h - t) * .62f}, {h.x, h.y + t + (h.h - t) * .66f, h.w, (h.h - t) * .34f});
    }
    std::vector<int> row;
    for (Action act : {Action::GameA, Action::GameB, Action::Time, Action::Alarm, Action::Acl}) for (int i = 0; i < info.input_count; i++) if (info.inputs[i].action == act) row.push_back(i);
    const float gap = 8 * a_.s, w = std::min(104 * a_.s, (below.w - gap * (row.size() - 1)) / row.size()), h = std::min(below.h, 40 * a_.s);
    float x = below.x + (below.w - w * row.size() - gap * (row.size() - 1)) / 2;
    for (int i : row) { draw({x, below.y + below.h - h, w, h}, 8 * a_.s, i, points(7, 15 * a_.s)); x += w + gap; }
}

// --- pictures ----------------------------------------------------------------

void PlayScreen::dress() {
    v_->upload(a_.r);
    v_->measure(a_.r);
    v_->make_edge(a_.r);
    if (unit_) { unit_->upload(a_.r); unit_->make_edge(a_.r); }
    face_key_.clear();
    face_no_.clear();
    changed();
}

// The LCD alone is to have the rest of its unit around it. Nothing else changes: it stays where it is, as large as it is.
bool PlayScreen::device_behind() const { return layout().around && !shown_device_ && !layout().device && game_.info->screen_count == 1 && !game_.art.empty(); }

void PlayScreen::behind(SDL_FRect area) {
    if (!device_behind() || !unit_) return;
    const auto to = lcds(area)[0]; // both pictures have the LCD itself in them: that is what they are laid over each other by
    const auto open = v_->opening(0).box, own = v_->lcd_bounds(0), lcd = unit_->lcd_bounds(0), all = unit_->bounds();
    const float k0 = to.w / open.w, k = own.w * k0 / lcd.w;
    const float x = to.x + (own.x + own.w / 2 - open.x) * k0, y = to.y + (own.y + own.h / 2 - open.y) * k0; // its middle
    unit_->draw(a_.r, {x - (lcd.x + lcd.w / 2 - all.x) * k, y - (lcd.y + lcd.h / 2 - all.y) * k, all.w * k, all.h * k}, nullptr, false);
}

// Everything in one place: the unit, or its LCDs next to each other as on the unit.
void PlayScreen::whole(SDL_FRect area) {
    if (shown_device_) { v_->draw(a_.r, area); return; }
    const auto to = lcds(area);
    for (size_t i = 0; i < to.size(); i++) v_->draw_lcd(*a_.g, int(i), to[i], theme.back);
}

std::vector<SDL_FRect> PlayScreen::lcds(SDL_FRect area) const {
    std::vector<SDL_FRect> r;
    const bool side = kind() == 1 && layout().place == App::Place::Side;
    const bool across = game_.info->layout == gw::Layout::Horizontal || side, down = game_.info->layout == gw::Layout::Vertical && !side;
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
        r.push_back({std::round(bx), std::round(by), std::floor(bw), std::floor(bh)});
        if (across) x += bw + gap; else y += bh + gap;
    }
    return r;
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
    // Beside the names on the face of the unit is the app's own button
    const bool with_face = !shown_device_ && a_.touch_look == App::TouchLook::Unit && unit_;
    const float aside = with_face ? 13 * names_dpi() / 25.4f : 0;
    const float dpi[2] = {a_.swapped(kind()) ? a_.second.dpi : a_.second.main_dpi, (a_.swapped(kind()) ? a_.second.main_dpi : a_.second.dpi) * a_.match};
    for (int n = 0; n < 2; n++) {
        const bool window = (n == 1) == a_.swapped(kind());
        const float w = window ? a_.window_w : float(a_.second.w), h = window ? a_.window_h : float(a_.second.h), s = window ? a_.window_s : a_.second.scale;
        if (n == 1) {
            if (touch_needed(shown_device_ && v_->has_button_art())) room[1] = h * .42f;
            else if (guide_shown()) {
                const auto p = part(1);
                const float widest = w / p.w, tall = p.h * (l.fill ? widest : std::min(widest, inches * dpi[1])); // without the names
                names = guide_under(w - 32 * s - aside, s, h, h - tall - 24 * s);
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
    const bool touch = touch_needed(shown_device_ && v_->has_button_art());
    const SDL_FRect rest{16 * a_.s + (touch ? 0 : aside), h + 10 * a_.s, a_.w - 32 * a_.s - (touch ? 0 : aside), a_.h - h - 20 * a_.s};
    SDL_FRect panel{}; // behind the names, on the face of the unit
    if (i == 1 && !touch && guide_shown()) {
        float wide = 0;
        for (auto& row : names.rows) { float t = -names.size * 1.4f; for (auto& n : row) t += a_.g->text_width(n.key, names.size, Weight::SemiBold) + a_.g->text_width(n.text, names.size) + names.size * 3.1f; wide = std::max(wide, t); }
        const float in = names.size * .7f;
        panel = {rest.x + (rest.w - wide) / 2 - in, rest.y + (rest.h - names.height) / 2 - in * .7f, wide + 2 * in, names.height + 1.4f * in};
    }
    const bool on_face = i == 1 && !shown_device_ && face({0, 0, a_.w, a_.h}, touch, false, {box}, panel.w > 0 ? std::vector<SDL_FRect>{panel} : std::vector<SDL_FRect>{});
    if (shown_device_) v_->draw_part(a_.r, box, p, i == 1); else v_->draw_lcd(*a_.g, i, box, theme.back);
    if (i == 0) return;
    if (touch) { if (!on_face) controller({0, h, a_.w, a_.h - h}, rest); chips_on_ = 1; }
    else if (guide_shown()) {
        if (on_face) a_.g->round(panel, names.size * .8f, theme.back);
        draw_guide(names, rest);
    }
}

// Whether there have to be buttons to touch besides the picture.
bool PlayScreen::touch_needed(bool on_unit) const {
#ifdef GW_MOBILE
    if (a_.show_keys) return true;
#if defined(GW_IOS)
    return !on_unit && !a_.last_pad; // it may report a controller that nobody holds
#else
    return !on_unit && !a_.has_pad();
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
    if (kind() == 1 && layout().place == App::Place::Split) { half(0); return; }
    const float m = shown_device_ ? 12 * a_.s : 0;
    if (shown_device_) unit_on_ = 0;
    const SDL_FRect area{m, m, a_.w - 2 * m, a_.h - 2 * m};
    behind(area);
    whole(area);
}

void PlayScreen::other_display() {
    if (kind() == 1 && layout().place == App::Place::Split) { if (shown_device_) unit_on_ = 1; half(1); return; }
    const float m = 20 * a_.s;
    const SDL_FRect area{m, m, a_.w - 2 * m, a_.h - 2 * m};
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
        if (touch) controller({0, up.y + up.h + 8 * a_.s, a_.w, a_.h - up.y - up.h - 8 * a_.s}, rest);
        else if (guide_shown()) draw_guide(names, rest);
        return;
    }
    if (controller_display() || touch_needed(shown_device_ && v_->has_button_art())) controller({0, 0, a_.w, a_.h}, area);
}

void PlayScreen::only_display() {
    const float m = shown_device_ ? 12 * a_.s : 0;
    SDL_FRect area{m, m, a_.w - 2 * m, a_.h - 2 * m};
    if (shown_device_) unit_on_ = 0;
    if (touch_needed(shown_device_ && v_->has_button_art())) {
        const float e = 14 * a_.s;
        if (a_.h > a_.w) { // upright: below the picture, which leaves the menu button free
            area.h = a_.h * (game_.info->layout == gw::Layout::Vertical ? .62f : .5f);
            const float y = area.y + area.h + e;
            controller({0, y, a_.w, a_.h - y}, {e, y, a_.w - 2 * e, a_.h - y - e});
        } else { // beside it
            chips_on_ = 0;
            chips_.clear();
            piece_hits_.clear();
            SDL_FRect all{e, e, a_.w - 2 * e, a_.h - 2 * e};
            if (pieces_wanted() && !unit_) return;
            if (face({0, 0, a_.w, a_.h}, true, true, {})) { whole(face_rest_); return; }
            const bool on_face = face({0, 0, a_.w, a_.h}, false, false, {});
            if (!on_face) corner_menu({0, 0, a_.w, a_.h}, true);
            chips_.clear();
            if (!on_face && pieces(all, true)) { whole(all); return; }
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
        behind(area);
        if (device_behind() && unit_) a_.g->fill({0, area.y + area.h, a_.w, a_.h - area.y - area.h}, theme.back); // the names stay as easy to read
        draw_guide(g, {16 * a_.s, a_.h - g.height - 10 * a_.s, a_.w - 32 * a_.s, g.height});
    } else behind(area);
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
    if (start_.open && start_.left > 0 && (start_.left -= dt) <= 0) { start_close(); news = true; }
    if (!start_.open && note_time_ > 0 && (note_time_ -= dt) <= 0) news = a_.second_dirty = true;
    news |= edit_.tick(dt);
    if (mouse_ > 0 && !paused()) { const float was = mouse_; mouse_ = std::max(0.f, mouse_ - dt); news |= was < .5f || mouse_ < .5f; } // it fades at the end
    if (layout_held_ >= 0 && (layout_held_ += dt) > .5f) { layout_held_ = -1; swap_screens(); news = true; }
    if (starting_ >= 0 && run_) {
        const float was = starting_;
        starting_ += dt;
        if (const int there = run_->arrived()) {
            starting_ = -1;
            a_.mark(there > 0 ? "back at the start" : "no way back to the start");
            if (there > 0) {
                save_state();
                const auto& g = *game_.info;
                std::string names;
                for (const Action a : {Action::GameA, Action::GameB}) for (int i = 0; i < g.input_count; i++) if (g.inputs[i].action == a && slot_name(g, slot_of(g, g.inputs[i])) != "Continue") names += (names.empty() ? "" : " or ") + slot_name(g, slot_of(g, g.inputs[i]));
                note("Press " + names + " to start", 2.5f);
            } else note("The round goes on: this game could not go back to its start", 5);
            news = true;
        } else if (was < .25f && starting_ >= .25f) { note("Restarting...", 60); news = true; } // most are there before anybody could read it
    }
    if (hold_.id >= 0 && (hold_.time += dt) > .6f) { menu_open(true); news = true; }
    if (v_ && v_->update(run_->look(), a_.ghost)) news = a_.second_dirty = true;
    return news || (a_.dual() && a_.second_dirty);
}

void PlayScreen::frame() {
    auto& g = *a_.g;
    if (a_.panel) start_ = {};
    for (auto& t : a_.second_events) {
        if (start_.open && t.phase == 0) { shut_.insert(600 + t.id); start_close(); if (menu_.open) menu_.list.shut = true; }
        else if (t.phase == 2 && shut_.erase(600 + t.id)) continue;
    }
    for (auto& t : a_.second_events) if (!paused()) pointer(600 + t.id, t.x, t.y, t.phase != 2, t.phase == 0);
    if (!a_.notice.empty()) { note(std::move(a_.notice), 5); a_.notice.clear(); }
    if (v_ && !busy_) {
        if (auto* e = a_.entry(game_.info->id); e && e->art != game_.art) reload_art(e->art);
        else if (shown_device_ != layout().device || loaded_quality_ * 1.3f < quality()) reload_art(game_.art); // the other pictures, or the same in more detail
        else if ((unit_below() || pieces_wanted() || device_behind()) && !unit_ && !unit_busy_) load_unit();
    }
    if (!a_.asks.empty() && !a_.panel) {
        App::Panel p;
        p.title = "Which game is this for?";
        note_time_ = 0;
        p.lines = {"The app could not tell which game " + a_.asks.front().name + " belongs to."};
        p.choices = {{"Use it for " + std::string(game_.info->title), [this] { a_.answer(game_.info->id); }}, {"Choose in the library", [this] { closed = true; }}, {"Skip it", [this] { a_.answer(""); }}};
        p.stays = true; // skipping loses the pack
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
    const bool choosing = menu_.open && menu_.page == Page::Screens && !edit_.open && !a_.panel; // how the game looks: it stays as clear as in play
    const auto dim = [&] { if (paused() && !start_.open && !choosing) g.fill({0, 0, a_.w, a_.h}, {0, 0, 0, 150}); };
    const auto menus = [&] {
        if (!paused() || start_.open) return;
        a_.with_panel([&] {
            if (edit_.open) { edit_.frame(); if (!edit_.open) { menu_.list.shut = true; changed(); } }
            else if (menu_.open) menu_frame();
        });
    };
    const auto quiet = [&] { // the way into the menu
        if (paused() || pad_menu_on_ >= 0) return; // there is one among the buttons to touch
        if (menu_stays()) menu_button(.45f);
#ifndef GW_MOBILE
        else if (mouse_ > 0) menu_button(std::min(1.f, mouse_ / .5f));
#endif
    };
    // Drawing a display brings its buttons up to date; those on the other one stay as they are
    const auto forget = [&](int display) { if (chips_on_ == display) { chips_.clear(); piece_hits_.clear(); } if (unit_on_ == display) unit_on_ = -1; if (pad_menu_on_ == display) pad_menu_on_ = -1;
        menu_spots_.erase(std::remove_if(menu_spots_.begin(), menu_spots_.end(), [&](const auto& m) { return m.first == display; }), menu_spots_.end()); };
    if (!a_.dual()) {
        forget(0); forget(1);
        if (start_.open) { start_frame(); return; }
        game([&] { only_display(); note_box(); quiet(); });
        dim();
        menus();
        return;
    }
    // The second display is redrawn only when what it shows has changed.
    std::string now = std::to_string(start_.open) + std::to_string(a_.swapped(kind())) + game_name(screens(), layout()) + std::to_string(int(layout().beside)) + std::to_string(layout().fill) + std::to_string(shown_device_) + std::to_string(edit_.open) + std::to_string(int(std::ceil(edit_.waiting))) + std::to_string(a_.show_keys) + std::to_string(int(a_.touch_look)) + std::to_string(unit_ != nullptr) + std::to_string(a_.guide[1]) + std::to_string(a_.black)
        + std::to_string(a_.volume) + error_ + (a_.panel ? a_.panel->title + std::to_string(a_.panel->sel) : "") + (note_time_ > 0 ? note_ : "") + (v_ ? "v" + std::to_string(v_->data->view) + "/" + std::to_string(want_) : "") + std::to_string(a_.ghost) + menu_.list.on + std::to_string(a_.last_pad) + letters_name(a_.pad())
        + "m" + std::to_string(menu_.open) + std::to_string(int(menu_.page)) + std::to_string(menu_.list.sel) + std::to_string(int(menu_.list.scroll)) + menu_.note + std::to_string(a_.match) + std::to_string(theme.back.r)
        + std::to_string(int(a_.window_w)) + "x" + std::to_string(int(a_.window_h)) + std::to_string(mouse_ > 0 ? int(mouse_ * 60) * (mouse_ < .5f) + 1 : 0);
    for (auto& [i, who] : held_) if (!who.empty()) now += "," + std::to_string(i);
    if (helper_beside()) now += "h" + helper_for(*game_.info, a_.controls, SDL_GetGamepadFromID(a_.helper_pad()), a_.back_key).key();
    if (now != second_shown_) { second_shown_ = now; a_.second_dirty = true; }
    const auto first = [&] { forget(0); if (helper_beside()) { helper_page(""); return; } game([&] { game_display(); note_box(); if (!a_.swapped(kind())) quiet(); }); dim(); if (paused() && !start_.open && !choosing) pause_sign({0, 0, a_.w, a_.h}); };
    const auto other = [&] { forget(1); game([&] { other_display(); if (a_.swapped(kind())) quiet(); }); dim(); menus(); };
    if (start_.open) start_frame(); // always here, whatever the other one is there for
    else if (a_.swapped(kind())) other(); else first();
    if (a_.second_dirty) a_.draw_second([&] { if (a_.swapped(kind())) first(); else other(); });
}

} // namespace ui
