#include "app.h"
#include "keyboard.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <sstream>

namespace ui {

using gw::Action;

#if defined(__APPLE__) && !defined(GW_IOS)
int mac_keyboard_shape(); // keys_mac.cpp
uint32_t mac_letter(bool below_esc, bool shift);
#endif

// --- which keyboard --------------------------------------------------------------

static bool g_test = false;
static Keyboard g_test_board;

bool keyboard_test(const std::string& what) {
    Keyboard k;
    std::istringstream in(what);
    for (std::string w; std::getline(in, w, ',');) {
        if (w == "mac" || w == "pc") k.mac = w == "mac";
        else if (w == "ansi") k.shape = Keyboard::Shape::Ansi;
        else if (w == "iso") k.shape = Keyboard::Shape::Iso;
        else if (w == "jis") k.shape = Keyboard::Shape::Jis;
        else if (w == "us" || w == "gb" || w == "de" || w == "fr") k.layout = w;
        else return false;
    }
    g_test = true;
    g_test_board = k;
    return true;
}

Keyboard keyboard_now() {
    if (g_test) return g_test_board;
    Keyboard k;
#if defined(__APPLE__) && !defined(GW_IOS)
    k.mac = true;
    const int s = mac_keyboard_shape();
    k.shape = s == 1 ? Keyboard::Shape::Iso : s == 2 ? Keyboard::Shape::Jis : Keyboard::Shape::Ansi;
#else
    // Only layouts for the flat Enter have a backslash above it. Unknown: the usual one.
    const SDL_Keycode c = SDL_GetKeyFromScancode(SDL_SCANCODE_BACKSLASH, SDL_KMOD_NONE, false);
    if (c != SDLK_UNKNOWN && c != SDLK_BACKSLASH) k.shape = Keyboard::Shape::Iso;
#endif
    return k;
}

// The four layouts for tests: as SDL reports them, without and with Shift, for the keys in kPlain
static constexpr int kPlain[] = {SDL_SCANCODE_GRAVE, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS,
    SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_U, SDL_SCANCODE_I, SDL_SCANCODE_O, SDL_SCANCODE_P, SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_RIGHTBRACKET, SDL_SCANCODE_BACKSLASH,
    SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_APOSTROPHE,
    SDL_SCANCODE_NONUSBACKSLASH, SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_M, SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD, SDL_SCANCODE_SLASH};
static constexpr int kPlainCount = int(sizeof kPlain / sizeof *kPlain);

static uint32_t test_letter(const Keyboard& k, int scancode, bool shift) {
    static const std::map<std::string, std::array<std::u32string, 2>> all = {
        {"us", {U"`1234567890-=qwertyuiop[]\\asdfghjkl;'\\zxcvbnm,./", U"~!@#$%^&*()_+QWERTYUIOP{}|ASDFGHJKL:\"|ZXCVBNM<>?"}},
        {"gb", {U"`1234567890-=qwertyuiop[]#asdfghjkl;'\\zxcvbnm,./", U"\u00ac!\"\u00a3$%^&*()_+QWERTYUIOP{}~ASDFGHJKL:@|ZXCVBNM<>?"}},
        {"de", {U"^1234567890\u00df\u00b4qwertzuiop\u00fc+#asdfghjkl\u00f6\u00e4<yxcvbnm,.-", U"\u00b0!\"\u00a7$%&/()=?`QWERTZUIOP\u00dc*'ASDFGHJKL\u00d6\u00c4>YXCVBNM;:_"}},
        {"fr", {U"\u00b2&\u00e9\"'(-\u00e8_\u00e7\u00e0)=azertyuiop^$*qsdfghjklm\u00f9<wxcvbn,;:!", U"\u00b21234567890\u00b0+AZERTYUIOP\u00a8\u00a3\u00b5QSDFGHJKLM%>WXCVBN?./\u00a7"}}};
    const auto& t = all.at(k.layout)[shift];
    for (int i = 0; i < kPlainCount; i++) if (kPlain[i] == scancode) {
        if (k.mac && k.layout == "gb" && !shift && scancode == SDL_SCANCODE_GRAVE) return 0xa7; // as printed on a British Mac
        if (k.mac && k.layout == "gb" && !shift && scancode == SDL_SCANCODE_BACKSLASH) return '\\';
        if (k.mac && k.layout == "gb" && !shift && scancode == SDL_SCANCODE_NONUSBACKSLASH) return '`';
        return t[size_t(i)];
    }
    return 0;
}

static std::string utf8(uint32_t c) { return c < 0x80 ? std::string(1, char(c)) : std::string{char(0xc0 | c >> 6), char(0x80 | (c & 63))}; }

std::string key_label(const Keyboard& k, int s) {
    const bool m = k.mac;
    switch (s) {
    case SDL_SCANCODE_UP: return "Up";
    case SDL_SCANCODE_DOWN: return "Down";
    case SDL_SCANCODE_LEFT: return "Left";
    case SDL_SCANCODE_RIGHT: return "Right";
    case SDL_SCANCODE_ESCAPE: return m ? "esc" : "Esc";
    case SDL_SCANCODE_TAB: return m ? "tab" : "Tab";
    case SDL_SCANCODE_CAPSLOCK: return m ? "caps lock" : "Caps Lock";
    case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: return m ? "shift" : "Shift";
    case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return m ? "control" : "Ctrl";
    case SDL_SCANCODE_LALT: return m ? "option" : "Alt";
    case SDL_SCANCODE_RALT: return m ? "option" : k.shape == Keyboard::Shape::Ansi ? "Alt" : "AltGr";
#ifdef _WIN32
    case SDL_SCANCODE_LGUI: case SDL_SCANCODE_RGUI: return m ? "command" : "Win";
#else
    case SDL_SCANCODE_LGUI: case SDL_SCANCODE_RGUI: return m ? "command" : g_test ? "Win" : "Super";
#endif
    case SDL_SCANCODE_APPLICATION: return "Menu";
    case SDL_SCANCODE_RETURN: return m ? "return" : "Enter";
    case SDL_SCANCODE_KP_ENTER: return m ? "enter" : "Enter";
    case SDL_SCANCODE_BACKSPACE: return m ? "delete" : "Backspace";
    case SDL_SCANCODE_SPACE: return m ? "space" : "Space";
    case SDL_SCANCODE_DELETE: return m ? "del" : "Del";
    case SDL_SCANCODE_INSERT: return "Ins";
    case SDL_SCANCODE_HOME: return m ? "home" : "Home";
    case SDL_SCANCODE_END: return m ? "end" : "End";
    case SDL_SCANCODE_PAGEUP: return m ? "page up" : "PgUp";
    case SDL_SCANCODE_PAGEDOWN: return m ? "page down" : "PgDn";
    default: break;
    }
    if (s >= SDL_SCANCODE_KP_1 && s <= SDL_SCANCODE_KP_9) return std::string(1, char('1' + s - SDL_SCANCODE_KP_1));
    switch (s) {
    case SDL_SCANCODE_KP_0: return "0";
    case SDL_SCANCODE_KP_PERIOD: return ".";
    case SDL_SCANCODE_KP_DIVIDE: return "/";
    case SDL_SCANCODE_KP_MULTIPLY: return "*";
    case SDL_SCANCODE_KP_MINUS: return "-";
    case SDL_SCANCODE_KP_PLUS: return "+";
    case SDL_SCANCODE_KP_EQUALS: return "=";
    default: break;
    }
    if (std::find(kPlain, kPlain + kPlainCount, s) != kPlain + kPlainCount) {
        const auto get = [&](bool shift) -> uint32_t { return !k.layout.empty() ? test_letter(k, s, shift) : SDL_GetKeyFromScancode(SDL_Scancode(s), shift ? SDL_KMOD_SHIFT : SDL_KMOD_NONE, false); };
        uint32_t c = get(false);
#if defined(__APPLE__) && !defined(GW_IOS)
        if (k.layout.empty() && k.shape == Keyboard::Shape::Iso && (s == SDL_SCANCODE_GRAVE || s == SDL_SCANCODE_NONUSBACKSLASH)) c = mac_letter(s == SDL_SCANCODE_GRAVE, false);
#endif
        if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_0 && !(c >= '0' && c <= '9')) if (const uint32_t d = get(true); d >= '0' && d <= '9') c = d; // French: the digits are with Shift, and printed on them
        if ((c >= 'a' && c <= 'z') || (c >= 0xe0 && c <= 0xfe && c != 0xf7)) c -= 32;
        if (c > 32 && c < 0x100 && c != 0x7f && !(c >= 0x80 && c <= 0xa0) && c != 0xad) return utf8(c);
        if (const char* n = SDL_GetScancodeName(SDL_Scancode(s)); n && n[0] && !n[1]) return n; // letters the typeface does not have: those of its place
        return "";
    }
    const char* n = SDL_GetScancodeName(SDL_Scancode(s));
    return n && *n ? n : "Key " + std::to_string(s);
}

