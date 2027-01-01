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

// Calm colours, light and dark: blue, red, gold, green, violet, brown. White on them can be read.
static constexpr Color kColours[2][6] = {{{63, 106, 138}, {168, 72, 63}, {152, 111, 36}, {76, 126, 113}, {118, 92, 142}, {128, 100, 78}}, {{79, 126, 159}, {184, 87, 77}, {168, 126, 50}, {86, 140, 126}, {138, 112, 164}, {146, 118, 94}}};
constexpr int kQuiet = kGuideQuiet;
using Look = GuideLook;
static constexpr Look kLooks[2] = {{{225, 228, 217}, {180, 185, 168}, {195, 200, 184}, {138, 144, 127}, {205, 209, 195}, {107, 113, 99}}, {{44, 47, 41}, {69, 74, 64}, {59, 63, 55}, {126, 132, 117}, {55, 59, 51}, {118, 124, 109}}};
static bool dark() { return theme.back.g < 128; }
static const Look& look() { return kLooks[dark()]; }

// The same action has the same colour in every game.
static int colour_of(int slot) {
    switch (Action(slot % 100)) {
    case Action::Up: case Action::Left: case Action::LUp: case Action::LLeft: return 0;
    case Action::Right: case Action::RUp: case Action::RRight: case Action::Button1: return 1;
    case Action::Down: case Action::LDown: case Action::LRight: return 3;
    case Action::RDown: case Action::RLeft: return 2;
    case Action::GameA: case Action::GameB: case Action::Time: case Action::Alarm: case Action::Acl: return kQuiet;
    default: return 2;
    }
}

// What each source does in this game, and its colour. slots: the game's own; bound: with their sources; players: two at once, each with their own.
std::map<int, Helper::Use> guide_uses(const gw::GameInfo& g, const std::vector<int>& slots, const std::map<int, std::vector<int>>& bound, bool players) {
    std::map<int, Helper::Use> uses;
    const auto called = [&](int s) { return (players && s >= 100 && s < 300 ? "Player " + std::to_string(s / 100) + ": " : std::string()) + slot_name(g, s); };
    for (int player = 0; player < 3; player++) {
        std::vector<int> mine, ways;
        bool more = false; // something to press besides directions
        for (int s : slots) {
            if (s / 100 != player) continue;
            mine.push_back(s);
            const Action a = Action(s % 100);
            const std::string n = slot_name(g, s);
            const bool way = (a == Action::Up && n == "Up") || (a == Action::Down && n == "Down") || (a == Action::Left && n == "Left") || (a == Action::Right && n == "Right");
            if (way) ways.push_back(s);
            else if (a != Action::GameA && a != Action::GameB && a != Action::Time && a != Action::Alarm && a != Action::Acl) more = true;
        }
        const bool one = ways.size() > 2 || (ways.size() == 2 && more); // one control for one thumb; otherwise a button for each
        std::string group = ways.size() > 2 ? "Move" : "";
        if (ways.size() == 2) group = slot_name(g, ways[0]) + " / " + slot_name(g, ways[1]);
        if (players && player && !group.empty()) group = "Player " + std::to_string(player) + ": " + group;
        for (int s : mine) {
            const auto b = bound.find(s);
            if (b == bound.end()) continue;
            const bool way = one && std::count(ways.begin(), ways.end(), s);
            for (int src : b->second) uses[src] = {way ? 0 : colour_of(s), called(s), way ? group : ""};
        }
    }
    // Different things never share a colour within a game
    std::map<std::string, int> mine;
    std::set<int> taken;
    for (const bool groups : {true, false}) for (int s : slots) for (auto& [src, u] : uses) { // the directions keep theirs
        const std::string n = u.group.empty() ? u.text : u.group;
        if (groups == u.group.empty() || u.text != called(s) || mine.count(n)) continue;
        int c = u.colour;
        if (c != kQuiet) for (int i = 0; taken.count(c) && i < 6; i++) if (!taken.count(i)) c = i;
        mine[n] = c;
        if (c != kQuiet) taken.insert(c);
    }
    for (auto& [src, u] : uses) u.colour = mine[u.group.empty() ? u.text : u.group];
    return uses;
}

Helper helper_for(const gw::GameInfo& g, const Controls& c, SDL_Gamepad* pad, bool back_key) {
    Helper h;
    const auto bound = c.all(g, kPad);
    std::vector<int> slots;
    std::map<int, std::vector<int>> mine; // both controllers are alike
    for (int s : slots_of(g)) if (s < 200) { slots.push_back(s); if (const auto b = bound.find(s % 100); b != bound.end()) mine[s] = b->second; }
    h.uses = guide_uses(g, slots, mine, false);
    for (int s : {kSlotMenu, kSlotLayout, kSlotSwap}) if (const auto b = bound.find(s); b != bound.end() && !(s == kSlotMenu && back_key)) for (int src : b->second) h.uses[src] = {-1, slot_name(g, s), ""};
    for (int s : {kSlotMenu, kSlotLayout, kSlotSwap}) {
        const auto b = bound.find(s);
        if (s == kSlotMenu && back_key) h.row.push_back({"Back", slot_name(g, s), 0});
        else if (b != bound.end() && !b->second.empty()) h.row.push_back({source_name(kPad, b->second[0], pad), slot_name(g, s), b->second[0]});
    }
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
    for (auto& r : row) k += r.key + r.text;
    return k;
}

