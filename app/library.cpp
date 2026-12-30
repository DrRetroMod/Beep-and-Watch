#include "app.h"
#include "../third_party/stb_image.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace ui {
namespace {
std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }

Texture load_thumb(SDL_Renderer* r, const std::string& file, Halo& halo) {
    std::ifstream f(std::filesystem::u8path(file), std::ios::binary);
    gw::Bytes b((std::istreambuf_iterator<char>(f)), {});
    int w, h, n;
    unsigned char* px = b.empty() ? nullptr : stbi_load_from_memory(b.data(), int(b.size()), &w, &h, &n, 4);
    if (!px) return {};
    Texture t(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h));
    SDL_UpdateTexture(t.get(), nullptr, px, w * 4);
    SDL_SetTextureBlendMode(t.get(), SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    halo = Halo::make(r, px, w, h, w * 4);
    stbi_image_free(px);
    return t;
}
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
        if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) settings_event(e.gbutton.button);
        if (e.type == SDL_EVENT_MOUSE_WHEEL) list_.scroll -= e.wheel.y * 30 * a_.s;
        if (e.type == SDL_EVENT_KEY_DOWN) switch (e.key.scancode) {
        case SDL_SCANCODE_UP: settings_event(SDL_GAMEPAD_BUTTON_DPAD_UP); break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_TAB: settings_event(SDL_GAMEPAD_BUTTON_DPAD_DOWN); break;
        case SDL_SCANCODE_LEFT: settings_event(SDL_GAMEPAD_BUTTON_DPAD_LEFT); break;
        case SDL_SCANCODE_RIGHT: settings_event(SDL_GAMEPAD_BUTTON_DPAD_RIGHT); break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: if (!e.key.repeat) settings_event(SDL_GAMEPAD_BUTTON_SOUTH); break;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: if (!e.key.repeat) settings_event(SDL_GAMEPAD_BUTTON_EAST); break;
        default: break;
        }
        return;
    }
    const auto settings = [&] { open_ = true; head_ = false; go(Page::Main); };
    if (head_ || a_.games.empty()) { // the button at the top
        const int k = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? e.gbutton.button : e.type == SDL_EVENT_KEY_DOWN ? e.key.scancode == SDL_SCANCODE_UP ? SDL_GAMEPAD_BUTTON_DPAD_UP : e.key.scancode == SDL_SCANCODE_DOWN || e.key.scancode == SDL_SCANCODE_LEFT || e.key.scancode == SDL_SCANCODE_RIGHT ? SDL_GAMEPAD_BUTTON_DPAD_DOWN : e.key.scancode == SDL_SCANCODE_RETURN || e.key.scancode == SDL_SCANCODE_KP_ENTER ? SDL_GAMEPAD_BUTTON_SOUTH : -1 : -1;
        if (head_ && (k == SDL_GAMEPAD_BUTTON_SOUTH || k == SDL_GAMEPAD_BUTTON_START)) { settings(); return; }
        if (k == SDL_GAMEPAD_BUTTON_DPAD_DOWN || k == SDL_GAMEPAD_BUTTON_DPAD_LEFT || k == SDL_GAMEPAD_BUTTON_DPAD_RIGHT || k == SDL_GAMEPAD_BUTTON_EAST) { head_ = false; return; }
        if (k == SDL_GAMEPAD_BUTTON_DPAD_UP) { head_ = true; return; }
        if (e.type == SDL_EVENT_TEXT_INPUT) head_ = false;
    }
    const int count = int(visible().size());
    auto move = [&](int d) { if (count) { sel_ = std::clamp(sel_ + d, 0, count - 1); reveal_ = true; } };
    auto open = [&] { if (a_.games.empty()) { if (!a_.scanning) open_folder_dialog(a_); return; } const auto v = visible(); if (sel_ < int(v.size())) opened = a_.games[v[sel_]].info->id; };
    switch (e.type) {
    case SDL_EVENT_MOUSE_WHEEL: target_ -= e.wheel.y * 60 * a_.s; break;
    case SDL_EVENT_FINGER_MOTION: {
        const float d = e.tfinger.dy * a_.h;
        target_ -= d; scroll_ = target_;
        fling_ = fling_ * .4f - d * .6f;
        break;
    }
    case SDL_EVENT_FINGER_DOWN: fling_ = 0; target_ = scroll_; break;
    case SDL_EVENT_FINGER_UP: target_ += fling_ * 10; fling_ = 0; break;
    case SDL_EVENT_TEXT_INPUT:
        if (e.text.text[0] != ' ' || !search_.empty()) { search_ += e.text.text; sel_ = 0; target_ = 0; }
        break;
    case SDL_EVENT_KEY_DOWN:
        switch (e.key.key) {
        case SDLK_LEFT: move(-1); break;
        case SDLK_RIGHT: move(1); break;
        case SDLK_UP: if (sel_ >= cols_) move(-cols_); else head_ = a_.asks.empty(); break;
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
        switch (e.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: move(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: move(1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_UP: if (sel_ >= cols_) move(-cols_); else head_ = a_.asks.empty(); break;
        case SDL_GAMEPAD_BUTTON_BACK: if (a_.asks.empty()) settings(); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: move(cols_); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: open(); break;
        }
        break;
    }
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
    centre("Or put them into the Crystal32 folder in the Files app.", y + 208 * s, 15 * s, theme.soft, Weight::Medium);
#endif
#ifndef GW_MOBILE
    centre("You can also drop a folder onto this window.", y + 208 * s, 15 * s, theme.soft, Weight::Medium);
#endif
    const float sw = 100 * s;
    if (a_.button({a_.w - 20 * s - sw, 20 * s, sw, 36 * s}, "Settings", head_)) { a_.clicked = false; open_ = true; head_ = false; go(Page::Main); list_.shut = a_.pressed; }
    if (!a_.message.empty()) centre(a_.message, y + 240 * s, 16 * s, theme.alert, Weight::SemiBold);
}

bool LibraryScreen::tick(float dt) {
    bool news = edit_.tick(dt) || scroll_ != target_ || reveal_ || (a_.dual() && a_.second_dirty);
    if (!a_.message.empty() && !a_.games.empty() && !a_.scanning && !a_.importing && (a_.message_time += dt) > 8) { a_.message.clear(); news = true; }
    return news;
}

void LibraryScreen::frame(float dt) {
    if (!a_.asks.empty()) open_ = edit_.open = false; // first say which game that artwork is for
    if (edit_.open) { a_.g->fill({0, 0, a_.w, a_.h}, theme.back); edit_.frame(); if (!edit_.open) { list_.shut = true; a_.redraw(); } return; }
    if (!open_) { library_frame(dt); if (open_) a_.redraw(); return; }
    const bool c = a_.clicked, p = a_.pressed;
    const float x = a_.mx, y = a_.my;
    a_.clicked = a_.pressed = false; a_.mx = a_.my = -1;
    library_frame(dt);
    a_.clicked = c; a_.pressed = p; a_.mx = x; a_.my = y;
    a_.g->fill({0, 0, a_.w, a_.h}, {theme.back.r, theme.back.g, theme.back.b, 170});
    settings_frame();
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
        target_ = std::clamp(target_, top + ch + gap - view_h, top);
        reveal_ = false;
    }
    target_ = std::clamp(target_, 0.f, limit);
    scroll_ += (target_ - scroll_) * std::min(1.f, dt * 18);
    if (std::abs(target_ - scroll_) < .3f) scroll_ = target_;

    bool all = true;
    for (int i = 0; i < int(list.size()); i++) {
        const SDL_FRect card{pad + (i % cols_) * (cw + gap), head + 6 * s + (i / cols_) * (ch + gap) - scroll_, cw, ch};
        const bool near = card.y < a_.h + ch && card.y + card.h > head - ch;
        auto& e = a_.games[list[i]];
        if (!near) continue;
        if (!e.thumb && !e.thumb_wanted && !e.thumb_failed) {
            const std::string file = a_.thumb_path(*e.info), id = e.info->id;
            e.thumb = load_thumb(a_.r, file, e.halo);
            if (!e.thumb) {
                e.thumb_wanted = true;
                App* a = &a_;
                a_.worker->post([a, file, id, info = e.info, rom = e.rom, art = e.art] {
                    std::shared_ptr<GameData> d = load_game(*info, rom, art, "", 1400);
                    if (d->error.empty()) { // play a few seconds so the picture shows a game in progress
                        auto& m = *d->machine;
                        m.run(32768 * 3);
                        m.press(gw::Action::GameA, true); m.run(8000);
                        m.press(gw::Action::GameA, false); m.run(32768 * 6);
                    }
                    a->finish([a, d, file, id, rom, art] {
                        auto* e = a->entry(id);
                        if (!e || e->rom != rom || e->art != art) return; // the artwork was replaced meanwhile
                        e->error = d->error;
                        e->thumb_failed = !d->error.empty() || !a->make_thumb(std::move(*d), file);
                        if (!e->thumb_failed) e->thumb = load_thumb(a->r, file, e->halo);
                        e->thumb_wanted = false;
                    });
                }, card.y < a_.h && card.y + card.h > head);
            }
        }
        if (card.y > a_.h || card.y + card.h < head) continue;
        all &= e.thumb || e.thumb_failed;
        const bool hot = a_.hover(card) && a_.my > head;
        if (i == sel_ && !head_) g.outline(card, 10 * s, 2 * s, theme.ink, theme.raised);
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
        } else {
            const std::string t = e.thumb_failed ? "Can't load this game" : "Preparing image...";
            g.text(t, card.x + (cw - g.text_width(t, 14 * s)) / 2, card.y + art_h / 2, 14 * s, e.thumb_failed ? theme.alert : theme.soft);
        }
        g.text(g.fit(e.info->title, 17 * s, cw - 24 * s, Weight::SemiBold), card.x + 12 * s, card.y + art_h + 6 * s, 17 * s, theme.ink, Weight::SemiBold);
        std::string sub = std::to_string(e.info->year);
        if (e.info->screen_count == 2) sub += ", two screens";
        if (e.art.empty()) sub += ", no artwork";
        if (!e.error.empty()) sub = e.error;
        g.text(g.fit(sub, 14 * s, cw - 24 * s), card.x + 12 * s, card.y + art_h + 28 * s, 14 * s, e.error.empty() ? theme.soft : theme.alert);
    }

    if (all && !ready_) { ready_ = true; a_.mark("every visible picture ready"); }

    // header, over the scrolled cards
    g.fill({0, 0, a_.w, head}, theme.back);
    g.fill({pad, head - 1.5f * s, a_.w - 2 * pad, 1.5f * s}, theme.ink);
    float x = pad;
    if (a_.w > 620 * s) x += g.text("Crystal32", pad, 20 * s, 30 * s, theme.ink, Weight::SemiBold) + 16 * s;
    if (!a_.asks.empty()) { // which game is this pack for?
        const float bw = 84 * s;
        if (a_.button({a_.w - pad - bw, 20 * s, bw, 36 * s}, "Skip")) a_.answer("");
        else g.text(g.fit("Choose the game that " + a_.asks.front().name + " is for", 18 * s, a_.w - pad - bw - 16 * s - x, Weight::SemiBold), x, 29 * s, 18 * s, theme.ink, Weight::SemiBold);
        a_.toast();
        return;
    }
    const std::string info = std::to_string(list.size()) + (list.size() == 1 ? " game" : " games");
    const float bw = 100 * s, right = a_.w - pad, sw = std::min(a_.w > 620 * s ? 230 * s : a_.w, right - bw - 14 * s - x);
    if (a_.button({right - bw, 20 * s, bw, 36 * s}, "Settings", head_)) { a_.clicked = false; a_.message.clear(); open_ = true; head_ = false; go(Page::Main); list_.shut = a_.pressed; }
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
    const std::string now = e ? std::string(e->info->id) + (e->thumb ? "+" : e->thumb_failed ? "!" : "-") + (a_.asks.empty() ? "" : "?") : "";
    if (now != shown_) { shown_ = now; a_.second_dirty = true; }
    if (!a_.second_dirty) return;
    a_.draw_second([&] {
        auto& g = *a_.g;
        const float s = a_.s;
        if (!e) { g.text("Crystal32", (a_.w - g.text_width("Crystal32", 40 * s, Weight::SemiBold)) / 2, a_.h / 2 - 20 * s, 40 * s, theme.ink, Weight::SemiBold); return; }
        const float foot = 104 * s;
        if (e->thumb) {
            float tw = 0, th = 0;
            SDL_GetTextureSize(e->thumb.get(), &tw, &th);
            const float k = std::min((a_.w - 40 * s) / tw, (a_.h - foot - 30 * s) / th);
            const SDL_FRect dst{(a_.w - tw * k) / 2, 16 * s + (a_.h - foot - 30 * s - th * k) / 2, tw * k, th * k};
            e->halo.draw(a_.r, dst, theme.edge);
            SDL_RenderTexture(a_.r, e->thumb.get(), nullptr, &dst);
        }
        const float bw = 120 * s, left = 24 * s, y = a_.h - foot;
        g.text(g.fit(e->info->title, 26 * s, a_.w - bw - 3 * left, Weight::SemiBold), left, y + 14 * s, 26 * s, theme.ink, Weight::SemiBold);
        g.text(e->error.empty() ? std::to_string(e->info->year) : g.fit(e->error, 16 * s, a_.w - bw - 3 * left), left, y + 48 * s, 16 * s, e->error.empty() ? theme.soft : theme.alert);
        if (a_.button({a_.w - left - bw, y + 18 * s, bw, 48 * s}, a_.asks.empty() ? "Play" : "Use", true) && !settings_open()) opened = e->info->id;
    });
}

} // namespace ui