// --- where the keys are ------------------------------------------------------------

namespace {
struct Key { int code; float x, y, w = 1, h = 1; bool tall = false; }; // tall: Enter over two rows, narrower below; its box is that of both
constexpr float kFirst = .8f, kRow = 1.0f; // where the digits begin, below the function keys

std::vector<Key> keys_of(const KeyHelper& h, bool first) {
    const bool mac = h.board.mac, ansi = h.board.shape == Keyboard::Shape::Ansi, more = h.board.shape == Keyboard::Shape::Iso;
    std::vector<Key> k;
    const auto row = [&](float x, float y, const std::vector<int>& codes) { for (int c : codes) { k.push_back({c, x, y}); x += 1; } return x; };
    if (first) {
        if (mac) {
            k.push_back({SDL_SCANCODE_ESCAPE, 0, 0, 1.5f, kFirst - .15f});
            for (int i = 0; i < 12; i++) k.push_back({SDL_SCANCODE_F1 + i, 1.5f + float(i) * 13.5f / 12, 0, 13.5f / 12, kFirst - .15f});
        } else {
            k.push_back({SDL_SCANCODE_ESCAPE, 0, 0, 1, kFirst - .15f});
            for (int i = 0; i < 12; i++) k.push_back({SDL_SCANCODE_F1 + i, 2 + float(i) + float(i / 4) * .5f, 0, 1, kFirst - .15f});
        }
    }
    float y = first ? kFirst : 0;
    float x = row(0, y, {SDL_SCANCODE_GRAVE, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS});
    k.push_back({SDL_SCANCODE_BACKSPACE, x, y, 2});
    const float digits = y;
    y += kRow;
    k.push_back({SDL_SCANCODE_TAB, 0, y, 1.5f});
    x = row(1.5f, y, {SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_U, SDL_SCANCODE_I, SDL_SCANCODE_O, SDL_SCANCODE_P, SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_RIGHTBRACKET});
    if (ansi) k.push_back({SDL_SCANCODE_BACKSLASH, x, y, 1.5f}); else k.push_back({SDL_SCANCODE_RETURN, x, y, 1.5f, 2, true});
    y += kRow;
    k.push_back({SDL_SCANCODE_CAPSLOCK, 0, y, 1.75f});
    x = row(1.75f, y, {SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_APOSTROPHE});
    if (ansi) k.push_back({SDL_SCANCODE_RETURN, x, y, 2.25f}); else k.push_back({SDL_SCANCODE_BACKSLASH, x, y});
    y += kRow;
    k.push_back({SDL_SCANCODE_LSHIFT, 0, y, more ? 1.25f : 2.25f});
    if (more) k.push_back({SDL_SCANCODE_NONUSBACKSLASH, 1.25f, y});
    x = row(2.25f, y, {SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_M, SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD, SDL_SCANCODE_SLASH});
    k.push_back({SDL_SCANCODE_RSHIFT, x, y, 2.75f});
    y += kRow;
    const auto wide = [&](std::vector<std::pair<int, float>> all) { x = 0; for (auto& [c, w] : all) { k.push_back({c, x, y, w}); x += w; } };
    if (mac) {
        wide({{0, 1}, {SDL_SCANCODE_LCTRL, 1.1f}, {SDL_SCANCODE_LALT, 1.1f}, {SDL_SCANCODE_LGUI, 1.35f}, {SDL_SCANCODE_SPACE, 5}, {SDL_SCANCODE_RGUI, 1.35f}, {SDL_SCANCODE_RALT, 1.1f}}); // 0: fn
        k.push_back({SDL_SCANCODE_LEFT, 12, y + .5f, 1, .5f});
        k.push_back({SDL_SCANCODE_UP, 13, y, 1, .5f});
        k.push_back({SDL_SCANCODE_DOWN, 13, y + .5f, 1, .5f});
        k.push_back({SDL_SCANCODE_RIGHT, 14, y + .5f, 1, .5f});
    } else {
        wide({{SDL_SCANCODE_LCTRL, 1.25f}, {SDL_SCANCODE_LGUI, 1.25f}, {SDL_SCANCODE_LALT, 1.25f}, {SDL_SCANCODE_SPACE, 6.25f}, {SDL_SCANCODE_RALT, 1.25f}, {SDL_SCANCODE_RGUI, 1.25f}, {SDL_SCANCODE_APPLICATION, 1.25f}, {SDL_SCANCODE_RCTRL, 1.25f}});
        row(15.3f, y, {SDL_SCANCODE_LEFT, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT});
        k.push_back({SDL_SCANCODE_UP, 16.3f, y - kRow});
    }
    // The rest only where one of its keys is used
    const auto used = [&](const std::vector<Key>& all) { return std::any_of(all.begin(), all.end(), [&](const Key& q) { return h.uses.count(q.code) > 0; }); };
    std::vector<Key> navigation;
    { const float at = 15.3f; int i = 0; for (int c : {SDL_SCANCODE_INSERT, SDL_SCANCODE_HOME, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_DELETE, SDL_SCANCODE_END, SDL_SCANCODE_PAGEDOWN}) { navigation.push_back({c, at + float(i % 3), digits + float(i / 3)}); i++; } }
    const bool nav = used(navigation);
    if (nav) k.insert(k.end(), navigation.begin(), navigation.end());
    const float at = nav || !mac ? 18.6f : 15.3f;
    const std::vector<Key> pad = {{SDL_SCANCODE_NUMLOCKCLEAR, at, digits}, {SDL_SCANCODE_KP_DIVIDE, at + 1, digits}, {SDL_SCANCODE_KP_MULTIPLY, at + 2, digits}, {SDL_SCANCODE_KP_MINUS, at + 3, digits},
        {SDL_SCANCODE_KP_7, at, digits + 1}, {SDL_SCANCODE_KP_8, at + 1, digits + 1}, {SDL_SCANCODE_KP_9, at + 2, digits + 1}, {SDL_SCANCODE_KP_PLUS, at + 3, digits + 1, 1, 2},
        {SDL_SCANCODE_KP_4, at, digits + 2}, {SDL_SCANCODE_KP_5, at + 1, digits + 2}, {SDL_SCANCODE_KP_6, at + 2, digits + 2},
        {SDL_SCANCODE_KP_1, at, digits + 3}, {SDL_SCANCODE_KP_2, at + 1, digits + 3}, {SDL_SCANCODE_KP_3, at + 2, digits + 3}, {SDL_SCANCODE_KP_ENTER, at + 3, digits + 3, 1, 2},
        {SDL_SCANCODE_KP_0, at, digits + 4, 2}, {SDL_SCANCODE_KP_PERIOD, at + 2, digits + 4}};
    if (used(pad)) k.insert(k.end(), pad.begin(), pad.end());
    // Keys that few keyboards have: in a row of their own above the others
    std::vector<int> rare;
    for (auto& [c, u] : h.uses) if (c && std::none_of(k.begin(), k.end(), [c = c](const Key& q) { return q.code == c; }) && !(!first && (c == SDL_SCANCODE_ESCAPE || (c >= SDL_SCANCODE_F1 && c <= SDL_SCANCODE_F12)))) rare.push_back(c);
    if (!rare.empty()) {
        for (auto& q : k) q.y += 1.15f;
        x = 0;
        for (int c : rare) { k.push_back({c, x, 0, 2.5f}); x += 2.5f; }
    }
    return k;
}

int way_of(int code) { return code == SDL_SCANCODE_UP ? 0 : code == SDL_SCANCODE_DOWN ? 1 : code == SDL_SCANCODE_LEFT ? 2 : code == SDL_SCANCODE_RIGHT ? 3 : -1; }
bool on_pad(int c) { return (c >= SDL_SCANCODE_KP_DIVIDE && c <= SDL_SCANCODE_KP_PERIOD) || c == SDL_SCANCODE_KP_EQUALS; }

void arrow(Gfx& g, int way, float x, float y, float r, Color c) {
    const float dx = way == 2 ? -1.f : way == 3 ? 1.f : 0, dy = way == 0 ? -1.f : way == 1 ? 1.f : 0, w = r * .42f;
    g.line(x - dx * r, y - dy * r, x + dx * r * .9f, y + dy * r * .9f, w, c);
    for (float s : {-1.f, 1.f}) g.line(x + dx * r, y + dy * r, x + (dx * .1f + dy * s * .85f) * r, y + (dy * .1f + dx * s * .85f) * r, w, c);
}
} // namespace

