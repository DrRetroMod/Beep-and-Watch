// The first start: where the games and the artwork are, how it should look, and where the menu is. Its pictures are those of
// the player's own games, made by the same code that shows a game.
#include "app.h"
#include <algorithm>
#include <cmath>

namespace ui {
namespace {
using B = App::Below;

std::vector<std::string> wrapped(Gfx& g, const std::string& t, float size, float width) {
    std::vector<std::string> r{""};
    for (size_t at = 0; at < t.size();) {
        const size_t end = std::min(t.find(' ', at), t.size());
        const std::string word = t.substr(at, end - at), with = r.back().empty() ? word : r.back() + " " + word;
        if (!r.back().empty() && g.text_width(with, size) > width) r.push_back(word); else r.back() = with;
        at = end + 1;
    }
    return r;
}

// Someone throws a ball, on an empty screen and in front of a house: no game and no artwork that exists
void drawing(Gfx& g, SDL_FRect b, bool art) {
    const float k = b.h / 100;
    const auto at = [&](float x, float y) { return SDL_FPoint{b.x + b.w / 2 + x * k, b.y + y * k}; };
    const auto line = [&](float x0, float y0, float x1, float y1) { const auto p = at(x0, y0), q = at(x1, y1); g.line(p.x, p.y, q.x, q.y, 6 * k, {33, 37, 31}); };
    const auto ball = [&](float x, float y, float r, Color c) { const auto p = at(x, y); g.round({p.x - r * k, p.y - r * k, 2 * r * k, 2 * r * k}, r * k, c); };
    g.fill(b, art ? Color{190, 206, 200} : Color{216, 221, 206});
    if (art) {
        for (const float x : {-46.f, -36.f, -26.f}) ball(x, x == -36 ? 15 : 19, x == -36 ? 9 : 7, {226, 233, 226});
        g.fill({b.x, b.y + 76 * k, b.w, b.h - 76 * k}, {122, 153, 94});
        const auto h = at(30, 44);
        g.fill({h.x, h.y, 34 * k, 34 * k}, {196, 124, 88});
        const int n = std::max(1, int(20 * k));
        for (int i = 0; i < n; i++) { const float t = (float(i) + 1) / float(n); g.fill({h.x + 17 * k - 23 * k * t, h.y - 20 * k + float(i), 46 * k * t, 1.5f}, {140, 66, 56}); }
        g.fill({h.x + 13 * k, h.y + 14 * k, 9 * k, 20 * k}, {110, 62, 46});
    }
    ball(-22, 34, 9, {33, 37, 31});
    line(-22, 40, -22, 62);
    line(-22, 48, -5, 40);
    line(-22, 48, -34, 56);
    line(-22, 62, -31, 79);
    line(-22, 62, -13, 79);
    for (const SDL_FPoint p : {SDL_FPoint{-22, 48}, {-5, 40}, {-34, 56}, {-22, 62}, {-31, 79}, {-13, 79}}) ball(p.x, p.y, 3, {33, 37, 31});
    ball(6, 27, 5, {33, 37, 31});
    const float size = 19 * k;
    g.text("5", b.x + b.w - g.text_width("5", size, Weight::SemiBold) - 6 * k, b.y + 5 * k, size, {33, 37, 31}, Weight::SemiBold);
}

void apps(Gfx& g, SDL_FRect b) { // a page of some other app
    g.fill(b, {70, 108, 148});
    static constexpr Color c[] = {{238, 199, 88}, {236, 238, 234}, {122, 200, 140}, {224, 112, 102}};
    const float d = std::min(b.w / 6.2f, b.h / 4.6f);
    for (int y = 0; y < 3; y++) for (int x = 0; x < 4; x++) g.round({b.x + b.w / 2 + (float(x) - 1.5f) * d * 1.45f - d / 2, b.y + b.h / 2 + (float(y) - 1) * d * 1.45f - d / 2, d, d}, d * .22f, c[(x * 3 + y * 2 + x / 2) % 4]);
}

void folder(Gfx& g, SDL_FRect b, float line) {
    const float r = b.h * .09f;
    g.round({b.x, b.y, b.w * .45f, b.h * .4f}, r, theme.ink);
    g.outline({b.x, b.y + b.h * .15f, b.w, b.h * .85f}, r, line, theme.ink, theme.back);
}
} // namespace

LibraryScreen::LibraryScreen(App& a) : a_(a) {}
LibraryScreen::~LibraryScreen() = default;

struct LibraryScreen::Text { std::string title; std::vector<std::string> above, below; std::string main, small; bool skip = false; };

// --- which page --------------------------------------------------------------------

bool LibraryScreen::with_art() const { return std::any_of(a_.games.begin(), a_.games.end(), [](const Entry& e) { return !e.art.empty(); }); }

std::vector<App::Tour> LibraryScreen::tour_pages() const {
    std::vector<App::Tour> p;
    if (with_art()) p.push_back(App::Tour::Look); // without any there is just one way
    if (a_.dual()) p.push_back(App::Tour::Below);
    p.push_back(App::Tour::Menu);
    return p;
}

// The page to show now; None while the library itself is there. What cannot be shown is passed.
App::Tour LibraryScreen::touring() const {
    if (a_.games.empty() || !a_.asks.empty()) return App::Tour::None;
    auto p = tour_again_ != App::Tour::None ? tour_again_ : a_.tour;
    if (p == App::Tour::None) return p;
    const auto all = tour_pages();
    if (p == App::Tour::Art && !a_.importing && std::all_of(a_.games.begin(), a_.games.end(), [](const Entry& e) { return !e.art.empty(); })) p = App::Tour::Look;
    if (p == App::Tour::Art) return p;
    while (std::find(all.begin(), all.end(), p) == all.end()) p = App::Tour(int(p) + 1);
    return p;
}

void LibraryScreen::tour_go(App::Tour p) {
    if (tour_again_ != App::Tour::None) tour_again_ = p; else a_.tour = p;
    if (p == App::Tour::None) { model_ = nullptr; shots_.clear(); shots_for_.clear(); rested(); }
    tour_at_ = -1;
    a_.clicked = false;
    a_.message.clear();
    a_.second_dirty = true;
    a_.save_settings();
    a_.redraw();
}

void LibraryScreen::tour_step(int by) {
    const auto now = touring();
    const auto all = tour_pages();
    const auto i = std::find(all.begin(), all.end(), now);
    if (now == App::Tour::Art) { if (by > 0) tour_go(all[0]); return; }
    if (by > 0) { tour_go(i + 1 == all.end() ? App::Tour::None : *(i + 1)); return; }
    if (i != all.begin()) tour_go(*(i - 1));
}

bool LibraryScreen::tour_back() const { const auto now = touring(); return now > App::Tour::Art && now != tour_pages()[0]; }

// --- its pictures ------------------------------------------------------------------

int LibraryScreen::tour_choices() const { return touring() == App::Tour::Look ? 3 : touring() == App::Tour::Below ? int(tour_below().size()) : 0; }
std::vector<App::Below> LibraryScreen::tour_below() const {
    std::vector<B> r{B::Buttons, B::Black, B::Apps};
    if (with_art() && !a_.usual[0].device) r.insert(r.begin() + 1, B::Device);
    return r;
}
bool LibraryScreen::by_touch() const { return a_.handheld() && !a_.dual() && a_.fingers(); }

int LibraryScreen::tour_now() const { // which one is the standard
    const auto& l = a_.usual[a_.dual() ? 0 : 2];
    if (touring() == App::Tour::Below) { const auto all = tour_below(); return int(std::find(all.begin(), all.end(), App::below(0, a_.usual[0])) - all.begin()); }
    if (l.device) return 2;
    return by_touch() ? a_.touch_look == App::TouchLook::Plain : l.around;
}

void LibraryScreen::tour_choose(int i) {
    if (touring() == App::Tour::Below) {
        const auto keep = a_.usual[1]; // games with two screens have their lower one there, whatever this says
        a_.set_usual(0, App::with_below(0, a_.usual[0], tour_below()[size_t(i)]));
        a_.usual[1] = keep;
    } else {
        for (int k : {0, 2}) {
            auto l = a_.usual[k];
            l.device = i == 2;
            if (!by_touch()) l.around = i == 1;
            a_.set_usual(k, l);
        }
        if (by_touch() && i < 2) a_.touch_look = i ? App::TouchLook::Plain : App::TouchLook::Unit;
    }
}

// Makes one of them after the other. True: something new to draw.
bool LibraryScreen::tour_tick() {
    const auto page = touring();
    if (page == App::Tour::None || page == App::Tour::Art) return false;
    if (a_.page_in < 0) return false; // behind the start screen
    std::string key = std::to_string(int(page)) + std::to_string(int(a_.w)) + "x" + std::to_string(int(a_.h)) + std::to_string(theme.back.r) + std::to_string(a_.dual()) + std::to_string(by_touch()) + std::to_string(with_art()) + std::to_string(int(a_.second.w));
    if (page != App::Tour::Look) key += std::to_string(a_.usual[0].device) + std::to_string(a_.usual[0].around) + std::to_string(int(a_.touch_look)) + (page == App::Tour::Menu ? std::to_string(int(a_.usual[0].beside)) + std::to_string(a_.usual[2].device) + std::to_string(a_.usual[2].around) : "");
    if (key != shots_for_) { shots_for_ = key; shots_.clear(); shots_.resize(size_t(std::max(1, tour_choices()))); shot_time_ = SDL_GetTicks(); }
    const auto next = std::find_if(shots_.begin(), shots_.end(), [](const Shot& s) { return !s.done; });
    if (next == shots_.end()) return false;
    const int i = int(next - shots_.begin());
    a_.redraw(); // go on
    const auto below = page == App::Tour::Below ? tour_below()[size_t(i)] : B::Buttons;
    if (page == App::Tour::Below && (below == B::Black || below == B::Apps)) { next->done = true; return true; }
    if (!model_) { // a game with one screen in the usual shape, if there is one
        const Entry* best = nullptr;
        int most = -1;
        for (auto& e : a_.games) {
            const std::string id = e.info->id;
            const bool usual = id == "gnw_octopus" || id == "gnw_fire" || id == "gnw_chef" || id == "gnw_pchute" || id == "gnw_popeye" || id == "gnw_tbridge";
            const int n = 4 * !e.art.empty() + 2 * (e.info->screen_count == 1) + usual;
            if (e.error.empty() && n > most) most = n, best = &e;
        }
        if (!best) { for (auto& s : shots_) s.done = true; return true; }
        PlayScreen::forget(a_);
        model_ = std::make_unique<PlayScreen>(a_, *best, true);
    }
    // As it would be with that choice
    App::Layout usual[4];
    std::copy(a_.usual, a_.usual + 4, usual);
    const auto look = a_.touch_look;
    const auto layouts = a_.layouts;
    a_.layouts.clear();
    if (page != App::Tour::Menu) tour_choose(i);
    const int display = !a_.dual() ? 0 : page == App::Tour::Below ? 1 - a_.swapped(0) : page == App::Tour::Menu ? model_->menu_display_now() : int(a_.swapped(0));
    const int is = model_->pose();
    if (is > 0) next->t = model_->picture(display, page == App::Tour::Menu || a_.handheld(), next->w, next->h, next->menu);
    std::copy(usual, usual + 4, a_.usual);
    a_.touch_look = look;
    a_.layouts = layouts;
    if (is == 0 && SDL_GetTicks() - shot_time_ < 20000) return false;
    shot_time_ = SDL_GetTicks();
    next->done = true;
    return true;
}

// --- the pages ---------------------------------------------------------------------

// All of them have the same order: the title, what it is about, something to look at, a big button and a small one.
void LibraryScreen::tour_page(const Text& p, const std::function<void(SDL_FRect)>& body, float most) {
    auto& g = *a_.g;
    const float s = a_.s, edge = std::min(20 * s, a_.w * .05f), width = std::min(a_.w - 2 * edge, 860 * s), cx = a_.w / 2;
    const bool low = a_.h < 460 * s; // held sideways
    const auto centre = [&](const std::string& t, float y, float size, Color c, Weight w, float free) { size *= std::min(1.f, free / g.text_width(t, size, w)); g.text(t, cx - g.text_width(t, size, w) / 2, y, size, c, w); };
    const float title = (low ? 26 : 34) * s, text = (low ? 15 : 18) * s, line = text * 1.35f, big = (low ? 42 : 50) * s, small = p.small.empty() ? 0 : 44 * s;
    std::vector<std::string> above, below;
    const float words = std::min(width, 620 * s);
    for (auto& t : p.above) for (auto& l : wrapped(g, t, text, low ? width : words)) above.push_back(l);
    for (auto& t : p.below) for (auto& l : wrapped(g, t, text, low ? width : words)) below.push_back(l);
    const auto all = tour_pages();
    const auto on = std::find(all.begin(), all.end(), touring());
    const bool dots = on != all.end() && all.size() > 1;
    const bool beside = low && small > 0; // the two buttons next to each other
    const float foot = big + (beside ? 0 : small) + (dots ? 22 * s : 0) + (low ? 8 : 16) * s, gap = (low ? 6 : 14) * s;
    const float head = low ? edge * .5f : std::max(edge, p.skip ? 48 * s : touring() == App::Tour::None ? 62 * s : edge); // below "Skip", or below the two buttons of the empty library
    const float fixed = head + title * 1.25f + float(above.size()) * line + gap * 2 + float(below.size()) * line + (below.empty() ? 0 : gap) + foot;
    const float room = std::max(0.f, a_.h - fixed), high = std::min(room, most);
    float y = head + (room - high) * .3f;
    centre(p.title, y, title, theme.ink, Weight::SemiBold, low && p.skip ? a_.w - 2 * (edge + 64 * s) : width);
    y += title * 1.25f;
    for (auto& l : above) { centre(l, y, text, theme.soft, Weight::Medium, width); y += line; }
    y += gap;
    if (body && high > 24 * s) body({cx - width / 2, y, width, high});
    y += high + gap;
    for (auto& l : below) { centre(l, y, text, theme.soft, Weight::Medium, width); y += line; }
    y = a_.h - foot;
    const float bw = std::min(width, 340 * s);
    if (!p.main.empty()) {
        const float w = beside ? std::min(bw, width * .55f) : bw, x = beside ? cx - (w + std::min(200 * s, width * .4f)) / 2 : cx - w / 2;
        tour_item({x, y, w, big}, p.main, 1, [&](SDL_FRect b, bool hot) {
            g.round(b, 9 * s, hot ? Color{uint8_t(theme.ink.r + (theme.back.r - theme.ink.r) / 6), uint8_t(theme.ink.g + (theme.back.g - theme.ink.g) / 6), uint8_t(theme.ink.b + (theme.back.b - theme.ink.b) / 6)} : theme.ink);
            float size = 18 * s;
            size *= std::min(1.f, (b.w - 20 * s) / g.text_width(p.main, size, Weight::SemiBold));
            g.text(p.main, b.x + (b.w - g.text_width(p.main, size, Weight::SemiBold)) / 2, b.y + (b.h - size) / 2, size, theme.back, Weight::SemiBold);
        });
        if (beside) tour_word({x + w + 8 * s, y, std::min(200 * s, width * .4f) - 8 * s, big}, p.small, 2);
        else if (small > 0) tour_word({cx - 110 * s, y + big + 2 * s, 220 * s, small - 2 * s}, p.small, 2);
    } else if (!a_.message.empty()) centre(a_.message, y + big * .3f, 18 * s, theme.ink, Weight::SemiBold, width);
    if (dots) for (size_t i = 0; i < all.size(); i++) {
        const float r = 4 * s;
        g.round({cx + (float(i) - float(all.size() - 1) / 2) * 16 * s - r, y + big + (beside ? 0 : small) + 12 * s - r, 2 * r, 2 * r}, r, all.begin() + std::ptrdiff_t(i) == on ? theme.ink : Color{theme.soft.r, theme.soft.g, theme.soft.b, 90});
    }
    if (p.skip) tour_word({a_.w - edge * .5f - 68 * s, low ? 2 * s : 6 * s, 68 * s, 44 * s}, "Skip", 3);
}

// Something to press: with a finger, the mouse, or the keys and a controller
void LibraryScreen::tour_item(SDL_FRect b, const std::string& name, int id, const std::function<void(SDL_FRect, bool)>& draw) {
    const bool hot = a_.hover(b) && !a_.panel;
    const int n = int(tour_items_.size());
    tour_items_.push_back({b, id, name});
    if (tour_keys_ && (tour_at_ == n || (tour_at_ < 0 && id == 1))) {
        const float o = 6 * a_.s;
        a_.g->outline({b.x - o, b.y - o, b.w + 2 * o, b.h + 2 * o}, 13 * a_.s, 2.5f * a_.s, theme.ink, theme.back);
    }
    draw(b, hot);
    if (hot && a_.clicked) { a_.clicked = false; tour_did_ = id; }
}

void LibraryScreen::tour_word(SDL_FRect b, const std::string& t, int id) {
    tour_item(b, t, id, [&](SDL_FRect at, bool hot) {
        float size = 17 * a_.s;
        size *= std::min(1.f, (at.w - 8 * a_.s) / a_.g->text_width(t, size, Weight::SemiBold));
        a_.g->text(t, at.x + (at.w - a_.g->text_width(t, size, Weight::SemiBold)) / 2, at.y + (at.h - size) / 2, size, hot ? theme.soft : theme.ink, Weight::SemiBold);
    });
}

// Pictures with a name each, in as many columns as make them largest. shape: width by height. now: the one that is chosen; -1: nothing to choose.
void LibraryScreen::tour_cards(SDL_FRect a, float shape, const std::vector<std::string>& names, int now, const std::function<void(int, SDL_FRect)>& draw) {
    auto& g = *a_.g;
    const float s = a_.s, gap = 12 * s, pad = now < 0 ? 0 : 9 * s, name = 17 * s;
    const int n = int(names.size());
    float best = 0;
    int cols = 1;
    const auto size_with = [&](int c) { const int rows = (n + c - 1) / c; return std::max(0.f, std::min((a.w - gap * float(c - 1)) / float(c) - 2 * pad, ((a.h - gap * float(rows - 1)) / float(rows) - 2 * pad - name * 1.5f) * shape)); };
    for (int c = 1; c <= n; c++) if (const float w = size_with(c); w > best * 1.02f) best = w, cols = c;
    const int rows = (n + cols - 1) / cols;
    const float most = (a.w - gap * float(cols - 1)) / float(cols), w = std::floor(best), h = std::floor(w / shape);
    const float cw = std::min(most, std::max(w + 2 * pad, 104 * s)), ch = h + 2 * pad + name * 1.5f;
    const float x0 = a.x + (a.w - cw * float(cols) - gap * float(cols - 1)) / 2, y0 = a.y + (a.h - ch * float(rows) - gap * float(rows - 1)) / 2;
    for (int i = 0; i < n; i++) {
        const float in = i / cols == rows - 1 ? float(rows * cols - n) * (cw + gap) / 2 : 0; // the last row in the middle too
        const SDL_FRect b{std::round(x0 + in + float(i % cols) * (cw + gap)), y0 + float(i / cols) * (ch + gap), cw, ch}, at{std::round(b.x + (cw - w) / 2), std::round(b.y + pad), w, h};
        const auto card = [&](SDL_FRect, bool hot) {
            if (now >= 0) g.outline(b, 9 * s, (i == now ? 3 : 1.2f) * s, i == now ? theme.ink : Color{theme.soft.r, theme.soft.g, theme.soft.b, 130}, i == now || hot ? theme.raised : theme.back);
            draw(i, at);
            const float size = name * std::min(1.f, (cw - 8 * s) / g.text_width(names[size_t(i)], name, Weight::SemiBold));
            g.text(names[size_t(i)], b.x + (cw - g.text_width(names[size_t(i)], size, Weight::SemiBold)) / 2, at.y + h + name * .5f + (name - size) / 2, size, theme.ink, Weight::SemiBold);
            if (i != now) return;
            const float r = 11 * s;
            const SDL_FPoint c{b.x + cw - r * .75f, b.y + r * .75f};
            g.round({c.x - r, c.y - r, 2 * r, 2 * r}, r, theme.ink);
            g.line(c.x - r * .42f, c.y, c.x - r * .08f, c.y + r * .36f, 2.4f * s, theme.back);
            g.line(c.x - r * .08f, c.y + r * .36f, c.x + r * .46f, c.y - r * .32f, 2.4f * s, theme.back);
        };
        if (now < 0) card(b, false); else tour_item(b, names[size_t(i)], 10 + i, card);
    }
}

void LibraryScreen::shot(int i, SDL_FRect b) {
    if (size_t(i) >= shots_.size() || !shots_[size_t(i)].t) { a_.g->fill(b, theme.raised); return; }
    SDL_RenderTexture(a_.g->sdl(), shots_[size_t(i)].t.get(), nullptr, &b);
}

void LibraryScreen::welcome() {
    Text p;
    p.title = "Add your games";
    p.above = {"Choose the folder with your MAME game files. They have names like gnw_ball.zip."};
    p.main = "Choose folder";
    if (!a_.folders.empty()) p.above.insert(p.above.begin(), a_.scanning ? "Looking for games..." : "No games were found in the folder you chose. Please choose another one.");
    if (!a_.message.empty()) p.below = {a_.message};
    p.below.push_back("Your files are never changed. Folders inside it are searched too.");
#ifdef GW_IOS
    p.below.push_back("Or put them into the Beep & Watch folder in the Files app.");
#endif
#ifndef GW_MOBILE
    p.below.push_back("You can also drop a folder onto this window.");
#endif
    tour_items_.clear();
    tour_did_ = 0;
    tour_page(p, [&](SDL_FRect b) { const float h = std::min(b.h * .8f, 96 * a_.s), w = h * 1.25f; folder(*a_.g, {b.x + (b.w - w) / 2, b.y + (b.h - h) / 2, w, h}, 3 * a_.s); }, 170 * a_.s);
    head_buttons(a_.w - 20 * a_.s, a_.h < 460 * a_.s ? 8 * a_.s : 20 * a_.s);
    if (tour_did_ == 1) open_folder_dialog(a_);
}

void LibraryScreen::tour_frame() {
    auto& g = *a_.g;
    const auto page = touring();
    const float s = a_.s;
    if (page != tour_was_) { tour_was_ = page; tour_at_ = -1; }
    tour_items_.clear();
    if (tour_did_ < 0) tour_did_ = 0;
    const int by_key = std::exchange(tour_did_, 0);
    Text p;
    const float shape = a_.w / std::max(1.f, a_.h), lower = a_.dual() ? float(a_.second.w) / float(std::max(1, a_.second.h)) : 1;
    if (page == App::Tour::Art) {
        size_t have = 0;
        for (auto& e : a_.games) have += !e.art.empty();
        const auto count = [](size_t n) { return std::to_string(n) + (n == 1 ? " game" : " games"); };
        p.title = "Add the artwork";
        p.above = {count(a_.games.size()) + " found. " + (a_.games.size() == 1 ? "It plays" : "They play") + " without artwork, but nowhere near as well: no scenery, no device, and no buttons made from it."};
        if (have) p.above.push_back("Artwork found for " + std::to_string(have) + " of " + count(a_.games.size()) + ".");
        if (!a_.importing) { p.main = tour_added_ && have ? "Continue" : "Choose artwork (recommended)"; p.small = tour_added_ && have ? "Choose more artwork" : have ? "Continue" : "Continue without"; if (!a_.message.empty()) p.below = {a_.message}; }
        tour_page(p, [&](SDL_FRect b) { tour_cards(b, 1.7f, {"Without artwork", "With artwork"}, -1, [&](int i, SDL_FRect at) { drawing(g, at, i == 1); }); }, 430 * s);
        if (a_.importing) tour_added_ = true;
        const int did = tour_did_ ? tour_did_ : by_key;
        tour_did_ = 0;
        const bool more = p.small == "Choose more artwork";
        if (did == 1) { if (more) tour_step(1); else a_.art_panel(nullptr); }
        if (did == 2) { if (more) a_.art_panel(nullptr); else tour_step(1); }
        return;
    }
    p.skip = true;
    p.main = page == tour_pages().back() ? tour_again_ != App::Tour::None ? "Done" : "Start playing" : "Next";
    if (page == App::Tour::Look) {
        const bool touch = by_touch();
        p.title = touch ? "How do you want to play?" : "How should it look?";
        p.above = {"You can change it for each game."};
        if (touch) p.below = {"A controller works too: just connect it."};
        const std::vector<std::string> names = touch ? std::vector<std::string>{"Like the device", "Plain", "Whole device"} : std::vector<std::string>{"Game only", "Game with device", "Whole device"};
        tour_page(p, [&](SDL_FRect b) { tour_cards(b, shape, names, tour_now(), [&](int i, SDL_FRect at) { shot(i, at); }); }, 620 * s);
    } else if (page == App::Tour::Below) {
        const auto all = tour_below();
        std::vector<std::string> names;
        for (auto b : all) names.push_back(b == B::Buttons ? "Touch buttons" : b == B::Device ? "Whole device" : b == B::Black ? "Black" : "Other apps");
        p.title = a_.swapped(0) ? "Top screen" : "Bottom screen";
        p.above = {"What should it show?"};
        p.below = {"Games with two screens have their lower screen there."};
        tour_page(p, [&](SDL_FRect b) { tour_cards(b, lower, names, tour_now(), [&](int i, SDL_FRect at) { if (all[size_t(i)] == B::Black) g.fill(at, {0, 0, 0}); else if (all[size_t(i)] == B::Apps) apps(g, at); else shot(i, at); }); }, 560 * s);
    } else {
        const int on = model_ && a_.dual() ? model_->menu_display_now() : 0;
        const auto pad = a_.pad() ? a_.pad() : SDL_GetGamepadFromID(a_.helper_pad());
        p.title = "The menu";
        if (a_.handheld()) p.above = {a_.dual() ? std::string("This button on the ") + (on ? "bottom" : "top") + " screen opens it during a game." : "This button opens it during a game."};
        else p.above = {"The Esc key opens it during a game. So does this button, which is there when you move the mouse."};
        if (pad) {
            const auto b = a_.controls.usual(kPad, kSlotMenu);
            if (!b.empty()) p.above.push_back("On the controller: " + source_name(kPad, b[0], pad) + ".");
        }
        p.below = {"Everything can be changed there later."};
        tour_page(p, [&](SDL_FRect b) {
            const float form = on ? lower : shape, w = std::min(b.w * .96f, (b.h - 8 * s) * form), h = w / form;
            const SDL_FRect at{std::round(b.x + (b.w - w) / 2), std::round(b.y + (b.h - h) / 2), std::round(w), std::round(h)};
            g.round({at.x - 4 * s, at.y - 4 * s, at.w + 8 * s, at.h + 8 * s}, 7 * s, theme.ink);
            shot(0, at);
            if (shots_.empty() || !shots_[0].t || shots_[0].menu.w <= 0) return;
            const auto& m = shots_[0].menu;
            const float r = std::max(std::max(m.w, m.h) * w * .62f, 17 * s), x = at.x + (m.x + m.w / 2) * w, y = at.y + (m.y + m.h / 2) * h, t = 3.2f * s;
            for (int i = 0; i < 64; i++) { const float q = float(i) * 6.2832f / 64, z = float(i + 1) * 6.2832f / 64; g.line(x + r * std::cos(q), y + r * std::sin(q), x + r * std::cos(z), y + r * std::sin(z), t, {204, 52, 44}); }
        }, 560 * s);
    }
    const int did = tour_did_ ? tour_did_ : by_key;
    tour_did_ = 0;
    if (did == 1) tour_step(1);
    else if (did == 3) tour_go(App::Tour::None);
    else if (did >= 10 && did - 10 < tour_choices()) { tour_choose(did - 10); a_.save_settings(); a_.second_dirty = true; a_.redraw(); }
}

void LibraryScreen::tour_event(const SDL_Event& e) {
    int k = -1;
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) k = menu_button(e.gbutton.button, e.gbutton.which);
    else if (e.type == SDL_EVENT_KEY_DOWN) switch (e.key.scancode) {
    case SDL_SCANCODE_UP: k = SDL_GAMEPAD_BUTTON_DPAD_UP; break;
    case SDL_SCANCODE_DOWN: k = SDL_GAMEPAD_BUTTON_DPAD_DOWN; break;
    case SDL_SCANCODE_LEFT: k = SDL_GAMEPAD_BUTTON_DPAD_LEFT; break;
    case SDL_SCANCODE_RIGHT: k = SDL_GAMEPAD_BUTTON_DPAD_RIGHT; break;
    case SDL_SCANCODE_TAB: tour_keys_ = true; if (!tour_items_.empty()) tour_at_ = (tour_at_ + 1) % int(tour_items_.size()); a_.redraw(); return;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: if (!e.key.repeat) k = SDL_GAMEPAD_BUTTON_SOUTH; break;
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: case SDL_SCANCODE_BACKSPACE: if (!e.key.repeat) k = SDL_GAMEPAD_BUTTON_EAST; break;
    default: break;
    }
    else if (e.type == SDL_EVENT_FINGER_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) { tour_keys_ = false; a_.redraw(); return; }
    if (k < 0 || a_.importing || tour_items_.empty()) return;
    a_.redraw();
    if (k == SDL_GAMEPAD_BUTTON_EAST) { if (tour_back()) tour_step(-1); return; }
    const int n = int(tour_items_.size());
    int at = tour_at_;
    if (at < 0 || at >= n) for (int i = 0; i < n; i++) if (tour_items_[size_t(i)].id == 1) at = i;
    if (at < 0) at = 0;
    const bool shown = std::exchange(tour_keys_, true);
    if (k == SDL_GAMEPAD_BUTTON_SOUTH || k == SDL_GAMEPAD_BUTTON_START) { tour_did_ = tour_items_[size_t(k == SDL_GAMEPAD_BUTTON_START ? 0 : at)].id; if (k == SDL_GAMEPAD_BUTTON_START) tour_did_ = 1; return; }
    const int dx = k == SDL_GAMEPAD_BUTTON_DPAD_LEFT ? -1 : k == SDL_GAMEPAD_BUTTON_DPAD_RIGHT, dy = k == SDL_GAMEPAD_BUTTON_DPAD_UP ? -1 : k == SDL_GAMEPAD_BUTTON_DPAD_DOWN;
    if (!dx && !dy) return;
    (void)shown;
    const auto mid = [&](int i) { const auto& b = tour_items_[size_t(i)].box; return SDL_FPoint{b.x + b.w / 2, b.y + b.h / 2}; };
    float best = 1e9f;
    int to = at;
    for (int i = 0; i < n; i++) {
        const float along = (mid(i).x - mid(at).x) * float(dx) + (mid(i).y - mid(at).y) * float(dy), across = std::fabs((mid(i).x - mid(at).x) * float(dy)) + std::fabs((mid(i).y - mid(at).y) * float(dx));
        if (i != at && along > 4 * a_.s && along + across * 1.6f < best) best = along + across * 1.6f, to = i;
    }
    if (dy < 0 && tour_items_[size_t(at)].id < 10 && tour_now() >= 0) for (int i = 0; i < n; i++) if (tour_items_[size_t(i)].id == 10 + tour_now()) to = i; // up from the buttons: to the one that is chosen
    tour_at_ = to;
}

// For tests: what can be pressed, and what is cut off or too close
std::string LibraryScreen::tour_test() const {
    std::string r = "tour page " + std::to_string(int(touring())) + " of " + std::to_string(tour_pages().size()) + ", chosen " + std::to_string(tour_choices() ? tour_now() : -1);
    for (auto& i : tour_items_) {
        char t[120];
        std::snprintf(t, sizeof t, "; %s %.0f %.0f %.0f %.0f", i.name.c_str(), double(i.box.x), double(i.box.y), double(i.box.w), double(i.box.h));
        r += t;
        if (i.box.x < 0 || i.box.y < 0 || i.box.x + i.box.w > a_.w || i.box.y + i.box.h > a_.h) r += " CUT";
        if (i.box.h < 40 * a_.s) r += " LOW";
        for (auto& o : tour_items_) if (&o < &i && SDL_HasRectIntersectionFloat(&o.box, &i.box)) r += " ON " + o.name;
    }
    for (auto& s : shots_) r += s.t ? " +" : s.done ? " -" : " ?";
    return r;
}

} // namespace ui