bool helper_wide(SDL_FRect a) { return a.w > a.h * 1.25f; }
float helper_text(float dpi) { return 2 / 25.4f * dpi / .583f; } // the height of a capital in this typeface

namespace {
struct P { float x, y; };
// In units: the body is 100 wide, from 20 to 73. The cross and the four buttons have the same outer size, on one level and
// equally far from the edges; everything on the left has its counterpart on the right.
constexpr float kText = 5.3f, kGap = 6, kTopEdge = 20, kEnd = 73, kLevel = 41.5f, kReach = 13.6f, kArm = 4.3f, kFace = 4.9f, kApart = 8.7f, kCrossX = 23, kFaceX = 77, kStickX = 39, kStickY = 61.5f, kStick = 7.2f, kShoulder = 6.6f, kBetween = 1.5f, kAbove = 2.8f;
constexpr Color kWhite{255, 255, 255};
constexpr float kSign = .8f; // the letters in the list
constexpr float kLetters = .75f; // the letters in the buttons, against the names beside them

struct Label { // a name and the way to it: straight out from the button, at any height between lo and hi
    std::string text;
    int colour;
    char kind; // s a shoulder button, o the outer one of four, u and d the upper and the lower one, i the inner one, k the stick
    float lo, hi, want;
    std::vector<std::string> lines;
    float y = 0;
};
struct Drawing { std::vector<Label> left, right, top; };
struct Size { // of the shoulder buttons: higher where the letters are large
    float u, letters, high, l1, l2, top;
    Size(float unit, float least) : u(unit), letters(std::min(std::max(4.2f * u, least * kLetters), 8.7f * u)), high(std::clamp(letters * .94f / u, kShoulder, 8.2f)), l1(kTopEdge - kAbove - high), l2(l1 - kBetween - high), top(l2) {}
};

struct Pen { // text that is remembered for a check
    Gfx& g;
    HelperCheck* check;
    float width(const std::string& t, float size) { return g.text_width(t, size, Weight::SemiBold); }
    void put(const std::string& t, float x, float middle, float size, Color c, bool on = false) { // the capitals around `middle`; on: on a button
        const float w = g.text(t, x, middle - .54f * size, size, c, Weight::SemiBold);
        if (!check) return;
        check->text.push_back({t, {x, middle - .3f * size, w, .6f * size}, on});
        float& least = on ? check->letters : check->smallest;
        least = std::min(least, size);
    }
    void part(const std::string& what, SDL_FRect box, float radius) { if (check) check->parts.push_back({what, box, radius}); }
};
}

// One control with four directions: one name if they are one thing, otherwise one for each that differs.
static void names(const Helper& h, const int* src, bool right, std::vector<Label>& out) {
    std::vector<int> has;
    for (int i = 0; i < 4; i++) if (h.uses.count(src[i]) && h.uses.at(src[i]).colour >= 0) has.push_back(i);
    const auto use = [&](int i) -> const Helper::Use& { return h.uses.at(src[i]); };
    const bool one = std::count_if(has.begin(), has.end(), [&](int i) { return !use(i).group.empty(); }) > 1;
    std::vector<std::string> done;
    for (int i : {right ? 3 : 2, 0, 1, right ? 2 : 3}) { // the outer one first, the inner one last
        if (!std::count(has.begin(), has.end(), i)) continue;
        const auto& u = use(i);
        const std::string t = one && !u.group.empty() ? u.group : u.text;
        if (std::count(done.begin(), done.end(), t)) continue;
        done.push_back(t);
        if (i == 0) out.push_back({t, u.colour, 'u', kLevel - kApart - 3.6f, kLevel - kApart + 1.9f, kLevel - kApart, {}});
        else if (i == 1) out.push_back({t, u.colour, 'd', kLevel + kApart - 1.9f, kLevel + kApart + 3.6f, kLevel + kApart, {}});
        else if (i == (right ? 3 : 2)) out.push_back({t, u.colour, 'o', kLevel - 3.2f, kLevel + 3.2f, kLevel, {}});
        else out.push_back({t, u.colour, 'i', 57.5f, 70.5f, 59.8f, {}});
    }
}