// --- what they do ------------------------------------------------------------------

KeyHelper key_helper_for(const gw::GameInfo& g, const Controls& c, const Keyboard& k, bool dual) {
    KeyHelper h;
    h.board = k;
    auto bound = c.all(g, kKeys);
    // The number keys at the side double others in the standard controls: they are shown where they are the only ones
    for (auto& [slot, v] : bound) if (std::any_of(v.begin(), v.end(), [](int s) { return !on_pad(s); })) v.erase(std::remove_if(v.begin(), v.end(), on_pad), v.end());
    const auto slots = slots_of(g);
    h.uses = guide_uses(g, slots, bound, two_player(g));
    // The same button of both players has one colour: there are too few for one each
    const auto button = [](const std::string& t) { return t.compare(0, 7, "Player ") == 0 && t.find(": ") == 8 ? t.substr(10) : std::string(); };
    std::map<std::string, int> shared;
    for (auto& [src, u] : h.uses) if (const auto b = button(u.group.empty() ? u.text : u.group); !b.empty() && u.colour != kGuideQuiet) { const auto i = shared.insert({b, int(shared.size())}).first; u.colour = i->second; }
    const auto put = [&](std::vector<KeyHelper::Item>& to, const std::string& text, int colour, const std::vector<int>& keys) {
        auto i = std::find_if(to.begin(), to.end(), [&](const KeyHelper::Item& o) { return o.text == text; });
        if (i == to.end()) i = to.insert(to.end(), {{}, text, colour});
        for (int s : keys) if (!std::count(i->keys.begin(), i->keys.end(), s)) i->keys.push_back(s);
    };
    for (int s : slots) if (const auto b = bound.find(s); b != bound.end()) for (int src : b->second) {
        const auto& u = h.uses.at(src);
        put(h.game, u.group.empty() ? u.text : u.group, u.colour, {src});
    }
    // Arrows first and then the letters: up, left, down, right as they lie on the keyboard
    for (auto& i : h.game) std::stable_sort(i.keys.begin(), i.keys.end(), [](int a, int b) {
        const auto rank = [](int s) { constexpr int order[] = {SDL_SCANCODE_UP, SDL_SCANCODE_LEFT, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT, SDL_SCANCODE_W, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D}; return int(std::find(order, order + 8, s) - order); };
        return rank(a) < rank(b);
    });
    std::stable_sort(h.game.begin(), h.game.end(), [](const KeyHelper::Item& a, const KeyHelper::Item& b) { return (a.colour == kGuideQuiet) < (b.colour == kGuideQuiet); });
    // The app's own, except where the player has given the key to the game
    const auto own = [&](const std::string& text, std::vector<int> keys) {
        keys.erase(std::remove_if(keys.begin(), keys.end(), [&](int s) { const auto u = h.uses.find(s); return u != h.uses.end() && u->second.colour >= 0; }), keys.end());
        if (keys.empty()) return;
        put(h.app, text, -1, keys);
        for (int s : keys) h.uses[s] = {-1, text, ""};
    };
    const auto also = [&](std::vector<int> v, int slot) { if (const auto b = bound.find(slot); b != bound.end()) v.insert(v.end(), b->second.begin(), b->second.end()); return v; };
    own("Menu and pause", also({SDL_SCANCODE_ESCAPE}, kSlotMenu));
    own("Next layout", also({}, kSlotLayout));
    if (dual) own("Swap screens", also({}, kSlotSwap));
    own("Sound on or off", {SDL_SCANCODE_M});
    own("Volume", {SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS});
    if (!k.mac) own("Full screen", {SDL_SCANCODE_F11}); // the Mac keeps that key for itself
    return h;
}

