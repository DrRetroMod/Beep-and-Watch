#include "app.h"
#include "helper.h"
#include "splash.h"
#include <algorithm>
#include <cmath>

namespace ui {
namespace {
std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
} // namespace

std::vector<int> LibraryScreen::visible() const {
    std::vector<int> v;
    const std::string q = lower(search_);
    for (size_t i = 0; i < a_.games.size(); i++)
        if (q.empty() || lower(a_.games[i].info->title).find(q) != std::string::npos) v.push_back(int(i));
    return v;
}

void LibraryScreen::event(const SDL_Event& e) {
    if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) { // only while controls are changed; otherwise the stick arrives as the D-pad
        for (const bool positive : {false, true}) {
            const int src = axis_source(e.gaxis.axis, positive), v = positive ? e.gaxis.value : -int(e.gaxis.value);
            const bool was = pushed_.count(src) > 0, on = v > (was ? 9000 : 16000);
            if (on == was) continue;
            if (!on) { pushed_.erase(src); continue; }
            pushed_.insert(src);
            if (edit_.open) edit_.press(kPad, src, e.gaxis.which);
            a_.redraw();
        }
        return;
    }
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) a_.last_pad = e.gbutton.which;
    if (edit_.open) {
        edit_.event(e);
        if (!edit_.open) a_.redraw();
        return;
    }
    if (open_) {
        if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) settings_event(menu_button(e.gbutton.button, e.gbutton.which));
        if (e.type == SDL_EVENT_MOUSE_WHEEL) list_.scroll.by(-e.wheel.y * 60 * a_.s);
        if (e.type == SDL_EVENT_KEY_DOWN) switch (e.key.scancode) {
        case SDL_SCANCODE_UP: settings_event(SDL_GAMEPAD_BUTTON_DPAD_UP); break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_TAB: settings_event(SDL_GAMEPAD_BUTTON_DPAD_DOWN); break;
        case SDL_SCANCODE_LEFT: settings_event(SDL_GAMEPAD_BUTTON_DPAD_LEFT); break;
        case SDL_SCANCODE_RIGHT: settings_event(SDL_GAMEPAD_BUTTON_DPAD_RIGHT); break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: if (!e.key.repeat) settings_event(SDL_GAMEPAD_BUTTON_SOUTH); break;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: case SDL_SCANCODE_BACKSPACE: if (!e.key.repeat) settings_event(SDL_GAMEPAD_BUTTON_EAST); break;
        default: break;
        }
        return;
    }
    const bool head = head_ != Head::None;
    if (head || a_.games.empty()) { // the buttons at the top
        const int k = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? menu_button(e.gbutton.button, e.gbutton.which) : e.type == SDL_EVENT_KEY_DOWN ? e.key.scancode == SDL_SCANCODE_UP ? SDL_GAMEPAD_BUTTON_DPAD_UP : e.key.scancode == SDL_SCANCODE_DOWN ? SDL_GAMEPAD_BUTTON_DPAD_DOWN : e.key.scancode == SDL_SCANCODE_LEFT ? SDL_GAMEPAD_BUTTON_DPAD_LEFT : e.key.scancode == SDL_SCANCODE_RIGHT ? SDL_GAMEPAD_BUTTON_DPAD_RIGHT : e.key.scancode == SDL_SCANCODE_RETURN || e.key.scancode == SDL_SCANCODE_KP_ENTER ? SDL_GAMEPAD_BUTTON_SOUTH : -1 : -1;
        if (head && (k == SDL_GAMEPAD_BUTTON_SOUTH || k == SDL_GAMEPAD_BUTTON_START)) { if (e.type != SDL_EVENT_KEY_DOWN || !e.key.repeat) { if (head_ == Head::Mode) a_.toggle_mode(); else open_settings(); } return; }
        if (head && (k == SDL_GAMEPAD_BUTTON_DPAD_LEFT || k == SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) { head_ = k == SDL_GAMEPAD_BUTTON_DPAD_LEFT ? Head::Mode : Head::Settings; return; }
        if (k == SDL_GAMEPAD_BUTTON_DPAD_DOWN || k == SDL_GAMEPAD_BUTTON_EAST) { head_ = Head::None; return; }
        if (k == SDL_GAMEPAD_BUTTON_DPAD_UP) { if (!head) head_ = Head::Settings; return; }
        if (e.type == SDL_EVENT_TEXT_INPUT) head_ = Head::None;
    }
    const int count = int(visible().size());
    auto move = [&](int d) { if (count) { sel_ = std::clamp(sel_ + d, 0, count - 1); reveal_ = true; } };
    auto open = [&] { if (a_.games.empty()) { if (!a_.scanning) open_folder_dialog(a_); return; } const auto v = visible(); if (sel_ < int(v.size())) opened = a_.games[v[sel_]].info->id; };
    switch (e.type) {
    case SDL_EVENT_MOUSE_WHEEL: scroll_.by(-e.wheel.y * 60 * a_.s); break;
    case SDL_EVENT_FINGER_MOTION: if (a_.drags[0].far) aim_.clear(); break; // scrolling
    case SDL_EVENT_FINGER_DOWN:
        by_finger_ = true;
        aim_.clear();
        if (!scroll_.moving()) for (auto& [box, id] : cards_) if (const SDL_FPoint p{e.tfinger.x * a_.w, e.tfinger.y * a_.h}; SDL_PointInRectFloat(&p, &box)) aim_ = id;
        break;
    case SDL_EVENT_TEXT_INPUT:
        if (e.text.text[0] != ' ' || !search_.empty()) { search_ += e.text.text; sel_ = 0; scroll_.to(0); }
        break;
    case SDL_EVENT_KEY_DOWN:
        switch (e.key.key) {
        case SDLK_LEFT: move(-1); break;
        case SDLK_RIGHT: move(1); break;
        case SDLK_UP: if (sel_ >= cols_) move(-cols_); else if (a_.asks.empty()) head_ = Head::Settings; break;
        case SDLK_DOWN: move(cols_); break;
        case SDLK_PAGEUP: move(-cols_ * 3); break;
        case SDLK_PAGEDOWN: move(cols_ * 3); break;
#ifdef GW_MOBILE
        case SDLK_RETURN: case SDLK_KP_ENTER: if (SDL_TextInputActive(a_.window)) SDL_StopTextInput(a_.window); else open(); break;
#else
        case SDLK_RETURN: case SDLK_KP_ENTER: if (!e.key.repeat) open(); break;
#endif
        case SDLK_BACKSPACE: while (!search_.empty()) { const char c = search_.back(); search_.pop_back(); if ((c & 0xc0) != 0x80) break; } sel_ = 0; break;
        case SDLK_ESCAPE: if (!a_.asks.empty()) a_.answer(""); else search_.clear(); break;
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        switch (menu_button(e.gbutton.button, e.gbutton.which)) {
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: move(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: move(1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_UP: if (sel_ >= cols_) move(-cols_); else if (a_.asks.empty()) head_ = Head::Settings; break;
        case SDL_GAMEPAD_BUTTON_BACK: if (a_.asks.empty()) open_settings(); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: move(cols_); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: open(); break;
        }
        break;
    }
}

// Light and dark, and the settings; 144 points together.
float LibraryScreen::settings_width() const { return (a_.w > 520 * a_.s ? 122 : 36) * a_.s; } // on a narrow phone just the symbol

void LibraryScreen::head_buttons(float right, float y) {
    const float s = a_.s, w = settings_width();
    const bool on = head_ == Head::Settings;
    const SDL_FRect b{right - w, y, w, 36 * s};
    const bool hit = a_.button(b, "", on);
    const float size = std::round(20 * s), text = 15 * s, words = w > b.h ? 7 * s + a_.g->text_width("Settings", text, Weight::SemiBold) : 0, x = b.x + (b.w - size - words) / 2;
    a_.g->icon(Icon::Settings, x, b.y + (b.h - size) / 2, size, on ? theme.back : theme.ink);
    if (words > 0) a_.g->text("Settings", x + size + 7 * s, b.y + (b.h - text) / 2, text, on ? theme.back : theme.ink, Weight::SemiBold);
    if (hit) { a_.clicked = false; open_settings(); }
    if (a_.mode_button({b.x - 44 * s, y, 36 * s, 36 * s}, head_ == Head::Mode)) { a_.clicked = false; a_.toggle_mode(); }
}

void LibraryScreen::welcome() {
    auto& g = *a_.g;
    const float s = a_.s, cx = a_.w / 2, y = a_.h / 2 - 130 * s;
    auto centre = [&](const std::string& t, float yy, float size, Color c, Weight w) { size *= std::min(1.f, (a_.w - 40 * s) / g.text_width(t, size, w)); g.text(t, cx - g.text_width(t, size, w) / 2, yy, size, c, w); };
    centre("Add your games", y, 40 * s, theme.ink, Weight::SemiBold);
    centre("Choose the folder that holds your MAME game zips and artwork zips.", y + 62 * s, 18 * s, theme.ink, Weight::Medium);
    centre("Game files have names like gnw_ball.zip.", y + 88 * s, 18 * s, theme.soft, Weight::Medium);
    centre("Subfolders are included. Your files are never changed.", y + 112 * s, 18 * s, theme.soft, Weight::Medium);
    if (a_.button({cx - 90 * s, y + 150 * s, 180 * s, 44 * s}, "Choose folder", true)) open_folder_dialog(a_);
#ifdef GW_IOS
    centre("Or put them into the Beep & Watch folder in the Files app.", y + 208 * s, 15 * s, theme.soft, Weight::Medium);
#endif
#ifndef GW_MOBILE
    centre("You can also drop a folder onto this window.", y + 208 * s, 15 * s, theme.soft, Weight::Medium);
#endif
    head_buttons(a_.w - 20 * s, 20 * s);
    if (!a_.message.empty()) centre(a_.message, y + 240 * s, 16 * s, theme.alert, Weight::SemiBold);
}

bool LibraryScreen::tick(float dt) {
    a_.thumbs_tick(near_);
    // The game highlighted for a moment is read already, so that it opens at once
    const auto list = visible();
    if (sel_ != sel_was_) by_mouse_ = by_finger_ = false;
    sel_was_ = sel_;
    if (scroll_.moving()) aim_.clear();
    const Entry* e = nullptr;
    if (list.empty() || settings_open() || a_.panel || a_.scanning || a_.importing || !a_.asks.empty()) {}
    else if (by_finger_) e = aim_.empty() ? nullptr : a_.entry(aim_); // a tap opens at once: it begins when the finger goes down
    else if (by_mouse_ && !hot_.empty()) e = a_.entry(hot_);
    else e = &a_.games[size_t(list[size_t(std::clamp(sel_, 0, int(list.size()) - 1))])];
    if (!e || rest_on_ != e->info->id) { if (!rest_on_.empty() || rest_ < 0) PlayScreen::forget(a_); rest_ = 0; rest_on_ = e ? e->info->id : ""; }
    else if (scroll_.moving() || reveal_ || a_.thumbs_busy()) { if (rest_ > 0) rest_ = 0; }
    else if (rest_ >= 0 && (rest_ += dt) > (by_finger_ ? 0 : by_mouse_ ? .12f : .3f)) { rest_ = -1; PlayScreen::prepare(a_, *e); }
    bool news = edit_.tick(dt) || scroll_.moving() || reveal_ || (a_.dual() && a_.second_dirty);
    if (!a_.message.empty() && !a_.games.empty() && !a_.scanning && !a_.importing && (a_.message_time += dt) > 8) { a_.message.clear(); news = true; }
    return news;
}

void LibraryScreen::frame(float dt) {
    if (!a_.asks.empty()) open_ = edit_.open = false; // first say which game that artwork is for
    if (!open_ && !edit_.open) { library_frame(dt); if (open_) a_.redraw(); return; }
    const bool c = a_.clicked, p = a_.pressed;
    const float x = a_.mx, y = a_.my;
    a_.clicked = a_.pressed = false; a_.mx = a_.my = -1;
    library_frame(dt);
    a_.clicked = c; a_.pressed = p; a_.mx = x; a_.my = y;
    a_.g->fill({0, 0, a_.w, a_.h}, {theme.back.r, theme.back.g, theme.back.b, 170});
    if (edit_.open) { edit_.frame(); if (!edit_.open) a_.redraw(); }
    else settings_frame();
    a_.toast();
}

void LibraryScreen::library_frame(float dt) {
    auto& g = *a_.g;
    const float s = a_.s;
    if (a_.games.empty() && a_.scanning) {
        const std::string t = "Looking for games...";
        g.text(t, (a_.w - g.text_width(t, 22 * a_.s, Weight::Medium)) / 2, a_.h / 2 - 14 * a_.s, 22 * a_.s, theme.soft, Weight::Medium);
        return;
    }
    if (a_.games.empty()) { welcome(); return; }

    const float head = 76 * s, pad = 28 * s, gap = 18 * s;
    cols_ = std::max(1, int((a_.w - 2 * pad + gap) / ((a_.w < 500 * s ? 150 : 230) * s + gap))); // two on a phone held upright
    const float cw = (a_.w - 2 * pad - gap * (cols_ - 1)) / cols_, art_h = cw * .8f, ch = art_h + 56 * s;
    const auto list = visible();
    sel_ = std::clamp(sel_, 0, std::max(0, int(list.size()) - 1));
    const int rows = (int(list.size()) + cols_ - 1) / cols_;
    const float view_h = a_.h - head, limit = std::max(0.f, rows * (ch + gap) + pad - view_h);
    if (reveal_) {
        const float top = (sel_ / cols_) * (ch + gap);
        scroll_.show(top + ch + gap - view_h, top);
        reveal_ = false;
    }
    if (!settings_open()) scroll_.step(a_, head, view_h, limit, false);

    bool all = true;
    near_.clear();
    cards_.clear();
    std::string under;
    for (int i = 0; i < int(list.size()); i++) {
        const SDL_FRect card{pad + (i % cols_) * (cw + gap), head + 6 * s + (i / cols_) * (ch + gap) - scroll_.at, cw, ch};
        const bool near = card.y < a_.h + ch && card.y + card.h > head - ch;
        auto& e = a_.games[list[i]];
        if (!near) continue;
        if (card.y > a_.h || card.y + card.h < head) continue;
        near_.push_back(list[size_t(i)]);
        cards_.push_back({card, e.info->id});
        all &= e.thumb || e.thumb_failed;
        const bool hot = a_.hover(card) && a_.my > head;
        if (hot) under = e.info->id;
        if (i == sel_ && head_ == Head::None) g.outline(card, 10 * s, 2 * s, theme.ink, theme.raised);
        else if (hot) g.round(card, 10 * s, theme.raised);
        if (hot && a_.clicked) { sel_ = i; opened = e.info->id; }
        if (e.thumb) {
            const float m = 12 * s, aw = cw - 2 * m, ah = art_h - m;
            float tw = 0, th = 0;
            SDL_GetTextureSize(e.thumb.get(), &tw, &th);
            const float k = std::min(aw / tw, ah / th);
            const SDL_FRect dst{card.x + (cw - tw * k) / 2, card.y + m + (ah - th * k) / 2, tw * k, th * k};
            e.halo.draw(a_.r, dst, theme.edge);
            SDL_RenderTexture(a_.r, e.thumb.get(), nullptr, &dst);
        } else if (e.thumb_failed) {
            const std::string t = "Can't load this game";
            g.text(t, card.x + (cw - g.text_width(t, 14 * s)) / 2, card.y + art_h / 2, 14 * s, theme.alert);
        } else { // the place of a device, until its picture is there
            const bool folds = e.info->layout == gw::Layout::Vertical;
            const float h = art_h * (folds ? .84f : .62f), w = std::min(cw - 24 * s, folds ? h * 1.15f : h * 1.62f), x = card.x + (cw - w) / 2, y = card.y + 12 * s + (art_h - 12 * s - h) / 2;
            g.round({x, y, w, h}, 10 * s, theme.sunken);
            for (int i = 0; i < (folds ? 2 : 1); i++) g.round({x + w * .27f, y + h * (folds ? .1f + .48f * i : .24f), w * .46f, h * (folds ? .32f : .5f)}, 5 * s, theme.back);
        }
        g.text(g.fit(e.info->title, 17 * s, cw - 24 * s, Weight::SemiBold), card.x + 12 * s, card.y + art_h + 6 * s, 17 * s, theme.ink, Weight::SemiBold);
        std::string sub = std::to_string(e.info->year);
        if (e.info->screen_count == 2) sub += ", two screens";
        if (e.art.empty()) sub += ", no artwork";
        if (!e.error.empty()) sub = e.error;
        g.text(g.fit(sub, 14 * s, cw - 24 * s), card.x + 12 * s, card.y + art_h + 28 * s, 14 * s, e.error.empty() ? theme.soft : theme.alert);
    }

    if (under != hot_) { hot_ = under; if (!hot_.empty() && !by_finger_) by_mouse_ = true; }
    if (all && !ready_) { ready_ = true; a_.mark("every visible picture ready"); }

    // header, over the scrolled cards
    g.fill({0, 0, a_.w, head}, theme.back);
    g.fill({pad, head - 1.5f * s, a_.w - 2 * pad, 1.5f * s}, theme.ink);
    float x = pad;
    if (a_.logo && a_.w > 620 * s) { a_.logo->draw(g, {pad, 18 * s, 38 * s, 38 * s}, theme.ink, theme.soft); x += 46 * s; }
    if (a_.w > 620 * s) x += g.text("Beep & Watch", x, 20 * s, 30 * s, theme.ink, Weight::SemiBold) + 16 * s;
    if (!a_.asks.empty()) { // which game is this pack for?
        const float bw = 84 * s;
        if (a_.button({a_.w - pad - bw, 20 * s, bw, 36 * s}, "Skip")) a_.answer("");
        else g.text(g.fit("Choose the game that " + a_.asks.front().name + " is for", 18 * s, a_.w - pad - bw - 16 * s - x, Weight::SemiBold), x, 29 * s, 18 * s, theme.ink, Weight::SemiBold);
        a_.toast();
        return;
    }
    const std::string info = std::to_string(list.size()) + (list.size() == 1 ? " game" : " games");
    const float bw = settings_width() + 44 * s, right = a_.w - pad, sw = std::min(a_.w > 620 * s ? 230 * s : a_.w, right - bw - 14 * s - x);
    head_buttons(right, 20 * s);
    const SDL_FRect box{right - bw - 14 * s - sw, 20 * s, sw, 36 * s};
    if (box.x - x > 70 * s) g.text(info, x, 31 * s, 16 * s, theme.soft);
    g.round(box, 6 * s, theme.sunken);
    if (a_.hover(box) && a_.clicked) SDL_StartTextInput(a_.window); // brings up the on-screen keyboard
    if (search_.empty()) g.text("Type to search", box.x + 12 * s, box.y + 9 * s, 16 * s, theme.soft);
    else {
        const float tw = g.text(g.fit(search_, 16 * s, sw - 30 * s), box.x + 12 * s, box.y + 9 * s, 16 * s, theme.ink);
        g.fill({box.x + 14 * s + tw, box.y + 9 * s, 1.5f * s, 18 * s}, theme.alert);
    }
    if (list.empty()) g.text("No game matches \"" + search_ + "\". Press Esc to clear the search.", pad, head + 30 * s, 18 * s, theme.ink);
    a_.toast();
}

void LibraryScreen::second_frame() {
    const auto list = visible();
    Entry* e = list.empty() ? nullptr : &a_.games[list[std::clamp(sel_, 0, int(list.size()) - 1)]];
    const SDL_JoystickID id = e && a_.asks.empty() ? a_.helper_pad() : 0;
    const Helper help = id ? helper_for(*e->info, a_.controls, SDL_GetGamepadFromID(id), a_.back_key) : Helper{};
    const std::string now = e ? help.key() + e->info->id + (e->thumb ? "+" : e->thumb_failed ? "!" : "-") + (a_.asks.empty() ? "" : "?") + e->error : "";
    if (now != shown_) { shown_ = now; a_.second_dirty = true; }
    if (!a_.second_dirty) return;
    a_.draw_second([&] {
        auto& g = *a_.g;
        const float s = a_.s;
        // After the start screen its parts appear one after the other, from the top: the picture, the controller, the name
        const auto veil = [&](int step, SDL_FRect on) { if (const float seen = (a_.page_in - step * App::kStep) / App::kStepFade; seen < 1) g.fill(on, {theme.back.r, theme.back.g, theme.back.b, uint8_t(255 * (1 - std::max(seen, 0.f)))}); };
        if (a_.page_in <= 0) return;
        if (!e) { g.text("Beep & Watch", (a_.w - g.text_width("Beep & Watch", 40 * s, Weight::SemiBold)) / 2, a_.h / 2 - 20 * s, 40 * s, theme.ink, Weight::SemiBold); veil(0, {0, 0, a_.w, a_.h}); return; }
        const float least = helper_text(a_.second.dpi);
        const bool slim = id && e->error.empty(); // the name and the year on one line
        const float foot = slim ? 68 * s : 104 * s;
        SDL_FRect room{20 * s, 16 * s, a_.w - 40 * s, a_.h - foot - (slim ? 26 : 30) * s};
        float tw = e->info->layout == gw::Layout::Vertical ? 1.f : 1.6f, th = 1; // about, until the picture is there
        const SDL_FRect part = id ? e->unit : SDL_FRect{0, 0, 1, 1}; // next to the helper there is no room for its margins
        SDL_FRect src{};
        if (e->thumb) {
            SDL_GetTextureSize(e->thumb.get(), &tw, &th);
            src = {part.x * tw, part.y * th, tw = part.w * tw, th = part.h * th};
        }
        if (id) { // the picture stays the larger of the two
            SDL_FRect at = room;
            if (tw < th * 1.3f) { // beside a tall one
                const float w = std::min(room.w * .53f, room.h * tw / th);
                at = {room.x + w + 18 * s, room.y, room.w - w - 18 * s, room.h};
                room.w = w;
            } else {
                room.h = std::round(room.h * .5f);
                at = {room.x, room.y + room.h + 12 * s, room.w, at.h - room.h - 12 * s};
            }
            draw_helper(g, help, at, least, {}, check_, false);
            if (check_) check_->picture = {room.x + (room.w - tw * std::min(room.w / tw, room.h / th)) / 2, room.y + (room.h - th * std::min(room.w / tw, room.h / th)) / 2, tw * std::min(room.w / tw, room.h / th), th * std::min(room.w / tw, room.h / th)};
        }
        if (e->thumb) {
            const float k = std::min(room.w / tw, room.h / th);
            const SDL_FRect dst{room.x + (room.w - tw * k) / 2, room.y + (room.h - th * k) / 2, tw * k, th * k};
            const SDL_FRect whole{dst.x - src.x * k, dst.y - src.y * k, dst.w / part.w, dst.h / part.h};
            e->halo.draw(a_.r, whole, theme.edge);
            SDL_RenderTexture(a_.r, e->thumb.get(), nullptr, &whole);
        }
        const float bw = 120 * s, left = 24 * s, y = a_.h - foot;
        if (id && tw < th * 1.3f) { const float x = room.x + room.w + 9 * s; veil(0, {0, 0, x, y}); veil(1, {x, 0, a_.w - x, y}); }
        else if (id) { const float down = room.y + room.h + 6 * s; veil(0, {0, 0, a_.w, down}); veil(1, {0, down, a_.w, y - down}); }
        else veil(0, {0, 0, a_.w, y});
        struct Last { std::function<void()> f; ~Last() { f(); } } last{[&] { veil(2, {0, y, a_.w, a_.h - y}); }};
        if (slim) {
            const float free = a_.w - bw - 3 * left, mid = y + 34 * s;
            const std::string year = std::to_string(e->info->year), name = e->info->title;
            float size = std::max(26 * s, least);
            const auto wide = [&](const std::string& t) { return g.text_width(t, size, Weight::SemiBold); };
            // On two lines where it is too long: the second begins where both are about equally long, or with the year
            std::string one = name, two;
            if (wide(name + "  " + year) > free) {
                size = std::max(24 * s, least);
                if (wide(name) > free) for (size_t i = name.find(' '); i != std::string::npos; i = name.find(' ', i + 1))
                    if (wide(name.substr(0, i)) <= free && (two.empty() || i <= name.find('(') - 1)) one = name.substr(0, i), two = name.substr(i + 1);
                while (std::max(wide(one), wide(two + "  " + year)) > free) size *= .97f;
                const float gap = size * .95f, x = left + g.text(one, left, mid - gap / 2 - size * .54f, size, theme.ink, Weight::SemiBold) * 0;
                const float w = two.empty() ? 0 : g.text(two, x, mid + gap / 2 - size * .54f, size, theme.ink, Weight::SemiBold) + size * .4f;
                g.text(year, x + w, mid + gap / 2 - size * .54f, size, theme.soft);
            } else {
                const float w = g.text(one, left, mid - size * .54f, size, theme.ink, Weight::SemiBold) + size * .4f;
                g.text(year, left + w, mid - size * .54f, size, theme.soft);
            }
            if (check_) check_->smallest = std::min(check_->smallest, size);
            if (a_.button({a_.w - left - bw, y + 10 * s, bw, 48 * s}, a_.asks.empty() ? "Play" : "Use", true, std::max(15 * s, least) / s) && !settings_open()) opened = e->info->id;
            return;
        }
        g.text(g.fit(e->info->title, 26 * s, a_.w - bw - 3 * left, Weight::SemiBold), left, y + 14 * s, 26 * s, theme.ink, Weight::SemiBold);
        g.text(e->error.empty() ? std::to_string(e->info->year) : g.fit(e->error, 16 * s, a_.w - bw - 3 * left), left, y + 48 * s, 16 * s, e->error.empty() ? theme.soft : theme.alert);
        if (a_.button({a_.w - left - bw, y + 18 * s, bw, 48 * s}, a_.asks.empty() ? "Play" : "Use", true) && !settings_open()) opened = e->info->id;
    });
}

std::string LibraryScreen::helper_test(const std::string& folder) {
    std::string out;
    const Controls keep = a_.controls;
    const auto list = visible();
    const int was = sel_;
    const SDL_JoystickID id = a_.helper_pad();
    if (!id) return "no controller";
    int shapes = 0, bent = 0;
    for (int i = 0; i < int(list.size()); i++) for (int round = 0; round < 4; round++) {
        sel_ = i;
        const Entry& e = a_.games[list[size_t(i)]];
        shapes += round == 0 && e.thumb;
        a_.controls = keep;
        if (round) mix_controls(a_.controls, *e.info, round);
        HelperCheck c;
        check_ = &c;
        a_.second_dirty = true;
        second_frame();
        if (!folder.empty() && !round) second_fake_save(folder + "/" + e.info->id + ".png");
        const std::string bad = helper_problems(helper_for(*e.info, a_.controls, SDL_GetGamepadFromID(id), a_.back_key), a_.controls, *e.info, c, {0, 0, float(a_.second.w), float(a_.second.h)}, helper_text(a_.second.dpi));
        if (!round) { bent += c.bent; if (c.below) out += "\n  " + std::string(e.info->id) + " buttons below the names"; }
        if (!bad.empty()) out += "\n  " + std::string(e.info->id) + (round ? " changed " + std::to_string(round) : "") + bad;
    }
    a_.controls = keep;
    check_ = nullptr;
    sel_ = was;
    a_.second_dirty = true;
    return std::to_string(list.size()) + " games, " + std::to_string(shapes) + " with pictures, " + std::to_string(bent) + " lines not straight" + (out.empty() ? ", helper ok" : out);
}

} // namespace ui
