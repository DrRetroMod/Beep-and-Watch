#include "app.h"
#include "helper.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <tuple>

namespace ui {
using gw::Action;
namespace {

}

PlayScreen::PlayScreen(App& a, const Entry& e) : a_(a), game_{e.info, e.rom, e.art} {
    a.save_game = [this] { save_state(); };
    shown_ = look_now(); // the first frame() starts loading: the other display is known by then
}

PlayScreen::~PlayScreen() {
    *alive_ = false;
    a_.save_game = nullptr;
    a_.held_place = App::Place::Best;
    release_all();
    save_state();
    for (auto& p : pics_) drop(p);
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
    for (auto it = axes_.begin(); it != axes_.end();) { // what is still pushed is not pushed again
        const int a = (it->second - axis_source(0, false)) / 2;
        const int v = SDL_GetGamepadAxis(SDL_GetGamepadFromID(it->first), SDL_GamepadAxis(a));
        it = (it->second == axis_source(a, true) ? v : -v) > kLetGo ? std::next(it) : axes_.erase(it);
    }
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
    int hit = -1;
    const bool window = id < 600; // 600 and up: fingers on the second display
    const int display = a_.dual() && window == swapped() ? 1 : 0;
    if (down && touches_.find(id) == touches_.end() && !(hold_.id == id && id > 0)) { // a finger or the mouse that comes down on the way into the menu
        const auto on = [&](const SDL_FRect& b) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; };
        bool menu = display == pad_menu_on_ && on(pad_menu_);
        for (auto& [d, b] : menu_spots_) menu |= d == display && on(b);
        if (menu) { menu_open(); return; }
    }
    if (down) {
        if (display == chips_on_) for (auto& [b, i] : chips_) if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) hit = i;
        if (hit < 0 && display == chips_on_ && !piece_hits_.empty()) hit = GameView::pick(piece_hits_, *game_.info, x, y);
        if (hit < 0 && v_ && display == unit_on_) hit = (unit_ && unit_below() ? *unit_ : *v_).input_at(x, y);
    }
    if (hit >= 0 && game_.info->inputs[hit].action == Action::Acl) { // asks first, and only when it is really pressed, not when a finger slides over it
        if (first) { touches_.erase(id); ask_reset(); return; }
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
    if (!error_.empty() || !a_.helper_pad() || a_.at_start == App::AtStart::Never || (a_.at_start == App::AtStart::First && a_.start_shown.count(game_.info->id))) return;
    start_ = {};
    start_.open = guided_ = true;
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
    case SDL_EVENT_MOUSE_BUTTON_DOWN: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) { if (a_.counts(0)) start_close(); } return true;
    case SDL_EVENT_FINGER_DOWN: if (a_.counts(1 + int(e.tfinger.fingerID % 500))) start_close(); return true;
    case SDL_EVENT_GAMEPAD_REMOVED: if (!a_.helper_pad()) start_close(); return false;
    }
    return false; // releases, and what the system reports
}

// From the menu: every button lights up and does nothing else. What opens the menu closes it.
void PlayScreen::show_buttons() {
    release_all();
    start_ = {};
    start_.open = start_.show = true;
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
    const auto close = [&] { start_close(); leave(); }; // all of the menu; a tap closes just this
    const auto turn = [&](int src, bool on) {
        if (on && a_.controls.bound(*game_.info, kPad, kSlotMenu, src)) { close(); return; }
        if (on ? start_.down.insert(src).second : start_.down.erase(src) > 0) changed();
    };
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
        if (menu_key(e)) close(); else if (e.key.scancode == SDL_SCANCODE_BACKSPACE && !e.key.repeat) start_close();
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
    case SDL_EVENT_MOUSE_BUTTON_DOWN: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT && a_.counts(0)) { const float k = SDL_GetWindowPixelDensity(a_.window); if (!on_letters(e.button.x * k, e.button.y * k)) start_close(); } return true;
    case SDL_EVENT_FINGER_DOWN: if (a_.counts(1 + int(e.tfinger.fingerID % 500)) && !on_letters(e.tfinger.x * a_.w, e.tfinger.y * a_.h)) start_close(); return true;
    case SDL_EVENT_GAMEPAD_REMOVED: if (!a_.helper_pad()) start_close(); return false;
    }
    return false;
}