std::string KeyHelper::key() const {
    std::string r = std::string(board.mac ? "m" : "p") + std::to_string(int(board.shape));
    for (auto& [s, u] : uses) r += std::to_string(s) + key_label(board, s) + u.text + "/";
    return r;
}

// --- the drawing -------------------------------------------------------------------

namespace {
struct Pen {
    Gfx& g;
    HelperCheck* check;
    float width(const std::string& t, float size) { return g.text_width(t, size, Weight::SemiBold); }
    void put(const std::string& t, float x, float middle, float size, Color c, bool on, bool counts) {
        const float w = g.text(t, x, middle - .54f * size, size, c, Weight::SemiBold);
        if (!check || !counts) return;
        check->text.push_back({t, {x, middle - .3f * size, w, .6f * size}, on});
        float& least = on ? check->letters : check->smallest;
        least = std::min(least, size);
    }
};

struct Line { std::vector<const KeyHelper::Item*> items; float w = 0; };
constexpr float kStep = 1.95f, kGuideSmall = .82f; // from line to line; the quiet lines, of the least size
constexpr float kCap = 1.5f, kInCap = .82f; // of the text's size: the keys in the list, and the letters in them

float cap_width(Pen& pen, const Keyboard& k, int s, float size) { return way_of(s) >= 0 ? size * kCap : std::max(size * kCap, pen.width(key_label(k, s), size * kInCap) + size * .7f); }
float item_width(Pen& pen, const KeyHelper& h, const KeyHelper::Item& i, float size) {
    float w = pen.width(i.text, size) + size * .4f;
    for (int s : i.keys) w += cap_width(pen, h.board, s, size) + size * .16f;
    return w;
}
std::vector<Line> lines_of(Pen& pen, const KeyHelper& h, const std::vector<const KeyHelper::Item*>& all, float size, float width) {
    std::vector<Line> r;
    const float gap = size * 1.5f;
    for (const auto* i : all) {
        const float w = item_width(pen, h, *i, size);
        if (r.empty() || r.back().w + gap + w > width) r.push_back({});
        auto& l = r.back();
        l.w += (l.items.empty() ? 0 : gap) + w;
        l.items.push_back(i);
    }
    return r;
}
Color mix(Color a, Color b, float t) { const auto m = [&](uint8_t x, uint8_t y) { return uint8_t(float(x) + (float(y) - float(x)) * t); }; return {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b)}; }
} // namespace