static Drawing labels(const Helper& h, const Size& z) {
    Drawing d;
    const auto shown = [&](int src) { const auto i = h.uses.find(src); return i != h.uses.end() && i->second.colour >= 0 ? &i->second : nullptr; };
    for (const bool right : {false, true}) {
        auto& out = right ? d.right : d.left;
        const auto* two = shown(right ? kTrigR : kTrigL);
        const auto* one = shown(right ? SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER : SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
        const float r = z.high / 2, play = r - 1;
        if (two) out.push_back({two->text, two->colour, 's', z.l2 + r - play, z.l2 + r + play, z.l2 + r, {}});
        if (one) out.push_back({one->text, one->colour, 's', z.l1 + r - play, z.l1 + r + play, z.l1 + r, {}});
        const int* thumb = right ? h.faces.data() : kDpad;
        const auto& stick = right ? kStickR : kStickL;
        names(h, thumb, right, out);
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
        if (!same) out.push_back({t, colour, 'k', 62, 70.5f, 65.5f, {}});
        if (const auto* u = shown(right ? SDL_GAMEPAD_BUTTON_START : SDL_GAMEPAD_BUTTON_BACK)) d.top.push_back({u->text, u->colour, right ? 'r' : 'l', 0, 0, 0, {}});
        std::stable_sort(out.begin(), out.end(), [](const Label& a, const Label& b) { return a.want < b.want; });
    }
    return d;
}

// From the button to the edge of the names, at height y
static std::vector<P> way(const Label& n, bool right, float y) {
    const auto x = [&](float v) { return right ? 100 - v : v; };
    const auto bow = [](float r, float d) { return std::sqrt(std::max(0.f, r * r - d * d)); };
    const float end = x(-4);
    switch (n.kind) {
    case 's': return {{x(9.4f), y}, {end, y}};
    case 'o': return {{right ? kFaceX + kApart + bow(kFace, y - kLevel) : kCrossX - kReach, y}, {end, y}};
    case 'u': return {{right ? kFaceX + bow(kFace, y - kLevel + kApart) : kCrossX - kArm, y}, {end, y}};
    case 'd': return {{right ? kFaceX + bow(kFace, y - kLevel - kApart) : kCrossX - kArm, y}, {end, y}};
    case 'i': return {{x(30), right ? kLevel + bow(kFace, 70 - kFaceX + kApart) : kLevel + kArm}, {x(30), y}, {end, y}};
    default: return {{x(kStickX - bow(kStick, y - kStickY)), y}, {end, y}};
    }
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
    Color c = colour < 0 || colour == kQuiet ? look().quiet : kColours[dark()][colour];
    if (down) for (uint8_t* v : {&c.r, &c.g, &c.b}) *v = uint8_t(*v + (255 - *v) * .6f);
    return c;
}
Color guide_colour(int colour, bool down) { return shade(colour, down); }
const GuideLook& guide_look() { return look(); }

// A letter, or one of the four shapes, around a middle
static void letter(Pen& pen, const std::string& l, float x, float y, float size, Color c, Color under) {
    auto& g = pen.g;
    const float r = size * .22f, w = size * .085f;
    const auto at = [&](float ax, float ay, float bx, float by) { g.line(x + ax * r, y + ay * r, x + bx * r, y + by * r, w, c); };
    if (l == "Cross") { at(-1, -1, 1, 1); at(-1, 1, 1, -1); }
    else if (l == "Circle") g.outline({x - r * 1.15f, y - r * 1.15f, 2.3f * r, 2.3f * r}, 1.15f * r, w, c, under);
    else if (l == "Square") g.outline({x - r, y - r, 2 * r, 2 * r}, w * .4f, w, c, under);
    else if (l == "Triangle") { at(0, -1.2f, 1.15f, .8f); at(1.15f, .8f, -1.15f, .8f); at(-1.15f, .8f, 0, -1.2f); }
    else pen.put(l, x - pen.width(l, size) / 2, y, size, c, true);
}

static void chevron(Gfx& g, int way, float x, float y, float r, float w, Color c) { // way: up, down, left, right
    const float dx = way == 2 ? -1.f : way == 3 ? 1.f : 0, dy = way == 0 ? -1.f : way == 1 ? 1.f : 0;
    for (float s : {-1.f, 1.f}) g.line(x + dx * r * .5f, y + dy * r * .5f, x + (-dx * .5f + dy * s) * r, y + (-dy * .5f + dx * s) * r, w, c);
}

// The controller itself. No dark lines: what does something has its colour, the rest is pale.
static void body(Pen& pen, const Helper& h, float X, float Y, const Size& z, const std::set<int>& down) {
    auto& g = pen.g;
    const float u = z.u, size = z.letters;
    const Look& L = look();
    const auto box = [&](float x, float y, float w, float hh) { return SDL_FRect{X + x * u, Y + y * u, w * u, hh * u}; };
    const auto lit = [&](int src) { return down.count(src) > 0; };
    const auto used = [&](int src) { return h.uses.count(src) > 0; };
    const auto fill = [&](int src) { return used(src) ? shade(h.uses.at(src).colour, lit(src)) : lit(src) ? theme.soft : L.off; };
    const auto ink = [&](int src) { return lit(src) ? (used(src) ? Color{20, 22, 17} : theme.back) : used(src) ? kWhite : L.off_ink; };
    const auto block = [&](const std::string& what, SDL_FRect b, float r, Color c) { g.round(b, r * u, c); pen.part(what, b, r * u); };
    for (const bool right : {false, true}) for (const bool upper : {true, false}) {
        const int src = upper ? right ? kTrigR : kTrigL : right ? int(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) : int(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
        const auto b = box(right ? 66 : 11, upper ? z.l2 : z.l1, 23, z.high);
        block(h.names.at(src), b, 2.6f, fill(src));
        float text = size;
        while (text > 4 && pen.width(h.names.at(src), text) > b.w - 3 * u) text *= .97f;
        letter(pen, h.names.at(src), b.x + b.w / 2, b.y + b.h / 2, text, ink(src), {});
    }
    g.outline(box(0, kTopEdge, 100, kEnd - kTopEdge), 26 * u, std::max(1.f, .35f * u), L.edge, L.body);
    // the cross
    const float t = kArm, r = kReach, gap = .55f;
    bool same = used(kDpad[0]);
    for (int i = 1; i < 4 && same; i++) same = used(kDpad[i]) && h.uses.at(kDpad[i]).colour == h.uses.at(kDpad[0]).colour;
    for (int i = 0; i < 4; i++) same &= !lit(kDpad[i]);
    if (same) {
        g.round(box(kCrossX - t, kLevel - r, 2 * t, 2 * r), 1.7f * u, fill(kDpad[0]));
        g.round(box(kCrossX - r, kLevel - t, 2 * r, 2 * t), 1.7f * u, fill(kDpad[0]));
    } else {
        const float a = r - t - gap;
        g.round(box(kCrossX - t, kLevel - t, 2 * t, 2 * t), .8f * u, L.off);
        for (int i = 0; i < 4; i++) g.round(i == 0 ? box(kCrossX - t, kLevel - r, 2 * t, a) : i == 1 ? box(kCrossX - t, kLevel + t + gap, 2 * t, a) : i == 2 ? box(kCrossX - r, kLevel - t, a, 2 * t) : box(kCrossX + t + gap, kLevel - t, a, 2 * t), 1.7f * u, fill(kDpad[i]));
    }
    pen.part("cross", box(kCrossX - t, kLevel - r, 2 * t, 2 * r), 1.7f * u);
    pen.part("cross", box(kCrossX - r, kLevel - t, 2 * r, 2 * t), 1.7f * u);
    const auto arrow = [&](int i, float x, float y, float off, float rr, float w, Color c) { chevron(g, i, X + (x + (i == 2 ? -off : i == 3 ? off : 0)) * u, Y + (y + (i == 0 ? -off : i == 1 ? off : 0)) * u, rr * u, w * u, c); };
    for (int i = 0; i < 4; i++) arrow(i, kCrossX, kLevel, 9.4f, 1.55f, .75f, ink(kDpad[i]));
    // the sticks, coloured on the sides that do something
    for (const bool right : {false, true}) {
        const float x = right ? 100 - kStickX : kStickX;
        const auto& src = right ? kStickR : kStickL;
        const int press = right ? SDL_GAMEPAD_BUTTON_RIGHT_STICK : SDL_GAMEPAD_BUTTON_LEFT_STICK;
        const auto ring = box(x - kStick, kStickY - kStick, 2 * kStick, 2 * kStick);
        g.outline(ring, kStick * u, std::max(1.f, .35f * u), L.edge, L.stick);
        pen.part("stick", ring, kStick * u);
        for (int i = 0; i < 4; i++) if (used(src[i]) || lit(src[i])) arrow(i, x, kStickY, 5.4f, 1.35f, lit(src[i]) ? 1.4f : .85f, lit(src[i]) ? theme.ink : fill(src[i]));
        g.outline(box(x - 3.5f, kStickY - 3.5f, 7, 7), 3.5f * u, std::max(1.f, .35f * u), used(press) || lit(press) ? fill(press) : L.edge, used(press) || lit(press) ? fill(press) : L.body);
    }
    // the four on the right
    for (int i = 0; i < 4; i++) {
        const float x = kFaceX + (i == 2 ? -kApart : i == 3 ? kApart : 0), y = kLevel + (i == 0 ? -kApart : i == 1 ? kApart : 0);
        const int src = h.faces[size_t(i)];
        block("button", box(x - kFace, y - kFace, 2 * kFace, 2 * kFace), kFace, fill(src));
        if (const auto l = h.letters.find(src); l != h.letters.end()) letter(pen, l->second, X + x * u, Y + y * u, size, ink(src), fill(src));
    }
    block("select", box(41.1f, 34.6f, 6.8f, 3.4f), 1.7f, fill(SDL_GAMEPAD_BUTTON_BACK));
    block("start", box(52.1f, 34.6f, 6.8f, 3.4f), 1.7f, fill(SDL_GAMEPAD_BUTTON_START));
    if (pen.check) pen.check->body = box(0, z.top, 100, kEnd - z.top), pen.check->unit = u;
}

// Gives every name a height at which its line is straight; false: there is not enough room for that.
static bool level(std::vector<Label>& out, const std::vector<float>& tall, float above, float below) {
    const size_t n = out.size();
    std::vector<float> lo(n), hi(n);
    for (size_t i = 0; i < n; i++) lo[i] = std::max(std::max(out[i].lo, above + tall[i] / 2), i ? lo[i - 1] + (tall[i - 1] + tall[i]) / 2 : -1e9f);
    for (size_t i = n; i-- > 0;) hi[i] = std::min(std::min(out[i].hi, below - tall[i] / 2), i + 1 < n ? hi[i + 1] - (tall[i + 1] + tall[i]) / 2 : 1e9f);
    for (size_t i = 0; i < n; i++) {
        if (lo[i] > hi[i] + .01f) return false;
        out[i].y = std::clamp(out[i].want, std::max(lo[i], i ? out[i - 1].y + (tall[i - 1] + tall[i]) / 2 : lo[i]), std::max(lo[i], hi[i]));
    }
    return true;
}

static void beside(Pen& pen, const Helper& h, SDL_FRect a, float least, const std::set<int>& down, bool row) {
    auto& g = pen.g;
    // Along the bottom: the app's own buttons, and what pressing a stick does
    struct Item { std::string key, text; int colour, src; };
    std::vector<Item> items;
    for (int src : {int(SDL_GAMEPAD_BUTTON_LEFT_STICK), int(SDL_GAMEPAD_BUTTON_RIGHT_STICK)}) if (const auto i = h.uses.find(src); i != h.uses.end() && i->second.colour >= 0) items.push_back({h.names.at(src), i->second.text, i->second.colour, src});
    if (row) for (auto& r : h.row) items.push_back({r.key, r.text, -1, r.src});
    if (pen.check) pen.check->row = row;
    const bool low = row || !items.empty();
    // One size for all games: it leaves room for the longest names there are
    const float need = side(pen);
    float u = 0, size = 0;
    const auto high = [&](float v, float text) { const Size z(v, least); return (kEnd - z.top + 1) * v + text * 1.05f + (low ? 3.4f * v + text * 1.2f : 0); };
    const auto fits = [&](float v, float text) { return (100 + 2 * kGap) * v + 2 * need * text <= a.w && high(v, text) <= a.h; };
    for (u = a.w / 100; u > .5f; u *= .99f) if (fits(u, size = std::max(kText * u, least))) break;
    if (u * 100 < a.w * .3f) for (u = a.w / 100; u > .5f; u *= .99f) if (fits(u, size = kText * u)) break; // a very small window
    const Size z(u, std::min(least, size));
    Drawing d = labels(h, z);
    const float X = a.x + (a.w - 100 * u) / 2, top = a.y + (a.h - high(u, size)) / 2, Y = top + 1.05f * size + (1 - z.top) * u, w = std::max(1.f, .42f * u);
    body(pen, h, X, Y, z, down);
    const float room = (a.w - 100 * u) / 2 - kGap * u;
    const auto path = [&](const std::vector<P>& p, Color c) {
        for (size_t i = 1; i < p.size(); i++) {
            const SDL_FPoint q{X + p[i - 1].x * u, Y + p[i - 1].y * u}, e{X + p[i].x * u, Y + p[i].y * u};
            g.line(q.x, q.y, e.x, e.y, w, c);
            if (pen.check) pen.check->lines.push_back({q, e});
        }
        const float r = std::max(1.5f, .75f * u);
        g.round({X + p[0].x * u - r, Y + p[0].y * u - r, 2 * r, 2 * r}, r, c);
    };
    for (const bool right : {false, true}) {
        auto& out = right ? d.right : d.left;
        const float first = (a.y - Y) / u, last = low ? kEnd + 1 : (a.y + a.h - Y) / u;
        float text = size;
        std::vector<float> tall;
        bool straight = false;
        for (;; text *= .96f) {
            float all = 0;
            bool wide = false;
            tall.clear();
            for (auto& n : out) {
                n.lines = wrapped(pen, n.text, text, std::min(room, std::max(kLongest, need) * text));
                tall.push_back(n.lines.size() * text * .93f / u);
                all += tall.back();
                for (auto& l : n.lines) wide |= pen.width(l, text) > room + 1;
            }
            if ((all <= last - first && !wide) || text < 5) { straight = level(out, tall, first, last); break; }
        }
        if (!straight) { // apart, and as close to where they belong as possible
            for (size_t i = 0; i < out.size(); i++) out[i].y = std::max(out[i].want, i ? out[i - 1].y + (tall[i - 1] + tall[i]) / 2 : first + tall[i] / 2);
            float most = last;
            for (size_t i = out.size(); i-- > 0; most = out[i].y - tall[i] / 2) out[i].y = std::min(out[i].y, most - tall[i] / 2);
        }
        for (auto& n : out) {
            auto p = way(n, right, std::clamp(n.y, n.lo, n.hi));
            if (std::fabs(p.back().y - n.y) > .05f) { p.back().x = right ? 101.f : -1.f; p.push_back({right ? 104.f : -4.f, n.y}); if (pen.check) pen.check->bent++; }
            path(p, shade(n.colour, false));
            for (size_t i = 0; i < n.lines.size(); i++) pen.put(n.lines[i], right ? X + (100 + kGap) * u : X - kGap * u - pen.width(n.lines[i], text), Y + n.y * u + (float(i) - (n.lines.size() - 1) / 2.f) * text * .93f, text, theme.ink);
        }
    }
    for (auto& n : d.top) {
        const bool right = n.kind == 'r';
        const float x = right ? 55.5f : 44.5f;
        path({{x, 34.6f}, {x, z.top - 1}}, shade(n.colour, false));
        float text = size;
        while (text > 5 && pen.width(n.text, text) > a.w / 2 - 4 * u) text *= .96f;
        pen.put(n.text, right ? X + 53.5f * u : X + 46.5f * u - pen.width(n.text, text), top + size * .5f, text, theme.ink);
    }
    if (items.empty()) return;
    float text = size, all = 0;
    const auto key = [&](const Item& i) { return pen.width(i.key, text * .82f) + text * .8f; };
    for (;; text *= .97f) {
        all = -1.4f * text;
        for (auto& i : items) all += key(i) + .35f * text + pen.width(i.text, text) + 1.4f * text;
        if (all <= a.w || text < 5) break;
    }
    float x = a.x + (a.w - all) / 2;
    const float m = Y + (kEnd + 3.4f) * u + size * .6f;
    for (auto& i : items) {
        const bool on = i.src && down.count(i.src);
        const SDL_FRect b{x, m - text * .58f, key(i), text * 1.16f};
        g.round(b, text * .34f, shade(i.colour, on));
        pen.part(i.key, b, text * .34f);
        pen.put(i.key, x + text * .4f, m, text * .82f, on ? Color{20, 22, 17} : kWhite, true);
        x += b.w + .35f * text;
        pen.put(i.text, x, m, text, theme.ink);
        x += pen.width(i.text, text) + 1.4f * text;
    }
}

// Little width: the names in a list below the controller, each with small pictures of its buttons
static void under(Pen& pen, const Helper& h, SDL_FRect a, float least, const std::set<int>& down, bool row) {
    auto& g = pen.g;
    if (pen.check) pen.check->row = row;
    struct Sign { char kind; int src; int ways; std::string key; }; // kind: d the cross, s a stick, f a letter, o which of the four, b a button with words; ways: bits for up, down, left, right
    struct Item { int colour; std::string text; std::vector<Sign> signs; };
    std::vector<Item> items;
    const auto item = [&](int src) -> Item* {
        const auto i = h.uses.find(src);
        if (i == h.uses.end() || i->second.colour < 0) return nullptr;
        const auto& u = i->second;
        const std::string& t = u.group.empty() ? u.text : u.group;
        for (auto& l : items) if (l.colour == u.colour && l.text == t) return &l;
        items.push_back({u.colour, t, {}});
        return &items.back();
    };
    const auto four = [&](char kind, const int (&src)[4]) {
        for (int i = 0; i < 4; i++) if (auto* l = item(src[i])) {
            auto s = std::find_if(l->signs.begin(), l->signs.end(), [&](const Sign& x) { return x.kind == kind && x.src == src[0]; });
            if (s == l->signs.end()) l->signs.push_back({kind, src[0], 1 << i, {}}); else s->ways |= 1 << i;
        }
    };
    four('d', kDpad);
    four('s', kStickL);
    for (int i : {1, 3, 2, 0}) if (auto* l = item(h.faces[size_t(i)])) {
        if (h.letters.count(h.faces[size_t(i)])) l->signs.push_back({'f', h.faces[size_t(i)], 1 << i, {}});
        else if (!l->signs.empty() && l->signs.back().kind == 'o') l->signs.back().ways |= 1 << i;
        else l->signs.push_back({'o', h.faces[size_t(i)], 1 << i, {}});
    }
    four('s', kStickR);
    for (int s : {int(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER), kTrigL, int(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER), kTrigR, int(SDL_GAMEPAD_BUTTON_START), int(SDL_GAMEPAD_BUTTON_BACK), int(SDL_GAMEPAD_BUTTON_LEFT_STICK), int(SDL_GAMEPAD_BUTTON_RIGHT_STICK)})
        if (auto* l = item(s)) l->signs.push_back({'b', s, 0, h.names.at(s)});
    if (row) for (auto& r : h.row) items.push_back({-1, r.text, {{'b', r.src, 0, r.key}}});
    // The same colour together; Game A, Game B and the app's own at the end
    std::vector<int> order;
    for (auto& l : items) if (!std::count(order.begin(), order.end(), l.colour)) order.push_back(l.colour);
    const auto place = [&](int c) { return c < 0 ? 1000 : c == kQuiet ? 100 : int(std::find(order.begin(), order.end(), c) - order.begin()); };
    std::stable_sort(items.begin(), items.end(), [&](const Item& x, const Item& y) { return place(x.colour) < place(y.colour); });

    const float u = std::min(a.w / 100, a.h * .5f / (kEnd - 2)), start = a.y + (kEnd - Size(u, least).top + 3) * u, room = a.y + a.h - start;
    const Size z(u, least);
    body(pen, h, a.x + (a.w - 100 * u) / 2, a.y - z.top * u, z, down);
    const bool roomy = a.h > a.w * 1.9f; // a phone held upright
    float size = std::max((roomy ? 8.4f : 5.6f) * u, least);
    float k = 1; // of the signs, against the names
    const float between = .1f;
    const auto wide = [&](const Sign& s) {
        if (s.kind == 'b') return std::max(size * k * .92f, pen.width(s.key, size * k * kSign) + size * k * .5f);
        if (s.kind == 's' && s.ways != 15) { int n = 0; for (int i = 0; i < 4; i++) n += s.ways >> i & 1; return size * k * (.92f + .34f * n); }
        return size * k * .92f;
    };
    const auto length = [&](const Item& l) { float all = -size * between; for (auto& s : l.signs) all += wide(s) + size * between; return all; };
    const auto own = [](const Item& l) { return l.colour < 0 || l.colour == kQuiet; }; // Game A and the like: short, and apart from what one plays with
    const auto fits = [&](bool all) { return std::all_of(items.begin(), items.end(), [&](const Item& l) { return (!all && !own(l)) || pen.width(l.text, size) + size * .4f + length(l) <= a.w; }); };
    // All rows alike: the buttons beside the name, or below it where one of them does not fit
    if (!fits(true)) for (auto& l : items) { // all four letters say no more than a picture of the four
        const auto letters = [](const Sign& s) { return s.kind == 'f'; };
        if (std::count_if(l.signs.begin(), l.signs.end(), letters) < 4) continue;
        *std::find_if(l.signs.begin(), l.signs.end(), letters) = {'o', h.faces[0], 15, {}};
        l.signs.erase(std::remove_if(l.signs.begin(), l.signs.end(), letters), l.signs.end());
    }
    while (!fits(true) && k > .8f) k -= .02f;
    const bool below = !fits(true);
    if (below) k = .85f;
    const auto rows = [&](const Item& l) { // where each row of signs begins; the first may be next to the name
        std::vector<size_t> at{below && !own(l) ? size_t(1) : 0};
        float x = 0;
        for (size_t i = 0; i < l.signs.size(); i++) { const float w = wide(l.signs[i]); if (i == 0 || x + w > a.w) { at.push_back(i); x = 0; } x += w + size * between; }
        return at;
    };
    constexpr float kUnder = .84f; // a name and its buttons stay close together
    float apart = .1f, line = .98f;
    const auto high = [&] { float y = 0; for (auto& l : items) y += (rows(l).size() - 1 + rows(l)[0] * kUnder) * size * line + size * apart; return y; };
    if (high() > room) items.erase(std::remove_if(items.begin(), items.end(), [](const Item& l) { return l.colour < 0; }), items.end());
    if (high() > room) apart = .06f, line = .94f;
    if (high() > room) apart = .02f, line = .92f;
    while (high() > room && size > 5) size *= .99f;
    if (!items.empty()) apart += std::clamp((room - high()) / (items.size() * size), 0.f, roomy ? .5f : .9f); // spread over what is left
    if (pen.check) pen.check->below = below;
    float y = start;
    for (auto& l : items) {
        const auto at = rows(l);
        pen.put(l.text, a.x, y + size * .49f, size, theme.ink);
        y += at[0] * size * line * kUnder;
        for (size_t r = 1; r < at.size(); r++, y += size * line) {
            const size_t end = r + 1 < at.size() ? at[r + 1] : l.signs.size();
            float all = -size * between;
            for (size_t i = at[r]; i < end; i++) all += wide(l.signs[i]) + size * between;
            float x = at[0] ? a.x : a.x + a.w - all;
            const float d = size * k * .92f, m = y + size * .49f, thin = std::max(1.f, size * .04f);
            for (size_t i = at[r]; i < end; i++) {
                const auto& s = l.signs[i];
                const bool on = std::any_of(down.begin(), down.end(), [&](int v) { return v == s.src; });
                const Color c = shade(l.colour, on), ink = on ? Color{20, 22, 17} : kWhite;
                const float mx = x + d / 2;
                if (s.kind == 'd') {
                    const float t = d * .19f;
                    for (int k = 0; k < 4; k++) {
                        const SDL_FRect arm = k == 0 ? SDL_FRect{mx - t, m - d / 2, 2 * t, d / 2} : k == 1 ? SDL_FRect{mx - t, m, 2 * t, d / 2} : k == 2 ? SDL_FRect{mx - d / 2, m - t, d / 2, 2 * t} : SDL_FRect{mx, m - t, d / 2, 2 * t};
                        g.round(arm, thin * 1.5f, s.ways >> k & 1 ? c : look().edge);
                    }
                    g.fill({mx - t + thin, m - t + thin, 2 * (t - thin), 2 * (t - thin)}, s.ways == 15 ? c : look().edge);
                } else if (s.kind == 's') {
                    g.outline({mx - d / 2, m - d / 2, d, d}, d / 2, thin * 2.2f, c, look().stick);
                    letter(pen, s.src == kStickR[0] ? "R" : "L", mx, m, size * k * kSign, theme.ink, {});
                    float ax = x + d + size * k * .17f;
                    if (s.ways != 15) for (int q : {2, 0, 1, 3}) if (s.ways >> q & 1) { chevron(g, q, ax, m, size * k * .2f, size * k * .12f, c); ax += size * k * .34f; }
                } else if (s.kind == 'f') {
                    const auto t = h.letters.find(s.src);
                    g.round({mx - d / 2, m - d / 2, d, d}, d / 2, c);
                    letter(pen, t->second, mx, m, size * k * kSign, ink, c);
                } else if (s.kind == 'o') {
                    for (int k = 0; k < 4; k++) {
                        const float q = d * .15f, px = mx + (k == 2 ? -1 : k == 3 ? 1 : 0) * d * .33f, py = m + (k == 0 ? -1 : k == 1 ? 1 : 0) * d * .33f;
                        g.round({px - q, py - q, 2 * q, 2 * q}, q, s.ways >> k & 1 ? c : look().edge);
                    }
                } else {
                    const std::string& t = s.key;
                    const float w = wide(s);
                    g.round({x, m - d * .44f, w, d * .88f}, d * .24f, c);
                    pen.put(t, x + (w - pen.width(t, size * k * kSign)) / 2, m, size * k * kSign, ink, true);
                }
                x += wide(s) + size * between;
            }
        }
        y += size * apart;
    }
}

void draw_helper(Gfx& g, const Helper& h, SDL_FRect a, float least, const std::set<int>& down, HelperCheck* check, bool row) {
    Pen pen{g, check};
    if (helper_wide(a)) beside(pen, h, a, least, down, row); else under(pen, h, a, least, down, row);
}

std::string helper_problems(const Helper& h, const Controls& c, const gw::GameInfo& g, const HelperCheck& k, SDL_FRect all, float least) {
    std::string bad;
    const auto name = [](const Helper::Use& u) { return u.group.empty() ? u.text : u.group; };
    // It says what the controls do, and nothing else
    size_t n = 0;
    const bool back = !h.row.empty() && h.row[0].src == 0; // the menu has the Back key; its button is not named
    for (auto& [slot, sources] : c.all(g, kPad)) for (int src : sources) {
        if (back && slot == kSlotMenu) continue;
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
    // Nothing drawn close to something else, and no name on a line or a button
    const auto apart = [](const HelperCheck::Part& a, const HelperCheck::Part& b) {
        const float gx = std::max(a.box.x + a.radius - (b.box.x + b.box.w - b.radius), b.box.x + b.radius - (a.box.x + a.box.w - a.radius)), gy = std::max(a.box.y + a.radius - (b.box.y + b.box.h - b.radius), b.box.y + b.radius - (a.box.y + a.box.h - a.radius));
        return std::hypot(std::max(0.f, gx), std::max(0.f, gy)) - a.radius - b.radius;
    };
    for (size_t i = 0; i < k.parts.size(); i++) for (size_t j = i + 1; j < k.parts.size(); j++) if (!(k.parts[i].what == "cross" && k.parts[j].what == "cross") && apart(k.parts[i], k.parts[j]) < 1.45f * k.unit) bad += "\n    " + k.parts[i].what + " close to " + k.parts[j].what;
    for (auto& t : k.text) if (!t.on) for (auto& p : k.parts) if (over(t.box, p.box)) bad += "\n    " + t.what + " over " + p.what;
    for (auto& l : k.lines) for (int i = 0; i <= 60; i++) {
        const SDL_FRect at{l.first.x + (l.second.x - l.first.x) * i / 60, l.first.y + (l.second.y - l.first.y) * i / 60, 0, 0};
        for (auto& t : k.text) if (!t.on && over({at.x - 1, at.y - 1, 2, 2}, t.box)) { bad += "\n    a line through " + t.what; i = 60; }
        const float way = std::hypot(at.x - l.first.x, at.y - l.first.y);
        for (auto& p : k.parts) if (way > 1.5f * k.unit && std::hypot(at.x - l.second.x, at.y - l.second.y) > .5f && apart({"", at, 0}, p) < .5f * k.unit && i < 60) { bad += "\n    a line touches " + p.what; i = 60; }
    }
    if (k.row) for (auto& r : h.row) if (said.find(r.key) == std::string::npos || said.find(r.text) == std::string::npos) bad += "\n    not there: " + r.key + " " + r.text;
    if (k.letters < least * kLetters * .75f) bad += "\n    letters in the buttons " + std::to_string(int(k.letters * 100 / least)) + "% of the smallest text";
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