void PlayScreen::helper_page(const std::string& below) {
    auto& g = *a_.g;
    const float s = a_.s, pad = 24 * s, least = std::max(a_.second.w > 0 ? helper_text(start_.open || !swapped() ? a_.second.main_dpi : a_.second.dpi) : 0, 14 * s), big = std::max(least, std::min(34 * s, a_.w * .07f)), small = std::max(least, std::min(17 * s, a_.w * .042f));
    g.fill({0, 0, a_.w, a_.h}, theme.back);
    const auto centre = [&](const std::string& t, float y, float size, Color c, Weight w) { while (size > 6 && g.text_width(t, size, w) > a_.w - 2 * pad) size *= .97f; g.text(t, (a_.w - g.text_width(t, size, w)) / 2, y, size, c, w); };
    const float edge = std::min(pad, a_.h * .035f);
    ask_sign();
    const float slot = big * 1.42f;
    const auto soft = [&](Color c) { c.a = uint8_t(c.a * sign_.seen + .5f); return c; };
    if (sign_.known && sign_.px) {
        if (!sign_.t) sign_.t = texture_of(g.sdl(), *sign_.px, SDL_BLENDMODE_BLEND);
        const float k = std::min(slot / sign_.px->h, (a_.w - 2 * pad) * .62f / sign_.px->w), w = sign_.px->w * k, h = sign_.px->h * k;
        // A nearly square one is a picture with the name in it, too small to read here: the name goes beside it
        const bool square = w < h * 2.3f;
        float size = big;
        const auto beside = [&] { return square ? size * .45f + g.text_width(game_.info->title, size, Weight::SemiBold) : 0; };
        while (square && size > 6 && w + beside() > a_.w - 2 * pad) size *= .97f;
        const SDL_FRect at{std::round((a_.w - w - beside()) / 2), std::round(edge + (slot - h) / 2), w, h};
        if (square) g.text(game_.info->title, at.x + w + size * .45f, edge + (slot - size) / 2, size, soft(theme.ink), Weight::SemiBold);
        SDL_SetTextureAlphaModFloat(sign_.t.get(), sign_.seen);
        SDL_RenderTexture(g.sdl(), sign_.t.get(), nullptr, &at);
    } else if (sign_.known) centre(game_.info->title, edge + (slot - big) / 2, big, soft(theme.ink), Weight::SemiBold);
    if (!below.empty()) centre(below, a_.h - edge - small, small, theme.soft, Weight::Medium);
    const float top = edge + slot + (a_.h > a_.w ? 20 : 8) * s, low = start_.show ? a_.h - letters_box().y + 8 * s : below.empty() ? edge : edge + small + 8 * s;
    if (const auto id = a_.helper_pad()) draw_helper(g, helper_for(*game_.info, a_.controls, SDL_GetGamepadFromID(id), a_.back_key), {pad, top, a_.w - 2 * pad, a_.h - top - low}, least, start_.down, check_);
}

std::string PlayScreen::helper_test() {
    std::string out;
    int bent = 0;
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
        if (!round) bent += c.bent;
        if (!bad.empty()) out += "\n  " + std::string(show ? "to try, " : "") + std::string(round ? "changed " + std::to_string(round) : "usual") + bad;
    }
    a_.controls = keep;
    check_ = nullptr;
    start_ = {};
    return out.empty() ? "helper ok, " + std::to_string(bent) + " lines not straight" : "helper" + out;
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
    const std::string label = "Button letters: " + letters_name(SDL_GetGamepadFromID(a_.helper_pad()));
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
            if (edit_.open) { if (on && edit_.waiting <= 0 && a_.controls.bound(*game_.info, kPad, kSlotMenu, src)) leave(); else if (on) edit_.press(kPad, src, e.gaxis.which); }
            else if (menu_.open) { if (on) { SDL_Event b{}; b.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN; b.gbutton.which = e.gaxis.which; b.gbutton.button = SDL_GAMEPAD_BUTTON_INVALID & 0xff;
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) b.gbutton.button = positive ? SDL_GAMEPAD_BUTTON_DPAD_DOWN : SDL_GAMEPAD_BUTTON_DPAD_UP;
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) b.gbutton.button = positive ? SDL_GAMEPAD_BUTTON_DPAD_RIGHT : SDL_GAMEPAD_BUTTON_DPAD_LEFT;
                if (a_.controls.bound(*game_.info, kPad, kSlotMenu, src)) menu_close(); else menu_event(b); } }
            else pad(e.gaxis.which, src, on);
        }
        return;
    }
    if (edit_.open) {
        if (edit_.waiting <= 0 && menu_key(e)) { leave(); return; }
        const bool used = edit_.event(e);
        if (!edit_.open) changed();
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
    case SDL_EVENT_MOUSE_BUTTON_DOWN: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT && a_.counts(0) && !(mouse_ > 0 && a_.hover(menu_box()))) pointer(0, a_.mx, a_.my, true, true); break;
    case SDL_EVENT_MOUSE_BUTTON_UP: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) pointer(0, a_.mx, a_.my, false); break;
    case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: if (a_.counts(1 + int(e.tfinger.fingerID % 500))) pointer(1 + int(e.tfinger.fingerID % 500), e.tfinger.x * a_.w, e.tfinger.y * a_.h, true, e.type == SDL_EVENT_FINGER_DOWN); break;
    case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED: pointer(1 + int(e.tfinger.fingerID % 500), 0, 0, false); break;
    // touching the second display takes focus from the window; the game carries on
    case SDL_EVENT_LOW_MEMORY: slim(); break;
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
            if (answer ? !a_.panel || !a_.panel->erases : a_.panel != nullptr) // no question means none at all
                bad += std::string("\n  reset by ") + how + (answer ? ": does not ask" : ": still asks");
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
    const bool want = away_ || paused() || !coming_;
    if (!run_ || want == resting_) return;
    resting_ = want;
    run_->pause(want);
}