void draw_key_helper(Gfx& g, const KeyHelper& h, SDL_FRect a, float least, const std::set<int>& down, HelperCheck* check) {
    Pen pen{g, check};
    const auto& look = guide_look();
    const float edge = .3f; // of the body around the keys, in keys
    // First what is played with. Everything else is smaller and quieter below it
    std::vector<const KeyHelper::Item*> play, rest;
    for (auto& i : h.game) (i.colour == kGuideQuiet ? rest : play).push_back(&i);
    for (auto& i : h.app) rest.push_back(&i);
    // The largest text that leaves the keyboard its size; where there is little room the function keys go first
    float size = 0, small = 0, u = 0, W = 0, H = 0;
    std::vector<Key> keys;
    std::vector<Line> game, own;
    const auto list = [&] { return (float(game.size()) * size + float(own.size()) * small) * kStep - small * (kStep - kCap) + size * .35f; };
    for (const bool first : {true, false}) {
        keys = keys_of(h, first);
        W = H = 0;
        for (auto& k : keys) W = std::max(W, k.x + k.w), H = std::max(H, k.y + k.h);
        const float most = std::min(a.w / (W + 2 * edge), std::max(least * 4.2f, std::min(a.w * .86f / (W + 2 * edge), a.h * .7f / (H + 2 * edge))));
        for (size = least * 1.35f; ; size *= .96f) {
            size = std::max(size, least);
            small = std::max(size * .74f, least * kGuideSmall);
            game = lines_of(pen, h, play, size, a.w);
            own = lines_of(pen, h, rest, small, a.w);
            u = std::min(most, (a.h - list() - size * 1.5f) / (H + 2 * edge));
            if (u >= most * .9f || size <= least) break;
        }
        if (u * .43f >= least * .56f || u >= most * .9f) break; // the letters on the keys can be read
    }
    u = std::max(u, 4.f);
    // The same room above the keyboard, below it and below the list
    const float room = std::max(0.f, (a.h - (H + 2 * edge) * u - list()) / 3), X = a.x + (a.w - W * u) / 2, Y = a.y + room + edge * u;
    const float line = std::max(1.f, u * .035f), gap = std::max(1.f, u * .045f);
    const SDL_FRect body{X - edge * u, Y - edge * u, (W + 2 * edge) * u, (H + 2 * edge) * u};
    g.outline(body, u * .32f, line, look.edge, look.body);
    if (check) check->body = body, check->unit = u, check->row = true;
    for (auto& k : keys) {
        const auto use = h.uses.find(k.code);
        const bool on = down.count(k.code) > 0, mine = use != h.uses.end();
        const Color c = mine ? guide_colour(use->second.colour, on) : on ? guide_colour(-1, true) : look.off;
        const SDL_FRect b{X + k.x * u + gap, Y + k.y * u + gap, k.w * u - 2 * gap, k.h * u - 2 * gap};
        const float r = std::min(b.w, b.h) * .2f;
        SDL_FRect face = b;
        if (k.tall) {
            const float in = .25f * u;
            g.round({b.x + in, b.y, b.w - in, b.h}, r, c);
            face.h = u - 2 * gap;
            g.round(face, r, c);
        } else g.round(b, r, c);
        if (check) check->parts.push_back({std::to_string(k.code), b, r});
        const Color ink = on ? Color{20, 22, 17} : mine ? Color{255, 255, 255} : look.off_ink;
        const float mx = face.x + face.w / 2, my = face.y + face.h / 2;
        if (const int way = way_of(k.code); way >= 0) { arrow(g, way, mx, my, std::min(face.w, face.h) * (k.h < 1 ? .27f : .2f), ink); continue; }
        const std::string t = k.code ? key_label(h.board, k.code) : "fn";
        float s = std::min(u * (t.size() > 2 && !(t[0] & 0x80) ? .34f : .43f), face.h * .62f);
        if (const float w = pen.width(t, s); w > face.w * .86f) s *= face.w * .86f / w;
        if (!mine && s < 6) continue;
        pen.put(t, mx - pen.width(t, s) / 2, my, s, ink, true, false);
    }
    // What they do: each with its keys, in the same colour
    float y = Y + (H + edge) * u + room;
    const auto lines = [&](const std::vector<Line>& part, float size, bool quiet) { for (auto& l : part) {
        const float cap = size * kCap;
        float x = a.x + (a.w - l.w) / 2;
        const float my = y + cap / 2;
        for (const auto* i : l.items) {
            for (int s : i->keys) {
                const bool on = down.count(s) > 0;
                const float w = cap_width(pen, h.board, s, size);
                const Color ink = on ? Color{20, 22, 17} : Color{255, 255, 255};
                g.round({x, y, w, cap}, cap * .22f, quiet && !on ? mix(guide_colour(i->colour, false), theme.back, .25f) : guide_colour(i->colour, on));
                if (const int way = way_of(s); way >= 0) arrow(g, way, x + w / 2, my, size * .36f, ink);
                else { const auto t = key_label(h.board, s); pen.put(t, x + (w - pen.width(t, size * kInCap)) / 2, my, size * kInCap, ink, true, true); }
                x += w + size * .16f;
            }
            x += size * .24f;
            pen.put(i->text, x, my, size, quiet ? theme.soft : theme.ink, false, true);
            x += pen.width(i->text, size) + size * 1.66f;
        }
        y += size * kStep;
    } };
    lines(game, size, false);
    y += size * .35f;
    lines(own, small, true);
}

