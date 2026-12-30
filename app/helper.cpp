#include "app.h"
#include "helper.h"
#include <algorithm>
#include <cmath>

namespace ui {

using gw::Action;

static constexpr int kDpad[] = {SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
static constexpr int kStickL[] = {axis_source(SDL_GAMEPAD_AXIS_LEFTY, false), axis_source(SDL_GAMEPAD_AXIS_LEFTY, true), axis_source(SDL_GAMEPAD_AXIS_LEFTX, false), axis_source(SDL_GAMEPAD_AXIS_LEFTX, true)};
static constexpr int kStickR[] = {axis_source(SDL_GAMEPAD_AXIS_RIGHTY, false), axis_source(SDL_GAMEPAD_AXIS_RIGHTY, true), axis_source(SDL_GAMEPAD_AXIS_RIGHTX, false), axis_source(SDL_GAMEPAD_AXIS_RIGHTX, true)};
static constexpr int kTrigL = axis_source(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true), kTrigR = axis_source(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true);

// blue, orange, red, teal, green, violet, brown, pink: the first four also differ in brightness, for those who see colours differently
static constexpr Color kColours[] = {{38, 88, 186}, {214, 116, 16}, {178, 26, 50}, {24, 146, 136}, {62, 128, 52}, {126, 76, 170}, {128, 94, 62}, {184, 62, 128}};

// The same action has the same colour in every game.
static int colour_of(int slot) {
    switch (Action(slot % 100)) {
    case Action::Up: case Action::Left: case Action::LUp: case Action::LLeft: return 0;
    case Action::Right: case Action::RUp: case Action::RRight: return 1;
    case Action::Button1: case Action::RDown: case Action::RLeft: return 2;
    case Action::Down: case Action::LDown: case Action::LRight: return 3;
    case Action::GameA: return 4;
    case Action::GameB: return 5;
    case Action::Time: return 6;
    default: return 7;
    }
}

Helper helper_for(const gw::GameInfo& g, const Controls& c, SDL_Gamepad* pad, bool back_key) {
    Helper h;
    const auto bound = c.all(g, kPad);
    std::vector<int> slots, ways;
    bool more = false; // something to press besides directions
    for (int s : slots_of(g)) {
        if (s >= 200) continue; // both controllers are alike
        slots.push_back(s);
        const Action a = Action(s % 100);
        const std::string n = slot_name(g, s);
        const bool way = (a == Action::Up && n == "Up") || (a == Action::Down && n == "Down") || (a == Action::Left && n == "Left") || (a == Action::Right && n == "Right");
        if (way) ways.push_back(s);
        else if (a != Action::GameA && a != Action::GameB && a != Action::Time && a != Action::Alarm && a != Action::Acl) more = true;
    }
    const bool one = ways.size() > 2 || (ways.size() == 2 && more); // one control for one thumb; otherwise a button for each
    std::string group = ways.size() > 2 ? "Move" : "";
    if (ways.size() == 2) group = slot_name(g, ways[0]) + " / " + slot_name(g, ways[1]);
    for (int s : slots) {
        const auto b = bound.find(s >= 100 ? s % 100 : s);
        if (b == bound.end()) continue;
        const bool way = one && std::count(ways.begin(), ways.end(), s);
        for (int src : b->second) h.uses[src] = {way ? 0 : colour_of(s), slot_name(g, s), way ? group : ""};
    }
    // Different things never share a colour within a game
    std::map<std::string, int> mine;
    std::set<int> taken;
    for (const bool groups : {true, false}) for (int s : slots) for (auto& [src, u] : h.uses) { // the directions keep theirs
        const std::string n = u.group.empty() ? u.text : u.group;
        if (groups == u.group.empty() || u.text != slot_name(g, s) || mine.count(n)) continue;
        int c = u.colour;
        for (int i = 0; taken.count(c) && i < int(std::size(kColours)); i++) if (constexpr int next[] = {1, 3, 6, 7, 2, 0, 5, 4}; !taken.count(next[i])) c = next[i];
        taken.insert(mine[n] = c);
    }
    for (auto& [src, u] : h.uses) u.colour = mine[u.group.empty() ? u.text : u.group];
    for (int s : {kSlotMenu, kSlotLayout, kSlotSwap}) if (const auto b = bound.find(s); b != bound.end() && !(s == kSlotMenu && back_key)) for (int src : b->second) h.uses[src] = {-1, slot_name(g, s), ""};
    const Letters set = letters_of(pad);
    if (set == Letters::Swapped) h.faces = {SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_SOUTH};
    if (letters_known(pad)) for (int f : h.faces) h.letters[f] = source_name(kPad, f, pad);
    for (int v : {int(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER), kTrigL, int(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER), kTrigR, int(SDL_GAMEPAD_BUTTON_START), int(SDL_GAMEPAD_BUTTON_BACK), int(SDL_GAMEPAD_BUTTON_LEFT_STICK), int(SDL_GAMEPAD_BUTTON_RIGHT_STICK)}) h.names[v] = source_name(kPad, v, pad);
    return h;
}

std::string Helper::key() const {
    std::string k;
    for (auto& [s, u] : uses) k += std::to_string(s) + u.text + "/";
    for (auto& [s, l] : letters) k += l;
    for (auto& [s, n] : names) k += n;
    for (int f : faces) k += std::to_string(f);
    return k;
}

bool helper_wide(SDL_FRect a) { return a.w > a.h * 1.25f; }
float helper_text(float dpi) { return 2 / 25.4f * dpi / .583f; } // the height of a capital in this typeface

namespace {
struct P { float x, y; };
struct Label { std::string text; int colour; std::vector<P> from; std::vector<std::string> lines; float y = 0; }; // from: the button, and the way out from under the others
struct Drawing { std::vector<Label> left, right, top, bottom; };
// In units: the controller is 100 wide, its shoulders begin at 9 and it ends at 72
constexpr float kText = 5.8f, kGap = 7, kTop = 9, kEnd = 72, kFace = 5.4f, kApart = 9.2f, kArm = 11;
constexpr P kPadAt{21, 41}, kFaceAt{79, 41}, kLeftAt{37, 57}, kRightAt{63, 57};
constexpr Color kWhite{255, 255, 255};

struct Pen { // text that is remembered for a check
    Gfx& g;
    HelperCheck* check;
    float width(const std::string& t, float size) { return g.text_width(t, size, Weight::SemiBold); }
    void put(const std::string& t, float x, float middle, float size, Color c) { // the capitals around `middle`
        const float w = g.text(t, x, middle - .54f * size, size, c, Weight::SemiBold);
        if (check) check->text.push_back({t, {x, middle - .3f * size, w, .6f * size}}), check->smallest = std::min(check->smallest, size);
    }
};
}

// One control with four directions: one name if they are one thing, otherwise one for each that differs.
static void names(const Helper& h, const int* src, bool right, P at, float r, float off, std::vector<Label>& out) {
    std::vector<int> has;
    for (int i = 0; i < 4; i++) if (h.uses.count(src[i])) has.push_back(i);
    if (has.empty()) return;
    const auto use = [&](int i) -> const Helper::Use& { return h.uses.at(src[i]); };
    const bool one = std::count_if(has.begin(), has.end(), [&](int i) { return !use(i).group.empty(); }) > 1;
    const float side = right ? 1 : -1, out_x = right ? 104 : -4;
    const int order[] = {right ? 3 : 2, 0, 1, right ? 2 : 3}; // the outer one first, the inner one last
    std::vector<std::string> done;
    for (int i : order) {
        if (!h.uses.count(src[i])) continue;
        const auto& u = use(i);
        const std::string t = one && !u.group.empty() ? u.group : u.text;
        if (std::count(done.begin(), done.end(), t)) continue;
        done.push_back(t);
        std::vector<P> way;
        if (i == order[0]) way = {{at.x + side * r, at.y}, {out_x, at.y}};
        else if (i < 2) way = {{at.x + side * (right ? kFace : 4), at.y + (i ? off : -off)}, {out_x, at.y + (i ? off : -off)}};
        else way = {{at.x - side * 6.6f, at.y + 4}, {at.x - side * 6.6f, at.y + 16.5f}, {out_x, at.y + 16.5f}}; // between the others and the stick
        out.push_back({t, u.colour, way, {}});
    }
}

static Drawing labels(const Helper& h, bool app) {
    Drawing d;
    const auto shown = [&](int src) { const auto i = h.uses.find(src); return i != h.uses.end() && (app || i->second.colour >= 0) ? &i->second : nullptr; };
    for (const bool right : {false, true}) {
        auto& out = right ? d.right : d.left;
        const auto x = [&](float v) { return right ? 100 - v : v; };
        const float out_x = right ? 104 : -4;
        const auto* two = shown(right ? kTrigR : kTrigL);
        const auto* one = shown(right ? SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER : SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
        if (two) out.push_back({two->text, two->colour, {{x(9), 13}, {out_x, 13}}, {}});
        if (one && !(two && *two == *one)) out.push_back({one->text, one->colour, {{x(9), 21}, {out_x, 21}}, {}});
        const int* thumb = right ? h.faces.data() : kDpad;
        const auto& stick = right ? kStickR : kStickL;
        names(h, thumb, right, right ? kFaceAt : kPadAt, right ? kApart + kFace : kArm, right ? kApart : 8.4f, out);
        bool same = true; // does the same as the buttons next to it: the colour says so, and the name is there
        std::string t;
        int colour = -1;
        for (int i = 0; i < 4; i++) if (const auto* u = shown(stick[i])) {
            const auto* b = shown(thumb[i]);
            same &= b && *b == *u;
            const std::string& n = u->group.empty() ? u->text : u->group;
            if (t.find(n) == std::string::npos) t += (t.empty() ? "" : " / ") + n;
            colour = u->colour;
        }
        const P at = right ? kRightAt : kLeftAt;
        if (!same) out.push_back({t, colour, {{at.x + (right ? 5.f : -5.f), at.y + 5}, {x(24), at.y + 8.5f}, {out_x, at.y + 8.5f}}, {}});
        if (const auto* u = shown(right ? SDL_GAMEPAD_BUTTON_RIGHT_STICK : SDL_GAMEPAD_BUTTON_LEFT_STICK)) d.bottom.push_back({"Press: " + u->text, u->colour, {{at.x, at.y + 7.5f}, {at.x, kEnd + 3}}, {}});
        if (const auto* u = shown(right ? SDL_GAMEPAD_BUTTON_START : SDL_GAMEPAD_BUTTON_BACK)) d.top.push_back({u->text, u->colour, {{right ? 58.f : 42.f, 35.5f}, {right ? 58.f : 42.f, kTop}}, {}});
        std::stable_sort(out.begin(), out.end(), [](const Label& a, const Label& b) { return a.from.back().y < b.from.back().y; });
    }
    return d;
}

// On as few lines as fit, and those about equally long.
static std::vector<std::string> wrapped(Pen& pen, const std::string& t, float size, float width) {
    if (pen.width(t, size) <= width) return {t};
    std::vector<std::string> best{t};
    float most = pen.width(t, size);
    for (size_t at = t.find(' '); at != std::string::npos; at = t.find(' ', at + 1)) {
        const std::string a = t.substr(0, at), b = t.substr(at + 1);
        if (const float w = std::max(pen.width(a, size), pen.width(b, size)); w < most) most = w, best = {a, b};
    }
    if (most > width && best.size() == 2) { // only after the user's own changes
        std::vector<std::string> out;
        for (auto& l : best) if (l != t) for (auto& x : wrapped(pen, l, size, width)) out.push_back(x);
        return out;
    }
    return best;
}

// The width the names need in the game with the longest ones, for a text of size 1.
constexpr float kLongest = 5.5f; // longer than this: on two lines
static float side(Pen& pen) {
    static float w = 0;
    if (w == 0) for (auto* g : gw::all_games()) for (int s : slots_of(*g)) for (auto& l : wrapped(pen, slot_name(*g, s), 48, kLongest * 48)) w = std::max(w, pen.width(l, 48) / 48);
    return w;
}

static Color shade(int colour, bool down) {
    if (colour < 0) return theme.soft;
    Color c = kColours[colour];
    if (down) for (uint8_t* v : {&c.r, &c.g, &c.b}) *v = uint8_t(*v + (255 - *v) * .55f);
    return c;
}

// A letter, or one of the four shapes, around a middle
static void letter(Pen& pen, const std::string& l, float x, float y, float size, Color c, Color under) {
    auto& g = pen.g;
    const float r = size * .22f, w = size * .085f;
    const auto at = [&](float ax, float ay, float bx, float by) { g.line(x + ax * r, y + ay * r, x + bx * r, y + by * r, w, c); };
    if (l == "Cross") { at(-1, -1, 1, 1); at(-1, 1, 1, -1); }
    else if (l == "Circle") g.outline({x - r * 1.15f, y - r * 1.15f, 2.3f * r, 2.3f * r}, 1.15f * r, w, c, under);
    else if (l == "Square") g.outline({x - r, y - r, 2 * r, 2 * r}, w * .4f, w, c, under);
    else if (l == "Triangle") { at(0, -1.2f, 1.15f, .8f); at(1.15f, .8f, -1.15f, .8f); at(-1.15f, .8f, 0, -1.2f); }
    else pen.put(l, x - pen.width(l, size) / 2, y, size, c);
}

static void chevron(Gfx& g, int way, float x, float y, float r, float w, Color c) { // way: up, down, left, right
    const float dx = way == 2 ? -1.f : way == 3 ? 1.f : 0, dy = way == 0 ? -1.f : way == 1 ? 1.f : 0;
    for (float s : {-1.f, 1.f}) g.line(x + dx * r * .5f, y + dy * r * .5f, x + (-dx * .5f + dy * s) * r, y + (-dy * .5f + dx * s) * r, w, c);
}

// The controller itself
static void body(Pen& pen, const Helper& h, float X, float Y, float u, float least, const std::set<int>& down) {
    auto& g = pen.g;
    const auto box = [&](float x, float y, float w, float hh) { return SDL_FRect{X + x * u, Y + y * u, w * u, hh * u}; };
    const float thin = std::max(1.f, .45f * u), size = std::min(12.7f * u, std::max(6 * u, least));
    const auto used = [&](int src) { const auto i = h.uses.find(src); return i != h.uses.end() && i->second.colour >= 0; };
    const auto lit = [&](int src) { return down.count(src) > 0; };
    const auto fill = [&](int src) { return used(src) ? shade(h.uses.at(src).colour, lit(src)) : lit(src) ? theme.soft : theme.sunken; };
    const auto ink = [&](int src) { return lit(src) ? (used(src) ? Color{20, 22, 17} : theme.back) : used(src) ? kWhite : theme.soft; };
    const auto line = theme.soft;
    for (const bool right : {false, true}) {
        const auto x = [&](float v, float w) { return right ? 100 - v - w : v; };
        const int l2 = right ? kTrigR : kTrigL, l1 = right ? SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER : SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;
        g.outline(box(x(9, 22), kTop, 22, 9), 3 * u, thin, line, fill(l2));
        g.outline(box(x(9, 22), 17, 22, 9), 2.4f * u, thin, line, fill(l1));
        letter(pen, h.names.at(l2), X + (right ? 80 : 20) * u, Y + 13 * u, size, ink(l2), {});
        letter(pen, h.names.at(l1), X + (right ? 80 : 20) * u, Y + 21 * u, size, ink(l1), {});
    }
    g.outline(box(2, 25, 96, 47), 21 * u, thin, line, theme.raised);
    // the cross
    const float t = 4, r = kArm;
    for (int i = 0; i < 4; i++) {
        const SDL_FRect arm = i == 0 ? box(kPadAt.x - t, kPadAt.y - r, 2 * t, r) : i == 1 ? box(kPadAt.x - t, kPadAt.y, 2 * t, r) : i == 2 ? box(kPadAt.x - r, kPadAt.y - t, r, 2 * t) : box(kPadAt.x, kPadAt.y - t, r, 2 * t);
        g.outline(arm, 1.6f * u, thin, line, fill(kDpad[i]));
    }
    bool same = true;
    for (int i = 0; i < 4; i++) same &= used(kDpad[i]) && h.uses.at(kDpad[i]).colour == (used(kDpad[0]) ? h.uses.at(kDpad[0]).colour : -2);
    g.fill(box(kPadAt.x - t + .5f, kPadAt.y - t + .5f, 2 * t - 1, 2 * t - 1), same ? shade(h.uses.at(kDpad[0]).colour, false) : theme.sunken);
    for (int i = 0; i < 4; i++) chevron(g, i, X + (kPadAt.x + (i == 2 ? -8.f : i == 3 ? 8.f : 0)) * u, Y + (kPadAt.y + (i == 0 ? -8.f : i == 1 ? 8.f : 0)) * u, 1.8f * u, .8f * u, ink(kDpad[i]));
    // the sticks, coloured on the sides that do something
    for (const bool right : {false, true}) {
        const P at = right ? kRightAt : kLeftAt;
        const auto& src = right ? kStickR : kStickL;
        const int press = right ? SDL_GAMEPAD_BUTTON_RIGHT_STICK : SDL_GAMEPAD_BUTTON_LEFT_STICK;
        g.outline(box(at.x - 7.5f, at.y - 7.5f, 15, 15), 7.5f * u, thin, line, theme.sunken);
        for (int i = 0; i < 4; i++) if (used(src[i]) || lit(src[i])) chevron(g, i, X + (at.x + (i == 2 ? -5.6f : i == 3 ? 5.6f : 0)) * u, Y + (at.y + (i == 0 ? -5.6f : i == 1 ? 5.6f : 0)) * u, 2 * u, (lit(src[i]) ? 1.9f : 1.3f) * u, lit(src[i]) ? theme.ink : fill(src[i]));
        g.outline(box(at.x - 3.6f, at.y - 3.6f, 7.2f, 7.2f), 3.6f * u, thin, line, lit(press) ? theme.ink : used(press) ? fill(press) : theme.raised);
    }
    // the four on the right
    for (int i = 0; i < 4; i++) {
        const float x = kFaceAt.x + (i == 2 ? -kApart : i == 3 ? kApart : 0), y = kFaceAt.y + (i == 0 ? -kApart : i == 1 ? kApart : 0);
        const int src = h.faces[size_t(i)];
        g.outline(box(x - kFace, y - kFace, 2 * kFace, 2 * kFace), kFace * u, thin, line, fill(src));
        if (const auto l = h.letters.find(src); l != h.letters.end()) letter(pen, l->second, X + x * u, Y + y * u, size, ink(src), fill(src));
    }
    g.outline(box(38.5f, 35.5f, 7, 3.6f), 1.8f * u, thin, line, fill(SDL_GAMEPAD_BUTTON_BACK));
    g.outline(box(54.5f, 35.5f, 7, 3.6f), 1.8f * u, thin, line, fill(SDL_GAMEPAD_BUTTON_START));
    if (pen.check) pen.check->body = box(0, kTop, 100, kEnd - kTop);
}

static void beside(Pen& pen, const Helper& h, SDL_FRect a, float least, const std::set<int>& down) {
    auto& g = pen.g;
    // One size for all games: it leaves room for the longest names there are
    const float need = side(pen);
    bool app = false;
    float u = 0, size = 0;
    const auto high = [&](float v, float text, bool below) { return (kEnd - kTop + 1) * v + text * (below ? 2.1f : 1.05f) + (below ? 3 * v : 0); };
    const auto fits = [&](float v, float text, bool below) { return (100 + 2 * kGap) * v + 2 * need * text <= a.w && high(v, text, below) <= a.h; };
    for (u = a.w / 100; u > .5f; u *= .99f) if (fits(u, size = std::max(kText * u, least), true)) { app = true; break; }
    if (kText * u < least) { // little room: the app's own buttons are the first to go
        app = false;
        for (int src : {int(SDL_GAMEPAD_BUTTON_LEFT_STICK), int(SDL_GAMEPAD_BUTTON_RIGHT_STICK)}) if (const auto i = h.uses.find(src); i != h.uses.end() && i->second.colour >= 0) app = true;
        const bool below = app;
        app = false;
        for (u = a.w / 100; u > .5f; u *= .99f) if (fits(u, size = std::max(kText * u, least), below)) break;
        if (u * 100 < a.w * .3f) for (u = a.w / 100; u > .5f; u *= .99f) if (fits(u, size = kText * u, below)) break; // a very small window
    }
    Drawing d = labels(h, app);
    const bool below = !d.bottom.empty() || app;
    const float X = a.x + (a.w - 100 * u) / 2, top = a.y + (a.h - high(u, size, below)) / 2, Y = top + 1.05f * size + (1 - kTop) * u, w = std::max(1.f, .55f * u);
    body(pen, h, X, Y, u, least, down);
    const float room = (a.w - 100 * u) / 2 - kGap * u;
    const auto path = [&](const std::vector<P>& p, Color c) { for (size_t i = 1; i < p.size(); i++) g.line(X + p[i - 1].x * u, Y + p[i - 1].y * u, X + p[i].x * u, Y + p[i].y * u, w, c); };
    const auto ink = [&](const Label& n) { return n.colour < 0 ? theme.soft : theme.ink; };
    for (const bool right : {false, true}) {
        auto& out = right ? d.right : d.left;
        // Apart, and as close to where they belong as possible
        const float first = a.y, last = d.bottom.empty() ? a.y + a.h : Y + (kEnd + 3) * u;
        float text = size, all = 0;
        for (;; text *= .96f) {
            all = 0;
            for (auto& n : out) n.lines = wrapped(pen, n.text, text, std::min(room, std::max(kLongest, need) * text)), all += n.lines.size() * text * .93f;
            bool wide = false;
            for (auto& n : out) for (auto& l : n.lines) wide |= pen.width(l, text) > room + 1;
            if ((all <= last - first && !wide) || text < 5) break;
        }
        const auto tall = [&](const Label& n) { return n.lines.size() * text * .93f; };
        for (size_t i = 0; i < out.size(); i++) out[i].y = std::max(Y + out[i].from.back().y * u, i ? out[i - 1].y + (tall(out[i - 1]) + tall(out[i])) / 2 : first + tall(out[i]) / 2);
        float most = last;
        for (size_t i = out.size(); i-- > 0; most = out[i].y - tall(out[i]) / 2) out[i].y = std::min(out[i].y, most - tall(out[i]) / 2);
        for (auto& n : out) {
            auto p = n.from;
            p.push_back({right ? 100 + kGap - 1 : 1 - kGap, (n.y - Y) / u});
            path(p, shade(n.colour, false));
            for (size_t i = 0; i < n.lines.size(); i++) pen.put(n.lines[i], right ? X + (100 + kGap) * u : X - kGap * u - pen.width(n.lines[i], text), n.y + (float(i) - (n.lines.size() - 1) / 2.f) * text * .93f, text, ink(n));
        }
    }
    for (const bool low : {false, true}) for (auto& n : low ? d.bottom : d.top) {
        path(n.from, shade(n.colour, false));
        const bool right = n.from[0].x > 50;
        float text = size;
        while (text > 5 && pen.width(n.text, text) > a.w / 2 - 2 * u) text *= .96f;
        pen.put(n.text, right ? X + 52 * u : X + 48 * u - pen.width(n.text, text), low ? Y + (kEnd + 3) * u + size * .5f : top + size * .5f, text, ink(n));
    }
}

// Little width: the names in a list below the controller, each with small pictures of its buttons
static void under(Pen& pen, const Helper& h, SDL_FRect a, float least, const std::set<int>& down) {
    auto& g = pen.g;
    struct Sign { char kind; int src; int ways; }; // kind: d the cross, s a stick, f a letter, o which of the four, b a button with words; ways: bits for up, down, left, right
    struct Item { int colour; std::string text; std::vector<Sign> signs; };
    std::vector<Item> items;
    const auto item = [&](int src) -> Item* {
        const auto i = h.uses.find(src);
        if (i == h.uses.end()) return nullptr;
        const auto& u = i->second;
        const std::string& t = u.group.empty() ? u.text : u.group;
        for (auto& l : items) if (l.colour == u.colour && l.text == t) return &l;
        items.push_back({u.colour, t, {}});
        return &items.back();
    };
    const auto four = [&](char kind, const int (&src)[4]) {
        for (int i = 0; i < 4; i++) if (auto* l = item(src[i])) {
            auto s = std::find_if(l->signs.begin(), l->signs.end(), [&](const Sign& x) { return x.kind == kind && x.src == src[0]; });
            if (s == l->signs.end()) l->signs.push_back({kind, src[0], 1 << i}); else s->ways |= 1 << i;
        }
    };
    four('d', kDpad);
    four('s', kStickL);
    for (int i : {1, 3, 2, 0}) if (auto* l = item(h.faces[size_t(i)])) {
        if (h.letters.count(h.faces[size_t(i)])) l->signs.push_back({'f', h.faces[size_t(i)], 1 << i});
        else if (!l->signs.empty() && l->signs.back().kind == 'o') l->signs.back().ways |= 1 << i;
        else l->signs.push_back({'o', h.faces[size_t(i)], 1 << i});
    }
    four('s', kStickR);
    for (int s : {int(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER), kTrigL, int(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER), kTrigR, int(SDL_GAMEPAD_BUTTON_START), int(SDL_GAMEPAD_BUTTON_BACK), int(SDL_GAMEPAD_BUTTON_LEFT_STICK), int(SDL_GAMEPAD_BUTTON_RIGHT_STICK)})
        if (auto* l = item(s)) l->signs.push_back({'b', s, 0});
    // The same colour together; Game A, Game B and the app's own at the end
    std::vector<int> order;
    for (auto& l : items) if (!std::count(order.begin(), order.end(), l.colour)) order.push_back(l.colour);
    const auto place = [&](int c) { return c < 0 ? 1000 : c == 4 ? 100 : c == 5 ? 101 : int(std::find(order.begin(), order.end(), c) - order.begin()); };
    std::stable_sort(items.begin(), items.end(), [&](const Item& x, const Item& y) { return place(x.colour) < place(y.colour); });

    const float u = std::min(a.w / 100, a.h * .5f / (kEnd - kTop)), start = a.y + (kEnd - kTop + 3) * u, room = a.y + a.h - start;
    body(pen, h, a.x + (a.w - 100 * u) / 2, a.y - kTop * u, u, least, down);
    const bool roomy = a.h > a.w * 1.9f; // a phone held upright
    float size = std::max((roomy ? 8.4f : 5.6f) * u, least);
    const auto wide = [&](const Sign& s) {
        if (s.kind == 'b') return std::max(size * .92f, pen.width(h.names.at(s.src), size) + size * .36f);
        if (s.kind == 's' && s.ways != 15) { int n = 0; for (int i = 0; i < 4; i++) n += s.ways >> i & 1; return size * (.92f + .34f * n); }
        return size * .92f;
    };
    const auto rows = [&](const Item& l) { // where each row of signs begins; the first may be next to the name
        std::vector<size_t> at;
        const float gap = size * .1f, name = pen.width(l.text, size) + size * .5f;
        float all = 0;
        for (auto& s : l.signs) all += wide(s) + gap;
        const bool next = name + all - gap > a.w;
        at.push_back(next ? 1 : 0);
        float x = 0;
        for (size_t i = 0; i < l.signs.size(); i++) { const float w = wide(l.signs[i]); if (i == 0 || x + w > a.w) { at.push_back(i); x = 0; } x += w + gap; }
        return at;
    };
    for (auto& l : items) if (rows(l).size() > 2) { // too many for one line: all four letters say no more than a picture of the four
        const auto letters = [](const Sign& s) { return s.kind == 'f'; };
        if (std::count_if(l.signs.begin(), l.signs.end(), letters) < 4) continue;
        *std::find_if(l.signs.begin(), l.signs.end(), letters) = {'o', h.faces[0], 15};
        l.signs.erase(std::remove_if(l.signs.begin(), l.signs.end(), letters), l.signs.end());
    }
    float apart = .1f, line = .98f;
    const auto high = [&] { float y = 0; for (auto& l : items) y += (rows(l).size() - 1 + rows(l)[0]) * size * line + size * apart; return y; };
    if (high() > room) items.erase(std::remove_if(items.begin(), items.end(), [](const Item& l) { return l.colour < 0; }), items.end());
    if (high() > room) apart = .06f, line = .94f;
    while (high() > room && size > 5) size *= .99f;
    if (roomy && !items.empty()) apart = std::max(apart, std::min(.5f, (room - high()) / (items.size() * size)));
    float y = start;
    for (auto& l : items) {
        const auto at = rows(l);
        pen.put(l.text, a.x, y + size * .49f, size, l.colour < 0 ? theme.soft : theme.ink);
        y += at[0] * size * line;
        for (size_t r = 1; r < at.size(); r++, y += size * line) {
            const size_t end = r + 1 < at.size() ? at[r + 1] : l.signs.size();
            float all = -size * .1f;
            for (size_t i = at[r]; i < end; i++) all += wide(l.signs[i]) + size * .1f;
            float x = a.x + a.w - all;
            const float d = size * .92f, m = y + size * .49f, thin = std::max(1.f, size * .04f);
            for (size_t i = at[r]; i < end; i++) {
                const auto& s = l.signs[i];
                const bool on = std::any_of(down.begin(), down.end(), [&](int v) { return v == s.src; });
                const Color c = shade(l.colour, on), ink = l.colour < 0 ? theme.back : kWhite;
                const float mx = x + d / 2;
                if (s.kind == 'd') {
                    const float t = d * .19f;
                    for (int k = 0; k < 4; k++) {
                        const SDL_FRect arm = k == 0 ? SDL_FRect{mx - t, m - d / 2, 2 * t, d / 2} : k == 1 ? SDL_FRect{mx - t, m, 2 * t, d / 2} : k == 2 ? SDL_FRect{mx - d / 2, m - t, d / 2, 2 * t} : SDL_FRect{mx, m - t, d / 2, 2 * t};
                        g.outline(arm, thin * 1.5f, thin, theme.soft, s.ways >> k & 1 ? c : theme.sunken);
                    }
                    g.fill({mx - t + thin, m - t + thin, 2 * (t - thin), 2 * (t - thin)}, s.ways == 15 ? c : theme.sunken);
                } else if (s.kind == 's') {
                    g.outline({mx - d / 2, m - d / 2, d, d}, d / 2, thin * 2.2f, c, theme.sunken);
                    letter(pen, s.src == kStickR[0] ? "R" : "L", mx, m, size, theme.ink, {});
                    float ax = x + d + size * .17f;
                    if (s.ways != 15) for (int k : {2, 0, 1, 3}) if (s.ways >> k & 1) { chevron(g, k, ax, m, size * .2f, size * .12f, c); ax += size * .34f; }
                } else if (s.kind == 'f') {
                    const auto t = h.letters.find(s.src);
                    g.round({mx - d / 2, m - d / 2, d, d}, d / 2, c);
                    letter(pen, t->second, mx, m, size, ink, c);
                } else if (s.kind == 'o') {
                    for (int k = 0; k < 4; k++) {
                        const float q = d * .15f, px = mx + (k == 2 ? -1 : k == 3 ? 1 : 0) * d * .33f, py = m + (k == 0 ? -1 : k == 1 ? 1 : 0) * d * .33f;
                        g.outline({px - q, py - q, 2 * q, 2 * q}, q, thin, theme.soft, s.ways >> k & 1 ? c : theme.sunken);
                    }
                } else {
                    const std::string& t = h.names.at(s.src);
                    const float w = wide(s);
                    g.round({x, m - d * .44f, w, d * .88f}, d * .24f, c);
                    pen.put(t, x + (w - pen.width(t, size)) / 2, m, size, ink);
                }
                x += wide(s) + size * .1f;
            }
        }
        y += size * apart;
    }
}

void draw_helper(Gfx& g, const Helper& h, SDL_FRect a, float least, const std::set<int>& down, HelperCheck* check) {
    Pen pen{g, check};
    if (helper_wide(a)) beside(pen, h, a, least, down); else under(pen, h, a, least, down);
}

std::string helper_problems(const Helper& h, const Controls& c, const gw::GameInfo& g, const HelperCheck& k, SDL_FRect all, float least) {
    std::string bad;
    const auto name = [](const Helper::Use& u) { return u.group.empty() ? u.text : u.group; };
    // It says what the controls do, and nothing else
    size_t n = 0;
    for (auto& [slot, sources] : c.all(g, kPad)) for (int src : sources) {
        const auto u = h.uses.find(src);
        if (u == h.uses.end()) { bad += "\n    nothing at " + source_name(kPad, src); continue; }
        n++;
        bool ok = u->second.text == slot_name(g, slot);
        for (int s : slots_of(g)) ok |= s / 100 == 1 && s % 100 == slot && u->second.text == slot_name(g, s); // two players: both controllers are alike
        if (!ok) bad += "\n    " + source_name(kPad, src) + " says " + u->second.text;
    }
    if (n != h.uses.size()) bad += "\n    " + std::to_string(h.uses.size()) + " buttons named, " + std::to_string(n) + " used";
    std::string said;
    for (auto& t : k.text) said += t.what + " ";
    for (auto& [src, u] : h.uses) if (u.colour >= 0 && said.find(name(u)) == std::string::npos && said.find(u.text) == std::string::npos) bad += "\n    not there: " + name(u);
    for (auto& [src, u] : h.uses) for (auto& [other, v] : h.uses) if (src < other && name(u) == name(v) && u.colour != v.colour) bad += "\n    two colours: " + name(u);
    const auto over = [](SDL_FRect a, SDL_FRect b) { return a.x + 1 < b.x + b.w && b.x + 1 < a.x + a.w && a.y + 1 < b.y + b.h && b.y + 1 < a.y + a.h; };
    for (size_t i = 0; i < k.text.size(); i++) {
        const auto& t = k.text[i];
        if (t.box.x < all.x - .5f || t.box.y < all.y - .5f || t.box.x + t.box.w > all.x + all.w + .5f || t.box.y + t.box.h > all.y + all.h + .5f) bad += "\n    cut off: " + t.what;
        for (size_t j = i + 1; j < k.text.size(); j++) if (over(t.box, k.text[j].box)) bad += "\n    " + t.what + " over " + k.text[j].what;
        const float x = t.box.x + t.box.w / 2, y = t.box.y + t.box.h / 2;
        const bool inside = x > k.body.x && x < k.body.x + k.body.w && y > k.body.y && y < k.body.y + k.body.h;
        if (!inside && over(t.box, k.body)) bad += "\n    " + t.what + " over the controller";
        if (over(t.box, k.picture)) bad += "\n    " + t.what + " over the picture";
    }
    if (k.picture.w > 0 && (over(k.picture, k.body) || k.picture.w * k.picture.h < k.body.w * k.body.h)) bad += "\n    the picture is not the larger one";
    if (k.smallest < least * .98f) bad += "\n    smallest text " + std::to_string(int(k.smallest * 100 / least)) + "% of what it should be";
    return bad;
}

void mix_controls(Controls& c, const gw::GameInfo& g, int round) {
    static const int to[3][6] = {
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_START, kStickR[0], SDL_GAMEPAD_BUTTON_NORTH, kTrigL, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
        {SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, kTrigR},
        {kStickL[2], kStickR[3], kStickL[1], kStickR[1], SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_BACK}};
    int i = 0;
    for (int s : slots_of(g)) if (s < 200 && i < 6) c.assign(g, true, kPad, s, to[round - 1][i++]);
}

} // namespace ui