// Those of the kind that was chosen: the device, or the screen alone. Compared once for each, when somebody asks.
PlayScreen::Views PlayScreen::views() {
    const Look l = look_now();
    const bool below = l.kind < 2 && !(l.kind == 1 && l.layout.place == App::Place::Split) && l.layout.beside == App::Beside::Device; // there the unit has more to choose from than the LCD
    Views out{below || l.layout.device, false, {}, -1, ""};
    if (!v_ || !views_known_ || views_of_ != l.art) return out;
    const auto names = names_for(views_, l, {});
    const std::string& name = out.unit ? names.unit : names.screen;
    int now = 0;
    for (size_t i = 0; i < views_.size(); i++) if (views_[i].name == name) now = int(i);
    const bool screen = is_screen_view(views_[size_t(now)]);
    out.name = version_name(name);
    auto& known = versions_[screen];
    if (known.state == 0) {
        known.state = 1;
        auto from = std::make_shared<GameData>();
        from->info = game_.info;
        from->views = views_;
        a_.loader->post([this, alive = alive_, app = &a_, from, screen, art = l.art] {
            auto found = versions_of(*from, screen, art);
            app->finish([this, alive, found = std::move(found), screen, art] {
                if (!*alive || art != views_of_) return;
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
    if (!v_) return;
    const auto v = views();
    if (!v.ready) { next_version_ = true; return; }
    const int n = int(v.order.size());
    if (n < 2 && v.now >= 0) { note("There is no other version of this picture"); return; }
    if (n < 1) return;
    const auto& to = v.order[size_t(v.now < 0 ? 0 : (v.now + n + way) % n)]; // one chosen earlier, which is not offered any more, stays until then
    a_.views[std::string(game_.info->id) + (v.unit ? "" : "#screen")] = views_[size_t(to.view)].name;
    note(to.name);
}

std::string PlayScreen::versions_test() {
    std::string r;
    GameData d;
    d.info = game_.info;
    d.views = views_;
    for (const bool screen : {false, true}) {
        std::string how, names;
        for (auto& x : versions_of(d, screen, game_.art, &how)) names += (names.empty() ? "" : " | ") + x.name;
        r += std::string(screen ? "; screen: " : "device: ") + names + "  <" + how + " >";
    }
    return r;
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

// The LCD alone is to have the rest of its unit around it. Nothing else changes: it stays where it is, as large as it is.
bool PlayScreen::device_behind() const {
    const auto l = layout();
    return l.around && !l.device && (game_.info->screen_count == 1 || split()) && !game_.art.empty();
}

// Both LCDs on one display, with the surface of the unit around and between them.
bool PlayScreen::surface_around() const {
    const auto l = layout();
    return l.around && !l.device && game_.info->screen_count > 1 && !split() && !game_.art.empty();
}

float PlayScreen::game_mm() const { // pixels per millimetre on the display with the game
    const float dpi = kind() >= 2 ? names_dpi() : swapped() ? a_.second.dpi : a_.second.main_dpi;
    return dpi > 0 ? dpi / 25.4f : 6.3f * a_.s;
}

Color PlayScreen::unit_colour() const {
    return unit_pic_ ? unit_pic_->colour : theme.back;
}

bool PlayScreen::surface(SDL_FRect area, SDL_FRect on, bool bare) {
    if (!surface_around() || !unit_ || !unit_->unit_box()) { around_.reset(); return false; }
    const auto to = lcds(area);
    Face::Want w;
    w.area = {std::round(on.x), std::round(on.y), std::floor(on.w), std::floor(on.h)};
    w.mm = game_mm();
    w.buttons = w.menu = false;
    w.open = true;
    w.bare = bare;
    if (!bare && area.y + area.h < on.y + on.h - 1) w.keep = {{on.x, area.y + area.h, on.w, on.y + on.h - area.y - area.h}}; // something will be written there
    w.holes = to;
    std::string key = "open " + std::to_string(w.mm) + std::to_string(bare);
    for (const SDL_FRect& b : {w.area, to[0], to[1]}) for (float f : {b.x, b.y, b.w, b.h}) key += " " + std::to_string(int(std::lround(f)));
    const auto m = made(w, key, nullptr);
    if (!m && probing_) { missing_++; return true; }
    if (m && !m->ok) { around_.reset(); return false; }
    const auto& last = around_ ? around_->want().area : SDL_FRect{};
    if (m) around_ = m->face;
    else if (around_ && !(last.x == w.area.x && last.y == w.area.y && last.w == w.area.w && last.h == w.area.h)) around_.reset();
    if (!around_ || around_fade_ < 1) a_.g->fill(on, unit_colour());
    if (around_) around_->draw(*a_.g, *unit_, false, around_fade_); else if (!probing_) around_fade_ = 0;
    for (size_t i = 0; i < to.size(); i++) v_->draw_lcd(*a_.g, int(i), to[i], {0, 0, 0});
    return true;
}

// What is written on a surface of that colour looks printed on it.
void PlayScreen::printed(Color on, const std::function<void()>& draw) {
    const Palette keep = theme;
    const uint8_t to = on.r * 3 + on.g * 6 + on.b < 1300 ? 245 : 18;
    const auto mix = [&](float t) { return Color{uint8_t(on.r + (to - on.r) * t), uint8_t(on.g + (to - on.g) * t), uint8_t(on.b + (to - on.b) * t)}; };
    theme.back = on;
    theme.ink = mix(1);
    theme.soft = mix(.85f);
    draw();
    theme = keep;
}

SDL_FRect PlayScreen::behind_box(SDL_FRect area) const {
    const SDL_FRect to = lcds(area)[0]; // where the LCD would be alone: that says how large it is
    const auto open = v_->opening(0).box, own = v_->lcd_bounds(0), lcd = unit_->lcd_bounds(0), all = unit_->bounds();
    const float k0 = to.w / open.w, k = own.w * k0 / lcd.w;
    // The unit stands in the middle by the frame around its LCD, as far as nothing of what is seen of the LCD goes past an edge for that.
    // Up and down only where the display has room for the frame; elsewhere the LCD, which fills it, says where.
    const auto& o = unit_->opening(0);
    float x = area.x + area.w / 2 - (o.mid_x - all.x) * k, y = to.y + (own.y + own.h / 2 - open.y) * k0 - (lcd.y + lcd.h / 2 - all.y) * k;
    if (o.wide * k > area.w) {
        const float a = x + (std::max(o.box.x, o.mid_x - o.wide / 2) - all.x) * k, z = x + (std::min(o.box.x + o.box.w, o.mid_x + o.wide / 2) - all.x) * k;
        if (z - a <= area.w) x += std::max(0.f, area.x - a) - std::max(0.f, z - area.x - area.w);
    }
    if (o.high * k <= area.h) y = area.y + area.h / 2 - (o.mid_y - all.y) * k;
    return {x, y, all.w * k, all.h * k};
}

void PlayScreen::behind(SDL_FRect area) {
    if (device_behind() && unit_) unit_->draw(a_.r, behind_box(area), nullptr, false);
}

// One or the other, never the LCD alone over the unit: the two pictures have the print in slightly different places.
void PlayScreen::picture(SDL_FRect area) {
    if (surface(area, {0, 0, a_.w, a_.h})) return;
    if (device_behind() && unit_) behind(area); else whole(area);
}

// Draws it as in the game and then the unit alone in its place. Within the LCD and its print the two have to be the same.
std::string PlayScreen::around_test() {
    if (surface_around() && v_) { // both LCDs, with the surface of the unit around them
        const float w = kind() < 2 && swapped() ? float(a_.second.w) : a_.w, h = kind() < 2 && swapped() ? float(a_.second.h) : a_.h;
        const auto l = lcds({0, 0, w, h});
        char t[120];
        std::snprintf(t, sizeof t, "around surface; middle0 %.1f,%.1f found 4", double((l.front().x + l.back().x + l.back().w - w) / 2), double((l.front().y + l.back().y + l.back().h - h) / 2));
        return t;
    }
    if (!device_behind()) return "around: not on";
    if (!unit_ || !v_) return "around FAILED: no unit";
    struct Size { App& a; float w, h, s; ~Size() { a.w = w; a.h = h; a.s = s; } } was_size{a_, a_.w, a_.h, a_.s};
    if (kind() < 2 && swapped()) { a_.w = float(a_.second.w); a_.h = float(a_.second.h); a_.s = a_.second.scale; } // the game is there
    const SDL_FRect area{0, 0, a_.w, a_.h}, alone = lcds(area)[0], box = game_.info->screen_count > 1 ? half_box_ : behind_box(area);
    const int w = int(a_.w), h = int(a_.h);
    std::vector<uint8_t> px[2];
    for (int n = 0; n < 2; n++) {
        Texture t(SDL_CreateTexture(a_.r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h));
        SDL_Texture* const was = SDL_GetRenderTarget(a_.r);
        if (!t || !SDL_SetRenderTarget(a_.r, t.get())) return "around FAILED: no texture";
        a_.g->fill({0, 0, a_.w, a_.h}, {0, 0, 0});
        if (n) unit_->draw(a_.r, box, nullptr, false); else if (game_.info->screen_count > 1) half(0); else picture(area);
        SDL_Surface* raw = SDL_RenderReadPixels(a_.r, nullptr);
        SDL_SetRenderTarget(a_.r, was);
        SDL_Surface* s = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
        SDL_DestroySurface(raw);
        if (!s) return "around FAILED: no pixels";
        for (int y = 0; y < h; y++) { const auto* p = static_cast<const uint8_t*>(s->pixels) + y * s->pitch; px[n].insert(px[n].end(), p, p + w * 4); }
        SDL_DestroySurface(s);
    }
    int other = 0;
    for (size_t i = 0; i < px[0].size(); i += 4) for (int c = 0; c < 3; c++) if (std::abs(px[0][i + c] - px[1][i + c]) > 24) { other++; break; }
    // How large the LCD is against the one without a unit, and how much of it is past the edge of the display
    const auto l = unit_->lcd_bounds(0), all = unit_->bounds(), own = v_->lcd_bounds(0), open = v_->opening(0).box;
    const float k = box.w / all.w, k0 = game_.info->screen_count > 1 ? k * l.w / own.w : alone.w / open.w;
    const SDL_FRect now{box.x + (l.x - all.x) * k, box.y + (l.y - all.y) * k, l.w * k, l.h * k};
    const auto past = [](float a, float b) { return std::max(0.f, a) + std::max(0.f, b); };
    char out[420];
    std::string middle;
    for (int i = 0; i < game_.info->screen_count; i++) { char t[90]; const auto& o = unit_->opening(i); std::snprintf(t, sizeof t, "; middle%d %.1f,%.1f found %d", i, double(box.x + (o.mid_x - all.x) * k - a_.w / 2), box.y + (o.mid_y - all.y) * k - a_.h / 2, o.found); middle += t; }
    std::snprintf(out, sizeof out, "around %s: halves %.3f evened out; %.2f%% drawn twice; LCD %.0fx%.0f, alone %.0fx%.0f; past the edge %.0f,%.0f, alone %.0f,%.0f; view %s / %s", other ? "FAILED" : "ok", double(game_.info->screen_count > 1 ? halves() : 1), 100.0 * other / (w * h),
        now.w, now.h, own.w * k0, own.h * k0, past(-now.x, now.x + now.w - a_.w), past(-now.y, now.y + now.h - a_.h), std::max(0.f, own.w - open.w) * k0, std::max(0.f, own.h - open.h) * k0,
        v_->data->views[size_t(v_->data->view)].name.c_str(), unit_->data->views[size_t(unit_->data->view)].name.c_str());
    return out + middle;
}

// Everything in one place: the unit, or its LCDs next to each other as on the unit.
void PlayScreen::whole(SDL_FRect area) {
    if (layout().device) { v_->draw(a_.r, area); return; }
    const auto to = lcds(area);
    for (size_t i = 0; i < to.size(); i++) v_->draw_lcd(*a_.g, int(i), to[i], theme.back);
}

PlayScreen::Lcds PlayScreen::lcds_shape() const {
    Lcds r;
    const bool side = kind() == 1 && layout().place == App::Place::Side;
    r.across = game_.info->layout == gw::Layout::Horizontal || side;
    r.down = game_.info->layout == gw::Layout::Vertical && !side;
    r.gap = game_.info->screen_count > 1 ? std::round(surface_around() ? 2.6f * game_mm() : 6 * a_.s) : 0; // with room for the frame of each
    for (int i = 0; i < game_.info->screen_count; i++) r.boxes.push_back(v_->opening(i).box);
    return r;
}

std::vector<SDL_FRect> PlayScreen::lcds(SDL_FRect area) const { return lcds_shape().in(area); }

std::vector<SDL_FRect> PlayScreen::Lcds::in(SDL_FRect area) const {
    std::vector<SDL_FRect> r;
    float w = 0, h = 0;
    for (auto& b : boxes) {
        w = across ? w + b.w : std::max(w, b.w);
        h = down ? h + b.h : std::max(h, b.h);
    }
    const float k = std::min((area.w - (across ? gap : 0)) / w, (area.h - (down ? gap : 0)) / h);
    const float tw = w * k + (across ? gap : 0), th = h * k + (down ? gap : 0);
    float x = area.x + (area.w - tw) / 2, y = area.y + (area.h - th) / 2;
    for (auto& b : boxes) {
        const float bw = b.w * k, bh = b.h * k, bx = across ? x : area.x + (area.w - bw) / 2, by = down ? y : area.y + (area.h - bh) / 2;
        r.push_back({std::round(bx), std::round(by), std::floor(bw), std::floor(bh)});
        if (across) x += bw + gap; else y += bh + gap;
    }
    return r;
}

// In a few pictures of a unit one LCD is a little taller for its width than the other, against the pictures of the LCDs alone: by how much.
float PlayScreen::halves() const {
    const auto shape = [](const GameView& g, int n) { const auto b = g.lcd_bounds(n); return b.h / b.w; };
    const float by = shape(*unit_, 0) / shape(*unit_, 1) / (shape(*v_, 0) / shape(*v_, 1));
    return std::fabs(by - 1) < .004f || std::fabs(by - 1) > .1f ? 1 : by;
}

// The upper half stands on the lower edge of the upper display and the lower one hangs from the upper edge of the lower
// display, so that they meet where the displays do, both as large in the hand as the smaller of the two can be.
void PlayScreen::half(int i) {
    const auto l = layout();
    const bool around = device_behind() && unit_;
    auto& from = around ? *unit_ : *v_; // both halves out of one picture: in some artwork the LCDs alone have other proportions
    const auto part = [&](int n) {
        if (!layout().device) { auto o = from.opening(n).box; if (n == 1 && around) o.h *= halves(); return o; }
        const auto b = v_->bounds();
        return gw::RectF{b.x, b.y + n * b.h / 2, b.w, b.h / 2};
    };
    float k[2], room[2] = {0, 0};
    float inches = 1e9f;
    Guide names;
    // Beside the names on the face of the unit is the app's own button
    const bool with_face = !layout().device && shown_.style == App::TouchLook::Unit && unit_;
    const float aside = with_face ? 13 * names_dpi() / 25.4f : 0;
    const float dpi[2] = {swapped() ? a_.second.dpi : a_.second.main_dpi, (swapped() ? a_.second.main_dpi : a_.second.dpi) * a_.match};
    for (int n = 0; n < 2; n++) {
        const bool window = (n == 1) == swapped();
        const float w = window ? a_.window_w : float(a_.second.w), h = window ? a_.window_h : float(a_.second.h), s = window ? a_.window_s : a_.second.scale;
        if (n == 1) {
            if (touch_needed(layout().device && v_->has_button_art())) room[1] = h * .42f;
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
    float aside_by = 0; // with the unit: by the middle of the frames of both, which are in line on it
    if (around) aside_by = (p.x + p.w / 2 - (unit_->opening(0).mid_x + unit_->opening(1).mid_x) / 2) * k[i];
    const SDL_FRect box{std::clamp(around ? std::round((a_.w - w) / 2 + aside_by) : std::floor((a_.w - w) / 2), std::min(0.f, a_.w - w), std::max(0.f, a_.w - w)), i ? 0 : a_.h - h, w, h};
    const bool touch = touch_needed(layout().device && v_->has_button_art());
    const SDL_FRect rest{16 * a_.s + (touch ? 0 : aside), h + 10 * a_.s, a_.w - 32 * a_.s - (touch ? 0 : aside), a_.h - h - 20 * a_.s};
    SDL_FRect panel{}; // behind the names, on the face of the unit
    if (i == 1 && !touch && guide_shown()) {
        float wide = 0;
        for (auto& row : names.rows) { float t = -names.size * 1.4f; for (auto& n : row) t += a_.g->text_width(n.key, names.size, Weight::SemiBold) + a_.g->text_width(n.text, names.size) + names.size * 3.1f; wide = std::max(wide, t); }
        const float in = names.size * .7f;
        panel = {rest.x + (rest.w - wide) / 2 - in, rest.y + (rest.h - names.height) / 2 - in * .7f, wide + 2 * in, names.height + 1.4f * in};
    }
    const bool on_face = i == 1 && !layout().device && face({0, 0, a_.w, a_.h}, touch, false, {box}, panel.w > 0 ? std::vector<SDL_FRect>{panel} : std::vector<SDL_FRect>{});
    if (i == 0 && around) { // the upper half of the unit, as far as the display goes; what is below the LCD is past the edge, its dark frame too
        const auto all = unit_->bounds();
        half_box_ = {box.x - (p.x - all.x) * k[0], a_.h - (p.y + p.h - all.y) * k[0] + std::ceil(.004f * h), all.w * k[0], all.h * k[0]};
        unit_->draw(a_.r, half_box_, nullptr, false);
        // The plate with the name is whole or not there: where the display ends within it, the case just below it goes on up to the edge
        const float over = p.y - all.y, cut = over * .33f * k[0] + half_box_.y, end = over * .8f * k[0] + half_box_.y;
        if (cut < 0 && end > 1) {
            const gw::RectF row{all.x, all.y + over * .82f, all.w, over * .01f};
            const float tall = end / (row.h * k[0]) * 1.03f;
            SDL_SetRenderScale(a_.r, 1, tall);
            unit_->draw_part(a_.r, {half_box_.x, 0, all.w * k[0], row.h * k[0]}, row, false);
            SDL_SetRenderScale(a_.r, 1, 1);
        }
    } else if (layout().device) v_->draw_part(a_.r, box, p, i == 1); else {
        const float tall = i == 1 && around ? halves() : 1; // the lower LCD as tall as the upper one is
        SDL_SetRenderScale(a_.r, 1, tall);
        from.draw_lcd(*a_.g, i, {box.x, box.y / tall, box.w, box.h / tall}, on_face || around ? Color{0, 0, 0} : theme.back);
        SDL_SetRenderScale(a_.r, 1, 1);
    }
    if (i == 0) return;
    if (touch) { if (!on_face) controller({0, h, a_.w, a_.h - h}, rest); chips_on_ = 1; }
    else if (guide_shown()) {
        if (on_face) printed(face_ ? face_->colour() : unit_colour(), [&] { draw_guide(names, rest); }); else draw_guide(names, rest);
    }
}

// Whether there have to be buttons to touch besides the picture.
bool PlayScreen::touch_now(bool on_unit) const {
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
    if (split()) { half(0); return; }
    const float m = layout().device ? 12 * a_.s : 0;
    if (layout().device) unit_on_ = 0;
    const SDL_FRect area{m, m, a_.w - 2 * m, a_.h - 2 * m};
    picture(area);
}

void PlayScreen::other_display() {
    if (split()) { if (layout().device) unit_on_ = 1; half(1); return; }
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
    if (controller_display() || touch_needed(layout().device && v_->has_button_art())) controller({0, 0, a_.w, a_.h}, area);
}

void PlayScreen::only_display() {
    const float m = layout().device ? 12 * a_.s : 0;
    SDL_FRect area{m, m, a_.w - 2 * m, a_.h - 2 * m};
    if (layout().device) unit_on_ = 0;
    if (touch_needed(layout().device && v_->has_button_art())) {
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
            const auto b = layout().device ? v_->bounds() : v_->opening(0).box;
            const bool stacked = !layout().device && game_.info->layout == gw::Layout::Vertical;
            const float side = std::max(least, std::min(a_.w * .28f, (a_.w - (a_.h - row) * b.w / (b.h * (stacked ? 2 : 1))) / 2 - 2 * e)); // what a narrow picture leaves
            touch_buttons({e, a_.h * .3f, side - e, a_.h * .7f - e}, {a_.w - side, a_.h * .3f, side - e, a_.h * .7f - e}, {side + e, a_.h - row - 6 * a_.s, a_.w - 2 * side - 2 * e, row});
            area = {side + e, area.y, a_.w - 2 * side - 2 * e, a_.h - row - 12 * a_.s - area.y};
        }
        chips_on_ = 0;
        if (a_.w >= a_.h || !surface(area, {0, 0, a_.w, area.y + area.h + 14 * a_.s}, true)) whole(area);
    } else if (guide_shown()) {
        const auto g = guide_under(a_.w - 32 * a_.s, a_.s, a_.h, 0);
        area.h = a_.h - g.height - 20 * a_.s - area.y;
        picture(area);
        if (device_behind() && unit_) a_.g->fill({0, area.y + area.h, a_.w, a_.h - area.y - area.h}, theme.back); // the names stay as easy to read
        const auto names = [&] { draw_guide(g, {16 * a_.s, a_.h - g.height - 10 * a_.s, a_.w - 32 * a_.s, g.height}); };
        if (surface_around() && unit_ && around_) printed(around_->colour(), names); else names();
    } else picture(area);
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
    if (run_ && !sound_asked_ && run_->sound_known()) { sound_asked_ = true; if (!run_->sound_error().empty()) { note("No sound: " + run_->sound_error(), 6); news = true; } }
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
    if (hold_.id >= 0 && (hold_.time += dt) > .6f) { menu_open(); news = true; }
    if (base_ && base_->update(run_->look(), a_.ghost)) news = a_.second_dirty = true;
    for (float* f : {&fade_, &around_fade_}) if (*f < 1) {
        const bool there = f == &fade_ ? bool(face_) : bool(around_);
        if (there) { *f = std::min(1.f, *f + std::min(dt, .05f) / .18f); news = a_.second_dirty = true; }
    }
    if (!coming_ && begun_ && error_.empty()) {
        const float was = wait_;
        wait_ += std::min(dt, .1f);
        const bool guide = start_.open && !start_.show;
        if (v_ && (((ready_ || (guide && !a_.dual())) && (!guide || sign_.known)) || wait_ > kPatience)) {
            coming_ = true;
            a_.held_place = a_.best_place();
            if (ready_) fade_ = around_fade_ = 1; // not softly on top of that
            a_.mark("game comes");
        }
        news |= coming_ || (was <= kPatience && wait_ > kPatience);
    }
    if (coming_ && come_ < 1) {
        come_ = std::min(1.f, come_ + std::min(dt, .05f) / kCome);
        if (come_ >= 1) for (auto& t : before_) t.reset();
        news = a_.second_dirty = true;
    }
    news |= sign_tick(std::min(dt, .05f));
    return news || (a_.dual() && a_.second_dirty);
}

void PlayScreen::frame() {
    auto& g = *a_.g;
    if (!begun_) { begun_ = true; start_open(); }
    if (a_.panel) start_ = {};
    for (auto& t : a_.second_events) {
        const bool good = t.page == a_.page() && (t.phase != 0 || start_.open || come_ > .5f); // not on what is not to be seen yet
        if (start_.open) { if (t.phase == 0 && good) start_close(); }
        else if (!paused() && (good || t.phase == 2)) pointer(600 + t.id, t.x, t.y, t.phase != 2, t.phase == 0);
    }
    if (!a_.notice.empty()) { note(std::move(a_.notice), 5); a_.notice.clear(); }
    follow_choice();
    if (!coming_ && v_ && ready_news_ != news_) { ready_news_ = news_; ready_ = probe() == 0; }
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
    if (run_) run_->volume = a_.volume;
    const auto game = [&](const std::function<void()>& draw) { in_game(draw); };
    const bool choosing = menu_.open && menu_.page == Page::Screens && !edit_.open && !a_.panel; // how the game looks: it stays as clear as in play
    const auto dim = [&] { if (paused() && !start_.open && !choosing) g.fill({0, 0, a_.w, a_.h}, {0, 0, 0, 150}); };
    const auto menus = [&] {
        if (!paused() || start_.open) return;
        a_.with_panel([&] {
            if (edit_.open) { edit_.frame(); if (!edit_.open) changed(); }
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
        game([&] { if (kind() >= 2) only_display(); else if (swapped()) other_display(); else game_display(); note_box(); quiet(); }); // the last: the other display has just gone, and the pictures for one are on their way
        dim();
        menus();
        return;
    }
    // The second display is redrawn only when what it shows has changed.
    std::string now = std::to_string(start_.open) + std::to_string(swapped()) + game_name(screens(), layout()) + std::to_string(int(layout().beside)) + std::to_string(layout().fill) + std::to_string(layout().device) + std::to_string(edit_.open) + std::to_string(int(std::ceil(edit_.waiting))) + std::to_string(a_.show_keys) + std::to_string(int(a_.touch_look)) + std::to_string(unit_ != nullptr) + std::to_string(a_.guide[1]) + std::to_string(a_.black)
        + std::to_string(a_.volume) + error_ + (a_.panel ? a_.panel->title + std::to_string(a_.panel->sel) : "") + (note_time_ > 0 ? note_ : "") + (v_ ? "v" + std::to_string(v_->data->view) + "/" + std::to_string(looks_) + "/" + std::to_string(news_) : "") + std::to_string(a_.ghost) + menu_.list.on + std::to_string(a_.last_pad) + letters_name(a_.pad())
        + "m" + std::to_string(menu_.open) + std::to_string(int(menu_.page)) + std::to_string(menu_.list.sel) + std::to_string(int(menu_.list.scroll.at)) + menu_.note + std::to_string(a_.match) + std::to_string(theme.back.r)
        + std::to_string(int(a_.window_w)) + "x" + std::to_string(int(a_.window_h)) + std::to_string(mouse_ > 0 ? int(mouse_ * 60) * (mouse_ < .5f) + 1 : 0);
    for (auto& [i, who] : held_) if (!who.empty()) now += "," + std::to_string(i);
    if (helper_beside()) now += "h" + helper_for(*game_.info, a_.controls, SDL_GetGamepadFromID(a_.helper_pad()), a_.back_key).key();
    if (now != second_shown_) { second_shown_ = now; a_.second_dirty = true; }
    const auto first = [&] { forget(0); if (helper_beside()) { helper_page(""); return; } game([&] { if (kind() < 2) game_display(); else only_display(); note_box(); if (!swapped()) quiet(); }); dim(); if (paused() && !start_.open && !choosing) pause_sign({0, 0, a_.w, a_.h}); };
    const auto other = [&] { forget(1); game([&] { if (kind() < 2) other_display(); if (swapped()) quiet(); }); dim(); menus(); };
    if (start_.open) start_frame(); // always here, whatever the other one is there for
    else if (swapped()) other(); else first();
    if (a_.second_dirty) a_.draw_second([&] { if (swapped()) first(); else other(); });
}

} // namespace ui