// --- for tests ---------------------------------------------------------------------

std::string key_helper_problems(const KeyHelper& h, const Controls& c, const gw::GameInfo& g, const HelperCheck& k, SDL_FRect all, float least) {
    std::string bad;
    const auto drawn = [&](int s) { return std::any_of(k.parts.begin(), k.parts.end(), [&](const HelperCheck::Part& p) { return p.what == std::to_string(s); }); };
    const auto listed = [&](int s) { for (auto* v : {&h.game, &h.app}) for (auto& i : *v) if (std::count(i.keys.begin(), i.keys.end(), s)) return i.text; return std::string(); };
    size_t n = 0;
    for (auto& [slot, sources] : c.all(g, kKeys)) {
        const bool others = std::any_of(sources.begin(), sources.end(), [](int s) { return !on_pad(s); });
        for (int s : sources) {
            if (others && on_pad(s)) continue;
            if (slot == kSlotSwap && !h.uses.count(s)) continue; // one display
            const auto u = h.uses.find(s);
            if (u == h.uses.end()) { bad += "\n    nothing at " + key_label(h.board, s); continue; }
            n++;
            const std::string is = slot_name(g, slot);
            if (slot == kSlotMenu ? u->second.text != "Menu and pause" : u->second.text.size() < is.size() || u->second.text.substr(u->second.text.size() - is.size()) != is) bad += "\n    " + key_label(h.board, s) + " says " + u->second.text + ", not " + is;
            if (listed(s).empty()) bad += "\n    not in the list: " + key_label(h.board, s);
            if (!drawn(s) && !(s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F12)) bad += "\n    not on the keyboard: " + key_label(h.board, s);
        }
    }
    for (auto& [s, u] : h.uses) if (u.colour >= 0) { if (key_label(h.board, s).empty()) bad += "\n    no label: " + std::to_string(s); if (n) n--; }
    if (listed(SDL_SCANCODE_ESCAPE) != "Menu and pause") bad += "\n    Esc does not say what it does";
    for (int s : {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT}) if (!drawn(s)) bad += "\n    an arrow is missing";
    for (auto& i : h.game) for (auto& o : h.game) if (&i < &o && i.colour == o.colour && i.colour != kGuideQuiet && (i.text.compare(0, 7, "Player ") != 0 || i.text.substr(std::min<size_t>(10, i.text.size())) != o.text.substr(std::min<size_t>(10, o.text.size())))) bad += "\n    one colour: " + i.text + " and " + o.text;
    const auto over = [](SDL_FRect a, SDL_FRect b) { return a.x + 1 < b.x + b.w && b.x + 1 < a.x + a.w && a.y + 1 < b.y + b.h && b.y + 1 < a.y + a.h; };
    const auto outside = [&](SDL_FRect b) { return b.x < all.x - .5f || b.y < all.y - .5f || b.x + b.w > all.x + all.w + .5f || b.y + b.h > all.y + all.h + .5f; };
    if (outside(k.body)) bad += "\n    the keyboard is cut off";
    for (size_t i = 0; i < k.text.size(); i++) {
        if (outside(k.text[i].box)) bad += "\n    cut off: " + k.text[i].what;
        if (over(k.text[i].box, k.body)) bad += "\n    on the keyboard: " + k.text[i].what;
        for (size_t j = i + 1; j < k.text.size(); j++) if (over(k.text[i].box, k.text[j].box)) bad += "\n    " + k.text[i].what + " over " + k.text[j].what;
    }
    for (size_t i = 0; i < k.parts.size(); i++) for (size_t j = i + 1; j < k.parts.size(); j++) if (over(k.parts[i].box, k.parts[j].box)) {
        const bool enter = k.parts[i].what == std::to_string(SDL_SCANCODE_RETURN) || k.parts[j].what == std::to_string(SDL_SCANCODE_RETURN); // its box is that of both its halves
        if (!enter || h.board.shape == Keyboard::Shape::Ansi) bad += "\n    keys " + k.parts[i].what + " and " + k.parts[j].what + " overlap";
    }
    if (k.unit * .43f < least * .45f) bad += "\n    keys only " + std::to_string(int(k.unit)) + " wide";
    if (k.smallest < least * kGuideSmall * .98f) bad += "\n    smallest text " + std::to_string(int(k.smallest * 100 / least)) + "% of what it should be";
    return bad;
}

void mix_keys(Controls& c, const gw::GameInfo& g, int round) {
    static const int to[3][8] = {
        {SDL_SCANCODE_LSHIFT, SDL_SCANCODE_Z, SDL_SCANCODE_M, SDL_SCANCODE_NONUSBACKSLASH, SDL_SCANCODE_RALT, SDL_SCANCODE_LGUI, SDL_SCANCODE_Y, SDL_SCANCODE_Q},
        {SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_5, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_KP_0, SDL_SCANCODE_HOME, SDL_SCANCODE_DELETE, SDL_SCANCODE_F5, SDL_SCANCODE_SEMICOLON},
        {SDL_SCANCODE_BACKSLASH, SDL_SCANCODE_GRAVE, SDL_SCANCODE_RCTRL, SDL_SCANCODE_F13, SDL_SCANCODE_L, SDL_SCANCODE_MINUS, SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_CAPSLOCK}};
    int i = 0;
    for (int s : slots_of(g)) if (i < 8) c.assign(g, true, kKeys, s, to[round - 1][i++]);
}

} // namespace ui
