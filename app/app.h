#pragma once
#include "platform.h"
#include "controls.h"
#include "helper.h"
#include "keyboard.h"
#include "game.h"
#include "face.h"
#include "import.h"
#include "runner.h"
#include "second.h"
#include "update.h"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace ui {

// Colours of the app itself, after a Game & Watch LCD: grey-green glass, near-black segments. Artwork and LCDs are never tinted by these.
struct Palette { Color ink, soft, back, raised, sunken, alert, edge; };
constexpr Palette kLight{{32, 35, 28}, {66, 71, 59}, {201, 206, 192}, {214, 218, 206}, {184, 190, 174}, {152, 24, 33}, {20, 22, 17, 95}};
constexpr Palette kDark{{228, 233, 220}, {163, 171, 153}, {27, 30, 25}, {45, 50, 42}, {57, 63, 53}, {255, 138, 122}, {196, 204, 186, 120}};
inline Palette theme = kLight;
enum class Mode { System, Light, Dark };

struct Entry {
    const gw::GameInfo* info;
    std::string rom, art;
    Texture thumb;                 // premultiplied
    Halo halo;
    SDL_FRect unit{0, 0, 1, 1};    // where the unit is in that picture, as fractions of it
    bool thumb_wanted = false, thumb_failed = false; // being made; cannot be
    bool thumb_read = false, thumb_known = false;    // looked for on disk; and that is done
    bool thumb_checked = false, thumb_stale = false; // compared with the files it was made from; those have changed since
    std::string error;
};

// One or two threads for library work (low priority, so it never swamps the machine) and one for opening games.
class Worker {
public:
    explicit Worker(bool foreground, int threads = 1);
    int threads() const { return int(t_.size()); }
    ~Worker();
    void post(std::function<void()> job, bool urgent = false);
    void clear(); // forget jobs that have not started
    void hold(bool on); // start no more jobs for now
private:
    void loop();
    std::mutex m_;
    std::condition_variable cv_;
    std::deque<std::function<void()>> jobs_;
    bool quit_ = false, hold_ = false, foreground_;
    std::vector<std::thread> t_;
};

// A renderer that draws into memory, for the loader's thread only: to write on surfaces. It is made and ended while that thread is not running.
class Away {
public:
    Away();
    ~Away();
    SDL_Renderer* r() const { return r_; }
    Gfx* g() const { return g_.get(); }
private:
    SDL_Surface* surface_;
    SDL_Renderer* r_;
    std::unique_ptr<Gfx> g_;
};
std::string file_stamp(const std::string& path); // name, size and time

struct UpdateLink;
#ifdef __ANDROID__
#define GW_BACK_KEY true
#else
#define GW_BACK_KEY false
#endif
constexpr const char* kVersion = GW_VERSION; // version.txt

struct App {
    SDL_Window* window = nullptr;
    SDL_Renderer* r = nullptr;
    std::unique_ptr<Gfx> g;
    float s = 1;                   // pixels per UI point
    float w = 0, h = 0;            // size in pixels of what is drawn on: the window, or the second display while that is drawn
    float window_w = 0, window_h = 0, window_s = 1;
    std::string pref;
    bool set_clocks = true;        // the games' clocks are kept at local time
    int test_time = -1;            // for tests: seconds after midnight at the start
    bool in_test = false;
    bool follow_clock() const { return set_clocks && (!in_test || test_time >= 0); } // pictures for tests stay the same all day
    bool timing = false;           // --timing: report load times, slow frames and the state of the sound
    int stall = 0;                 // --stall: hold up drawing for this many ms every 2 s, to test the sound
    uint32_t back = 0;             // --back RRGGBB: background for --render
    std::FILE* tap = nullptr;      // --tap: a copy of the sound as sent to the sound card (raw 32-bit floats)
    void mark(const char* what) const { if (timing) SDL_Log("%6llu ms  %s", (unsigned long long)SDL_GetTicks(), what); }

    // settings
    std::vector<std::string> folders;
    float volume = .7f;
    float ghost = .04f;
    Mode mode = Mode::System;      // light or dark
    bool mode_fixed = false;       // --theme: for this run only
    void system_mode();
    void apply_mode();             // also when the system changes
    void next_mode(int way = 1);
    bool dark() const { return theme.back.r < 128; }
    void toggle_mode();            // the other of light and dark, whatever it was chosen by
    bool mode_button(const SDL_FRect& b, bool on); // a sun or moon for that; returns whether it was pressed
#ifdef GW_MOBILE
    bool show_keys = false;        // the device has real buttons
#else
    bool show_keys = true;
#endif
    bool split_keys = true;        // the same for fold-out games with one screen on each display: below the lower one, whatever is connected
    enum class TouchLook : uint8_t { Unit, Plain }; // as on the unit, from the artwork, or drawn by the app in the same places
    TouchLook touch_look = TouchLook::Unit;
    bool back_key = GW_BACK_KEY;   // there is a Back key, which opens the menu of a game; --back-key: as if
    bool as_touch = false;         // --touch: as on a phone
#ifdef GW_MOBILE
    bool handheld() const { return true; }
#else
    bool handheld() const { return as_touch; }
#endif
    std::vector<SDL_FRect> cuts;   // parts of the window that the camera takes away; Android
    float corner = 0;              // radius of the display's round corners
    struct Turned { float w, h; std::vector<SDL_FRect> cuts; };
    std::vector<Turned> turned;    // what the window will be when a phone or tablet is turned, as far as that is known
    // whole: the window, in pixels; safe: what the camera and the system leave of it, the same as the window where that is not taken off
    static std::vector<Turned> turns(float whole_w, float whole_h, SDL_FRect safe, const std::vector<SDL_FRect>& cuts, float point);
    bool fingers() const;          // there is nothing else to play with
    enum class Tour : uint8_t { None, Art, Look, Below, Menu }; // after the games were found
    Tour tour = Tour::None;        // the page of the first start to go on with
    std::set<std::string> own_labels; // games that show the labels in the language of the unit, not in English
    bool guide[2];                 // a row with the names of the buttons, with one display and with two; only on computers
    bool black = true;             // black around the game; otherwise the colour of the app
    // What is shown where. There are four kinds: games with one screen and with two, each on two displays (0, 1) and on one (2, 3).
    enum class Beside : uint8_t { Buttons = 1, Black, Device, Apps }; // what the other display shows of a game that is all on one. Device: only with the LCD alone there. Apps: it is left to the system, whatever `place` says
    enum class Place : uint8_t { Best, Stacked, Side, Split }; // fold-out games: both LCDs on the first display, or one on each. Best: only in files up to 0.0.8, never chosen
    struct Layout {
        bool device = true;        // the whole unit, or just its LCDs
        bool fill = false;         // two halves: each as large as its display allows, not the same size
        Beside beside = Beside::Buttons;
        Place place = Place::Split;
        bool around = false;       // the rest of the unit around the LCDs, as far as the display reaches
        int size = 0;              // one LCD on one display held sideways: 1 large, 2 small, 0 as it suits the game
        bool operator==(const Layout& o) const { return device == o.device && fill == o.fill && beside == o.beside && place == o.place && around == o.around && size == o.size; }
    };
    Layout usual[4];               // device, around and beside are the same for both kinds with as many displays
    void set_usual(int kind, const Layout& l);
    // The choice "Bottom screen" for games of a kind with two displays (0, 1), which is made of `beside` and `place`
    enum class Below : uint8_t { Lower, Buttons, Device, Black, Apps }; // Lower: the lower screen of a fold-out unit
    static Below below(int kind, const Layout& l);
    static Layout with_below(int kind, Layout l, Below b);
    int own_layouts() const;       // how many games keep their own, with as many displays as now
    std::map<std::string, int> players;    // games for two at once: 1 after Game A, 2 after Game B, as in the saved game
    std::map<std::string, Layout> layouts; // "GAME/KIND", for games that differ
    std::set<std::string> noted;   // ROM files whose oddity the user has been told about
    float match = 1;               // correction for the size of the lower half
    bool swap[2] = {false, false}; // dual screen: exchange the two displays. Both the same since 0.0.8
    bool swapped(int kind) const { return kind < 2 && swap[kind]; }
    int starts = 0;                // how often a game was started; the hint how to do it goes after a few
    Controls controls;
    void save_controls() const { controls.save(pref + "controls.txt"); }
    bool started = false;
    SDL_JoystickID last_pad = 0;   // the controller used last; 0 after a key
    static bool real_pad(SDL_JoystickID id); // Android calls anything with arrow keys a controller, even a fingerprint sensor
    mutable SDL_JoystickID helper_last_ = 0;
    bool keys_last = false;        // a key was pressed after the last button of a controller
    bool keys_guide() const { return !handheld() && (keys_last || !helper_pad()); } // the guide is about the keyboard
    bool guide_there() const { return keys_guide() || helper_pad(); }
    SDL_JoystickID helper_pad() const; // the controller the helper is about; 0: none that has what it takes, so no helper
    enum class AtStart : uint8_t { First, Always, Never }; // the names of the buttons when a game starts: once for each game
    AtStart at_start = AtStart::First;
    int start_shuts = 0;           // after this many seconds; 0: not by itself
    std::set<std::string> start_shown; // the games that had it
    bool has_pad() const;          // a real one is connected, or whatever was used last served as one
    SDL_Gamepad* pad() const { return last_pad ? SDL_GetGamepadFromID(last_pad) : nullptr; }
    std::map<std::string, std::string> views; // per game
    std::string last_game;
    bool handed = false;           // the open game was started by another app, and closing it goes back there

    // New versions (updates.cpp)
    bool update_auto = true;       // look for one once a day
    int64_t update_last = 0;       // when that was, in seconds since 1970
    std::string update_skip;       // the user does not want this one
    bool update_busy = false, update_tried = false, update_waiting = false;
    update::Release update_found;
    std::shared_ptr<UpdateLink> update_link; // null: never look (tests, command line)
    std::function<void()> save_game; // set while a game is open
    void updates_start();
    void updates_stop();
    void updates_tick();
    void check_updates(bool asked);
    void update_panel(bool own_accord);
    void update_download();
    void load_settings();
    void save_settings();

    // library
    std::vector<Entry> games;
    std::string message;           // shown until the next action
    bool scanning = false;         // looking through the folders
    std::string notice;            // the same for the play screen, which shows it once
    float message_time = 0;
    void say(const std::string& text) { message = notice = text; message_time = 0; }
    void toast();          // draws the message along the bottom of the library
    void add_folder(const std::string& path);
    void remove_folder(const std::string& path); // from the list; the files stay
    using Found = std::map<std::string, std::pair<std::string, std::string>>; // id -> ROM zip, artwork zip
    static Found scan(const std::vector<std::string>& folders);
    void rescan() { set_games(scan(folders)); }
    void rescan_later(size_t before, bool announce); // off the main thread
    void set_games(const Found& f, bool force = false);

    // Artwork the user imported. The newest pack that can be reached wins over whatever the folders hold.
    std::map<std::string, std::vector<std::string>> packs; // game -> packs, oldest first; "@art/..." is a copy in the app's folder
    std::map<std::string, std::string> extra_art; // --artwork: for this run, before what the folders hold
    std::string art_for(const std::string& id, const std::string& scanned) const;
    std::string own_path(const std::string& p) const { return p.rfind("@art/", 0) == 0 ? pref + p.substr(1) : p; }
    void load_packs();
    void save_packs();
    void use_pack(const std::string& id, const std::string& path);
    bool undo_art(const std::string& id); // back to the pack before, or to what the folders hold
    void start_import(std::vector<Source> chosen, const std::string& game = "");
    void import_done(const ImportReport& r);
    void dropped(const std::vector<std::string>& paths);
    std::deque<Source> asks;       // packs waiting for the user to say which game they are for
    void answer(const std::string& game); // "": skip it
    bool importing = false;
    std::atomic<bool> stop{false};

    // A box with a few choices over the current screen
    // The last choice does nothing (Cancel, Close, Later): Back takes it, and a tap outside unless the panel `stays`.
    std::shared_ptr<class Logo> logo;
    struct Panel { std::string title; std::vector<std::string> lines; std::vector<std::pair<std::string, std::function<void()>>> choices; int sel = 0; bool stays = false; int id = 0; bool logo = false; bool erases = false; std::string text = {}; }; // text: long, to scroll through; erases: the question of the ACL button, for the tests
    std::unique_ptr<Panel> panel;
    void licences();
    void read_panel();             // draws one with a long text
    std::shared_ptr<struct Reading> reading;
    // Text that ought to fit; what had to be cut is noted for the tests
    std::string whole(const std::string& t, float size, float room, Weight w = Weight::Medium) { auto v = g->fit(t, size, room, w); if (in_test && v != t) cut.insert(t); return v; }
    std::set<std::string> cut;
    void open_panel(Panel p) { panel = std::make_unique<Panel>(std::move(p)); panel->id = ++modals; second_dirty = true; }
    void art_panel(const Entry* playing); // where to import from; null in the library
    bool panel_event(const SDL_Event& e); // true: used up
    void with_panel(const std::function<void()>& draw); // draws the screen, then the box
    void leave_panel();            // a tap outside
    void load_index();             // the last scan, so the library appears at once
    Found known;
    Entry* entry(const std::string& id);
    // The pictures of the list. Each keeps a note of the files it was made from, and is made again when those change.
    struct Pixels { std::vector<uint8_t> rgba; int w = 0, h = 0; };
    void thumbs_tick(const std::vector<int>& near); // in the library, once per round; near: games in view, which come first
    Pixels make_thumb(GameData&& d); // renders the unit; empty when it cannot
    void show_thumb(Entry& e, const Pixels& px);
    std::string thumb_note(const gw::GameInfo& g) const { return pref + "thumbs/" + g.id + ".txt"; }
    std::deque<std::pair<std::string, Pixels>> thumbs_read_; // from disk, to be put on the screen a few at a time
    int thumbs_making_ = 0;
    bool thumbs_busy() const { return thumbs_making_ > 0; }
    std::string thumb_path(const gw::GameInfo& g) const { return pref + "thumbs/" + g.id + ".png"; }
    std::string state_path(const gw::GameInfo& g) const { return pref + "states/" + g.id + ".sav"; }

    // finished background work, run on the main thread
    std::mutex done_m;
    std::vector<std::function<void()>> done;
    void finish(std::function<void()> f) { std::lock_guard<std::mutex> l(done_m); done.push_back(std::move(f)); }
    void run_finished();
    std::shared_ptr<void> ahead;   // see PlayScreen::prepare()
    std::unique_ptr<Away> away;    // before the loader, so that it ends after it
    std::unique_ptr<Worker> worker, importer, loader; // the loader hands things to the importer: it ends first

    // pointer, in pixels
    float mx = -1, my = -1;
    bool clicked = false;          // left button went down, or a finger tapped, this frame
    bool pressed = false;          // left button or finger is down
    void touch(int id, int phase, float x, float y, int page, uint64_t at = 0); // window or second display, whichever is current; at: when, in nanoseconds
    // The last press on each display, as lists follow it (see Scroller)
    struct Drag { int number = 0, page = -1; bool down = false, far = false, mouse = false; float x = 0, y = 0, now = 0, speed = 0; std::vector<std::pair<uint64_t, float>> way; };
    Drag drags[2];
    void drag(int phase, float x, float y, int page, uint64_t at, bool mouse); // far: it was more than a tap; speed: at which it was lifted
    // One rule for every press: a finger or the mouse can only do something on the page that was on the screen when it came
    // down. What opens or closes a page has done its work with that, however long it stays, and a second contact at the
    // same place right after counts as part of it: fingers bounce. Fingers are numbered as for PlayScreen::pointer().
    std::function<std::string()> where; // names what presses go to now
    int page();                    // its number, a new one with every change
    int arrives(int display, int id, int phase, float x, float y); // for each press as it comes in; the page it belongs to
    bool counts(int id) { const auto f = fingers_.find(id); return f == fingers_.end() || f->second == page(); }
    void settle();                 // once per round: lets go of a press whose page is gone
    void page_drawn_at(int p) { if (shown_ != p) { shown_ = p; shown_at_ = SDL_GetTicksNS(); } } // p: as it was before it was drawn
    bool page_waits() { return shown_ != page(); } // not on the screen yet
    int page_ = 0, shown_ = -1, click_page_ = -1;
    uint64_t shown_at_ = 0;
    std::string page_name_;
    std::map<int, int> fingers_;   // the page of each press
    struct Last { int page = -1; float x = 0, y = 0; uint64_t at = 0; } last_[2]; // the press before, per display
    Last up_[2];                   // where and when a finger was lifted there
    bool bounced_[2] = {false, false};
    int lead_[2] = {-1, -1};       // the finger that moves the pointer: the one that came last
    // What lies over the screen now. A press that begins and ends outside it, on either display, closes it.
    struct Modal { int id = 0, display = 0; SDL_FRect box{}; } modal;
    int modals = 0;                // numbers given so far
    int drawing = 0;               // which display is current: 0 the window, 1 the second
    int dismissed = 0;             // the one that was left this way; the main loop closes it
    void covers(int id, const SDL_FRect& box) { modal = {id, drawing, box}; }
    void press_begins();
    void press_ends();
    int outside_[2] = {0, 0};
    float touch_x = 0, touch_y = 0;
    bool hover(const SDL_FRect& b) const { return mx >= b.x && mx < b.x + b.w && my >= b.y && my < b.y + b.h; }
    bool button(const SDL_FRect& b, const std::string& label, bool on = false, float size = 15);

    // The window is drawn again only when something may have changed: for a few frames after redraw(), since what is
    // drawn also reacts to the pointer, and when tick() of the current screen says so.
    std::atomic<int> redraws{3};
    void redraw(int frames = 3) { if (redraws < frames) redraws = frames; }

    // Second display. poll_second() once per frame, then draw_second() if it needs a new picture.
    SecondInfo second;
    std::vector<Touch> second_events;
    bool second_dirty = true;
    bool let_go = false;           // the second display is left to the system: other apps can be there
    void leave_second(bool on);
    bool two() const { return second.w > 0 || second.there_w > 0; } // there is a second display, in use or not
    bool dual() const { return second.w > 0 && !let_go; }
    // The library's page there appears in three steps, with the end of the start screen: seconds since then, below 0: not yet
    static constexpr float kStep = .12f, kStepFade = .15f, kPageIn = 2 * kStep + kStepFade;
    float page_in = kPageIn;
    void poll_second();
    void draw_second(const std::function<void()>& draw);
};

// --- shared by the menu of a game and the settings of the library (settings.cpp) ---

// Do: happens at once. Open: another page or box. Turn: goes through its values, around the end. Steps: a number with - and +.
struct Row {
    enum Kind { Do, Open, Turn, Steps };
    Icon icon = Icon::None;
    std::string text, value;
    std::function<void(int)> act;  // 1 or, for Turn and Steps, -1
    Kind kind = Do;
    std::string group;             // the title over the first row of each
    std::function<void(SDL_FRect, Color)> sign; // a drawing in place of the symbol
};

// What every list scrolls with. It follows the finger, runs on when that is lifted while moving, and is caught by the next
// touch, which then presses nothing. All by the clock, whatever the number of pictures drawn.
class Scroller {
public:
    float at = 0;                  // the first line that is shown, in pixels
    void to(float y) { at = y; speed_ = 0; goal_ = -1; }
    void by(float d) { speed_ = 0; goal_ = std::max(0.f, (goal_ >= 0 ? goal_ : at) + d); last_ = 0; } // glides there
    void show(float from, float to) { speed_ = 0; const float g = std::clamp(goal_ >= 0 ? goal_ : at, std::min(from, to), to); if (g != at) goal_ = std::max(0.f, g); else goal_ = -1; }
    bool moving() const { return speed_ != 0 || goal_ >= 0; }
    bool held() const { return held_; }
    // Once per picture, before the rows are drawn. most: how far it goes. mouse: it can be dragged with it, too.
    void step(App& a, float top, float view, float most, bool mouse = true);
private:
    float speed_ = 0, goal_ = -1, from_ = 0;
    int press_ = 0;                // the number of the last press, see App::Drag
    bool held_ = false, caught_ = false;
    uint64_t last_ = 0;
};

// A box with rows to choose from.
struct RowList {
    int sel = 0;
    std::string on;                // the text of that row, which it follows when others come and go
    Scroller scroll;
    std::function<void(SDL_FRect)> drawing; // above the rows, or beside them where that is too high
    bool reveal = false;
    bool aside = false;            // not in the middle
    int id = 0;                    // see App::Modal
    // Draws it; returns the row that was pressed, or -1. way: what to call it with; 0: only choose it
    int frame(App& a, const std::string& title, const std::string& beside, bool pause, const std::vector<Row>& rows, int& way);
    void follow(const std::vector<Row>& rows);
    void select(const std::vector<Row>& rows, int i) { sel = i; on = i >= 0 && i < int(rows.size()) ? rows[size_t(i)].text : ""; }
    void move(const std::vector<Row>& rows, int by) { follow(rows); const int n = int(rows.size()); select(rows, (sel + by + n) % n); reveal = true; }
};

// The page "Screens & touch" (screens.cpp). kind: see App::usual; lcds: of the game
struct Screens {
    int kind, lcds;
    bool swapped;
    App::Layout now;               // as chosen; shown_layout() is what comes of it
    std::function<void(const App::Layout&)> set;
    bool across = false;           // its two screens are side by side on the unit
    bool wide = false;             // the display is held sideways
    bool one_wide() const { return kind == 3 && !across && wide; } // both screens of a fold-out unit are on it, in one of two ways
    int pair = -1;                 // with two displays: the kind of this game there, 0 or 1, also while only one is in use
    App::Layout other{};           // and its layout
    std::function<void(App::Below)> choose;
    App::Below below() const { return App::below(pair, other); }
    bool framed = true;            // there is room for the unit around the screen: not between buttons to touch
    bool sizes = false;            // held sideways, between buttons to touch: its one screen can be large or small
    int size = 0;                  // and is: 1 large, 2 small, 0 not the same for all games
    bool in_split() const { return kind == 1 && now.beside != App::Beside::Apps && shown_place() == App::Place::Split; }
    bool lcd_split() const { return in_split() && !now.device; } // only the lower screen there, with room below it
    App::Place shown_place() const { return now.device && now.place == App::Place::Side ? App::Place::Stacked : now.place; }
};
// Which of the rows about buttons to touch would change something
struct TouchRows { bool style = false, show = false, names = false; };
TouchRows touch_rows(const App& a, const Screens& p, bool touch);
App::Layout shown_layout(App::Layout l);
std::vector<App::Layout> game_layouts(const Screens& p);
std::string game_name(const Screens& p, const App::Layout& l);
void next_game_layout(Screens& p, int way);
void screens_rows(App& a, std::vector<Row>& r, const Screens& p, const Screens* folds, TouchRows touch, const std::function<void()>& swap, const std::vector<Row>& more = {}); // folds: for the group of the two-screen games; more: go with the picture
void screens_drawing(App& a, const Screens& p, SDL_FRect area);
Row volume_row(App& a);
Row theme_row(App& a);
Row hints_row(App& a);
Row helper_row(App& a);
Row helper_shuts_row(App& a);
void next_letters(App& a); // on the controller in use, see Letters
Row touch_row(App& a, bool split = false);
Row style_row(App& a);
Row unlit_row(App& a);
Row updates_row(App& a);
Row check_row(App& a);
Row start_row(App& a); // how other apps start a game
Row about_row(App& a);
std::string test_rows(RowList& list, const std::function<std::vector<Row>()>& rows, const std::function<void(int)>& sideways); // for tests: right and left again on each

// The screen for changing the controls, of one game or of all.
class ControlsEditor {
public:
    explicit ControlsEditor(App& a) : a_(a) {}
    bool open = false, only_this = false, reveal = false;
    int sel = 0, cols = 1;
    float waiting = 0;
    Scroller scroll;
    std::string note;
    std::function<void()> try_buttons;    // opens the drawing, in a game
    void start(const gw::GameInfo* game); // null: all games
    bool event(const SDL_Event& e);       // true: used up
    void press(Device d, int src, SDL_JoystickID id);
    bool tick(float dt);
    void frame();
    bool leave();                         // a tap outside; false: it only ended the waiting for a key
private:
    std::vector<int> rows() const;
    const std::vector<int> sources(Device d, int slot) const;
    enum class Foot { Which, Standard, Show, Done }; // the buttons below
    std::vector<Foot> feet() const;
    void pick(int i);
    void close();
    App& a_;
    const gw::GameInfo* game_ = nullptr;
    bool general_ = false;
    int id_ = 0;
};

class PlayScreen;
class LibraryScreen {
public:
    explicit LibraryScreen(App& a);
    ~LibraryScreen();
    App::Tour touring() const;     // the page of the first start that is open, see tour.cpp
    bool tour_back() const;        // Back goes to the page before
    std::string tour_test() const;
    std::string opened;            // set when the user picks a game
    void rested() { rest_ = 0; rest_on_.clear(); } // the game highlighted may be prepared again
    void event(const SDL_Event& e);
    bool tick(float dt);           // time passes; returns whether there is something new to draw
    void frame(float dt);
    void second_frame();           // the selected game, large
    bool settings_open() const { return open_ || edit_.open; }
    bool editing() const { return edit_.open; }
    void leave();                  // a tap outside the settings
    std::string page() const;      // see App::where
    std::string where() const;     // for tests: what is open
    float scrolled() const { return edit_.open ? edit_.scroll.at : open_ ? list_.scroll.at : scroll_.at; } // for tests
    std::string helper_test(const std::string& folder);
    std::string menu_test();       // for tests: every row of every page, there and back
private:
    enum class Page { Main, Screens, Folders };
    Screens screens(bool two);     // for all games of a kind
    std::vector<Row> rows();
    void go(Page p, int sel = 0);
    void back();
    void act(int row, int way);
    void settings_event(int key);  // a gamepad button
    void settings_frame();
    void library_frame(float dt);
    void open_settings();
    float settings_width() const;
    void head_buttons(float right, float y);
    bool open_ = false;
    enum class Head { None, Mode, Settings } head_ = Head::None; // the button at the top that has the focus
    Page page_ = Page::Main;
    RowList list_;
    std::string note_;
    std::set<int> pushed_;         // directions of sticks
    std::vector<int> visible() const;
    std::vector<int> near_;        // games in view
    void welcome();
    // The first start (tour.cpp)
    struct Text;
    struct Shot { Texture t; int w = 0, h = 0; SDL_FRect menu{}; bool done = false; }; // menu: where its button is, as fractions
    struct Item { SDL_FRect box; int id; std::string name; }; // 1 the big button, 2 the small one, 3 Skip, from 10 on the choices
    bool with_art() const;
    bool by_touch() const;         // fingers on one display are all there is to play with
    std::vector<App::Tour> tour_pages() const;
    std::vector<App::Below> tour_below() const;
    void tour_go(App::Tour p);
    void tour_step(int by);
    void tour_go_again() { tour_again_ = App::Tour::Look; tour_at_ = -1; a_.clicked = false; a_.second_dirty = true; a_.redraw(); }
    int tour_choices() const;
    int tour_now() const;
    void tour_choose(int i);
    bool tour_tick();
    void tour_frame();
    void tour_event(const SDL_Event& e);
    void tour_page(const Text& p, const std::function<void(SDL_FRect)>& body, float most); // most: height of the body
    void tour_item(SDL_FRect b, const std::string& name, int id, const std::function<void(SDL_FRect, bool)>& draw);
    void tour_word(SDL_FRect b, const std::string& t, int id);
    void tour_cards(SDL_FRect a, float shape, const std::vector<std::string>& names, int now, const std::function<void(int, SDL_FRect)>& draw);
    void shot(int i, SDL_FRect b);
    App::Tour tour_again_ = App::Tour::None, tour_was_ = App::Tour::None; // again: opened from the settings
    std::unique_ptr<PlayScreen> model_; // the game in the pictures
    std::vector<Shot> shots_;
    std::string shots_for_;
    uint64_t shot_time_ = 0;
    std::vector<Item> tour_items_;
    int tour_at_ = -1, tour_did_ = 0; // the item with the focus, -1: the big button; what was pressed
    bool tour_keys_ = false, tour_added_ = false; // keys or a controller were used last; artwork was imported here
    App& a_;
    ControlsEditor edit_{a_};
    std::string search_;
    int sel_ = 0, cols_ = 1;
    std::string rest_on_;          // the game that has been highlighted
    float rest_ = 0;               // for so long; -1: that is prepared
    std::vector<std::pair<SDL_FRect, std::string>> cards_; // on the display
    std::string hot_, aim_;        // the game under the mouse; the one that a finger went down on
    bool by_mouse_ = false, by_finger_ = false; // what was used last
    int sel_was_ = 0;
    Scroller scroll_;
    struct { float w = 0, h = 0, row = 0, view = 0, at = -1, rel = 0; int cols = 1, game = 0; } place_; // the list as last drawn, and the game that keeps its height when the display is turned
    bool reveal_ = false;
    bool ready_ = false;
    HelperCheck* check_ = nullptr; // while testing
    std::string shown_;            // what the second display shows
};

class PlayScreen {
public:
    PlayScreen(App& a, const Entry& e, bool model = false); // model: only for pictures of it; nothing runs, sounds or is saved
    int pose();                    // brings a model up to date with what is chosen: 1 done, 0 not yet, -1 it cannot be shown
    Texture picture(int display, bool button, int& w, int& h, SDL_FRect& menu); // half as large as on that display
    std::string menu_where() const; // for tests: open or closed, and where its button is
    int menu_display_now() const { return menu_display(); }
    ~PlayScreen();
    // Reads a game before it is opened, in the background: the one highlighted in the library. One at a time.
    static void prepare(App& a, const Entry& e);
    static void forget(App& a);    // stops that, and gives its memory back
    void slim(bool pictures = true); // little memory: frees what can be made again; false: only the copies in memory
    bool closed = false, left = false; // left: with "Exit game" in a game from outside, so back to where it was started from
    bool is(const gw::GameInfo* g) const { return game_.info == g; }
    bool broken() const { return !error_.empty(); } // could not be opened
    void event(const SDL_Event& e);
    bool tick(float dt);           // time passes; returns whether there is something new to draw
    void frame();
    void save_state();
    bool lets_go() const { return below() == App::Below::Apps; } // of the second display
    bool lying() const;
    bool full_height() const { return tall_device() || (kind() >= 2 && !layout().device && a_.handheld() && a_.w > a_.h); }
    Color surround() const { return a_.black && come_ > .5f ? Color{0, 0, 0} : theme.back; }
    std::string spots() const;
    std::string bodies() const;
    std::string sizes() const;     // how large the buttons of the device controller are, in mm
    std::string held_test();       // for tests: what each held button changes on the device controller besides itself
    std::string input_test();      // for tests: every standard key and button, with virtual controllers through SDL's own path
    std::string touch_test();      // for tests: presses every button there is to touch
    std::string helper_test();
    std::string versions_test();   // for tests
    std::string around_test();     // for tests: with the unit around the LCD, whether there is just one picture of the LCD
    std::string menu_test();       // for tests: every row of every page, there and back
    std::string page() const;      // see App::where
    bool menu_key(const SDL_Event& e); // Back, Escape or whatever is set for the menu: opens it, and closes it from any page
    bool panel_key(const SDL_Event& e); // the same while a question is open: that is a No
    bool in_menu() const { return paused(); }
    void leave();                  // a tap outside the menu
    float scrolled() const { return edit_.open ? edit_.scroll.at : menu_.list.scroll.at; } // for tests
    std::string where() const;     // for tests: what is open, and what is held down
private:
    // input
    void set(int input, int source, bool down);
    void release_all();
    bool source(Device d, int src, int player, bool down);
    void players(int n);
    void pad(SDL_JoystickID id, int src, bool down);
    void pointer(int id, float x, float y, bool down, bool first = false); // first: it has just come down
    void rest();                   // pause or go on
    bool paused() const { return menu_.open || edit_.open || start_.open || bool(a_.panel); }

    // the names of the buttons before the game begins, on the main display (play.cpp)
    struct { bool open = false, show = false, keys = false; float left = 0; std::set<int> down; } start_; // left: seconds until it closes by itself; show: opened from the menu, to try the buttons (down)
    void start_open();
    void start_close();
    HelperCheck* check_ = nullptr; // while testing
    bool start_event(const SDL_Event& e); // true: used up
    void start_frame();
    void show_buttons();
    bool show_event(const SDL_Event& e);
    SDL_FRect letters_box(float* size = nullptr) const; // in the controller guide: what is printed on the controller, to change it
    void helper_page(const std::string& below); // the name of the game and the drawing, on the display being drawn
    bool helper_beside() const;    // on the display without the menu while paused
    // The game's name on that page: as it is on the unit, from the artwork (pictures.cpp), as text where there is none. Its place stays empty until it is known.
    struct Sign { std::string art; std::shared_ptr<Flat> px; Texture t; bool known = false, asked = false; float seen = 0; } sign_;
    static std::shared_ptr<Flat> name_of(const std::string& dir, const gw::GameInfo* info, const std::string& art, const std::string& view, GameView* have);
    void ask_sign();
    bool sign_tick(float dt);

    // layouts (menu.cpp)
    // What is on the displays, all of it: another choice is taken over in one step, once its pictures are there (pictures.cpp)
    struct Look {
        int kind = 0;              // see App::usual
        App::Layout layout;
        bool swapped = false, touch[2] = {false, false}, pad = false, names = false, own = false; // touch: whether buttons to touch are needed, without and with the unit
        App::TouchLook style = App::TouchLook::Unit;
        int quality = 0;
        std::string art, screen, unit; // the artwork; the views chosen for the LCD and for the unit, empty: the usual ones
        bool operator==(const Look& o) const { return kind == o.kind && layout == o.layout && swapped == o.swapped && touch[0] == o.touch[0] && touch[1] == o.touch[1] && pad == o.pad && names == o.names && style == o.style && quality == o.quality && art == o.art && screen == o.screen && unit == o.unit && own == o.own; }
    } shown_;
    Look look_now() const;         // as chosen
    int kind() const { return shown_.kind; }
    App::Layout layout() const { return shown_.layout; }
    bool swapped() const { return shown_.swapped; }
    int kind_now() const;
    int pair_kind() const { return game_.info->layout == gw::Layout::Vertical; } // with two displays
    App::Layout pair_layout() const;
    App::Below below() const { return App::below(pair_kind(), pair_layout()); }
    void choose_below(App::Below b);
    std::string layout_key() const { return std::string(game_.info->id) + "/" + std::to_string(kind_now()); }
    void set_layout(const App::Layout& l); // for this game
    App::Layout usual_layout() const; // for games like this one
    App::Layout chosen_layout() const; // before shown_layout()
    Screens screens();
    void next_layout();
    void swap_screens();
    bool split() const { return kind() == 1 && layout().place == App::Place::Split; } // one half on each display
    bool unit_below() const { return kind() < 2 && !split() && layout().beside == App::Beside::Device; } // the LCD large, the whole unit on the other display
    void changed();                // something shown is different now
    void note(const std::string& text, float seconds = 1.6f);

    // the menu (menu.cpp)
    enum class Page { Main, Screens, Settings };
    struct { bool open = false; Page page = Page::Main; RowList list; std::string note; } menu_;
    std::vector<Row> menu_rows();
    void menu_open();
    void menu_close();
    void menu_go(Page p, const std::string& row = "");
    void menu_back();
    void menu_move(int by);
    void menu_act(int row, int way);
    void to_start();               // back to before a game was chosen
    float starting_ = -1;          // for how long that has been going on
    void reset();                  // the ACL button, after a question
    void ask_reset();
    void menu_press(int input);    // Time or Alarm
    bool menu_event(const SDL_Event& e);
    void menu_frame();
    void pause_sign(SDL_FRect area);
    void menu_button(float alpha);
    // On phones and handhelds the way into the menu is always there: among the buttons to touch, or in a corner of the lower display.
    int menu_display() const { return a_.dual() && !swapped() ? 1 : 0; }
    bool menu_among() const { return !a_.handheld() || !a_.dual() || menu_display() == 1; } // the buttons are on that display
    void menu_corner(int display);
    SDL_FRect free_corner(SDL_FRect& touch) const;
    std::vector<std::pair<int, SDL_FRect>> lcd_at_; // what the display being drawn shows of the LCDs: all of each one,
    std::vector<SDL_FRect> on_unit_;                // the unit's own buttons
    std::vector<SDL_FRect> unit_at_;                // and the unit
    void seen(const GameView& v, const gw::RectF& region, SDL_FRect box, bool buttons); // this part of the unit is drawn there
    void seen_lcd(const GameView& v, int screen, SDL_FRect box); // box: its opening
    struct { std::string key; SDL_FRect box, touch; } corner_at_[2]; // the same as before is not looked for again
    SDL_FRect menu_box() const { return {10 * a_.s, 10 * a_.s, 40 * a_.s, 36 * a_.s}; }

    // the names of the buttons (menu.cpp)
    struct Hint { std::string key, text; };
    std::vector<Hint> hints() const;
    struct Guide { std::vector<std::vector<Hint>> rows; float size = 0, height = 0; };
    Guide guide_under(float width, float scale, float height, float free) const; // under a picture; free: what that leaves anyway
    Guide guide_rows(const std::vector<Hint>& items, float size, float width, int most) const; // size 0: does not fit
    float names_dpi() const;       // of the display with the names or the buttons to touch; 0: not known
    float points(float pt, float least) const { return std::max(least, names_dpi() * pt / 72); }
    void draw_guide(const Guide& g, SDL_FRect area);
    bool guide_shown() const;

    // pictures
    struct Pic { // one view of the artwork
        std::string art, name, stamp, warning, fits; // fits: the view of the LCD that its openings were taken from
        bool screen = false, own = false, there = false; // own: see App::own_labels; there: on the display's renderer
        int quality = 0;
        std::shared_ptr<GameView> view, away; // away: the same for the loader's thread, which makes the surfaces from it
        Color colour[2]{{0, 0, 0, 255}, {0, 0, 0, 255}}; // of its finished surface, see Face::plain()
    };
    struct Need { bool screen = false, unit = false, pair = false; }; // pair: the unit is seen around the LCD, so both have to be the same version
    struct Names { std::string screen, unit; };
    struct Loaded;
    struct Have { std::string name; bool screen; int quality; std::shared_ptr<GameView> away; };
    struct Made { std::shared_ptr<Face> face; bool ok = false; SDL_FRect rest{}; std::string stamp; uint64_t used = 0; };
    struct Lcds { std::vector<gw::RectF> boxes; bool across = false, down = false; float gap = 0; std::vector<SDL_FRect> in(SDL_FRect area) const; }; // how the LCDs lie next to each other
    std::vector<std::shared_ptr<Pic>> pics_;
    std::shared_ptr<Pic> screen_pic_, unit_pic_; // those in use
    std::vector<gw::View> views_;  // all in the artwork,
    std::string views_of_;         // this one
    bool views_known_ = false;
    std::map<std::string, std::shared_ptr<Made>> made_; // surfaces, by all that they depend on
    uint64_t uses_ = 0;
    bool loading_ = false, making_ = false, probing_ = false;
    int missing_ = 0, missing_between_ = 0; // surfaces that were not there when probing; those that the game goes in between
    int news_ = 0, looks_ = 0;     // counts what arrived, and the changes of shown_
    std::string tried_;            // follow_choice() found something missing then,
    Look tried_for_;               // for this
    float fade_ = 1, around_fade_ = 1; // a surface that came later than the game appears softly; each on its own, so that one never takes the other away
    // All of a game appears at once: its picture, what is on the other display and its name in the controller guide. Until all of it is there, or for
    // kPatience, the displays are plain. Another layout comes the same way, over a picture of the one before.
    static constexpr float kPatience = 1.2f, kCome = .18f;
    bool model_ = false;           // see the constructor
    bool begun_ = false, guided_ = false; // the first picture was drawn; the controller guide was open
    bool coming_ = false, ready_ = false; // it has begun; nothing is missing
    float come_ = 0, wait_ = 0;    // how far it is, and for how long it has not begun
    std::string turned_for_;       // what they have been made for
    float turned_wait_ = 0;
    int ready_news_ = -1;          // ready_ is for this news_
    Texture before_[2];            // for each display
    bool get_turned(float dt);     // has the surfaces made for when the display is turned
    int probe();                   // draws where nobody sees it; returns how many surfaces were not there
    void on_display(int display, const std::function<void()>& draw); // with its size
    void game_part(int display);   // what this one shows of the game
    void in_game(const std::function<void()>& draw); // in the colours of the game, as far as it has appeared
    struct Ahead;
    static std::string load_key(const std::string& rom, const Look& l, const Need& n);
    static void read_all(Loaded& out, App* app, const gw::GameInfo* info, const std::string& rom, bool first, const Look& l, const Need& n, const std::vector<Have>& have, const std::atomic<bool>* stop);
    static Names names_for(const std::vector<gw::View>& views, const Look& l, const Need& n);
    static std::shared_ptr<Made> read_made(const std::string& file, const std::string& stamp, std::string& key);
    static std::map<std::string, std::shared_ptr<Made>> kept_for(const std::string& dir, const std::string& game, const std::string& stamp);
    Need need() const;
    const std::shared_ptr<Pic>* pic(const std::string& art, const std::string& name, bool screen, int quality, bool own) const;
    void load(const Look& l, const Need& n);
    void loaded(Loaded& got, const Look& l);
    void first_shown();
    bool take(const Look& l);
    void follow_choice();
    void drop(const std::shared_ptr<Pic>& p);
    static std::shared_ptr<GameView> copy_of(const gw::GameInfo* info, const std::vector<gw::View>& views, const std::string& art, const std::string& name, int quality, bool own, std::string* warning, const std::atomic<bool>* stop);
    std::shared_ptr<Made> made(Face::Want w, const std::string& what, const Lcds* between);
    Lcds lcds_shape() const;
    Color unit_colour(bool sides = false) const; // for a place whose surface is still being made
    struct Views { bool unit, ready; std::vector<Version> order; int now; std::string name; }; // those to choose from: of the whole unit, or of the LCD alone; now: -1: none of them
    struct { int state = 0; std::vector<Version> all; } versions_[2]; // of the unit, of the LCD; state: 1 being compared, 2 known
    bool next_version_ = false;    // asked for while they were being compared
    Views views();
    void change_view(int way = 1);
    std::vector<SDL_FRect> lcds(SDL_FRect area) const; // where its LCDs go there
    bool device_behind() const;    // the unit is drawn around its LCD
    void behind(SDL_FRect area);   // that, for an LCD in this place
    bool surface_around() const;   // both LCDs on one display, on the surface of the unit
    bool surface(SDL_FRect area, SDL_FRect on, bool bare = false); // draws that, the LCDs in `area` and the surface on `on`; false: there is none
    void printed(Color on, const std::function<void()>& draw);
    float game_mm() const;
    std::shared_ptr<Face> around_; // that surface, null: none
    SDL_FRect half_box_{};         // where half(0) had the whole unit
    SDL_FRect behind_box(SDL_FRect area) const; // where the whole unit is then
    void picture(SDL_FRect area);  // the LCD with or without the unit around it
    void whole(SDL_FRect area);    // the unit, or both or its only LCD, as large as they fit
    float halves() const;
    void half(int i);              // one half of a unit on this display
    void game_display();           // what the first display shows of the game,
    void other_display();          // the second one,
    bool tall_device() const;      // a phone held sideways that shows a whole unit with one screen: from the upper to the lower edge
    SDL_FRect tall_box() const;
    void only_display();           // and the only one
    bool touch_needed(bool on_unit) const { return shown_.touch[on_unit]; }
    bool touch_now(bool on_unit) const;
    void touch_buttons(SDL_FRect left, SDL_FRect right, SDL_FRect below, SDL_FRect picture = {}); // picture: where the game is, which no name may go under
    // Buttons drawn by the app (plain.cpp)
    struct Button { int input; SDL_FPoint at; float size; };
    struct Shape { enum Kind : uint8_t { Round, Pill, Dot, Cross, Rocker } kind = Round; SDL_FRect box{}; int input[4] = {-1, -1, -1, -1}; }; // of a cross or rocker: up, down, left, right
    struct Label { std::string text; float x, y, size; int on; }; // on: it is on this button
    std::vector<Label> labels_;
    std::string labels_for_;       // the places they were found for
    std::vector<SDL_FRect> lcd_places_; // where the LCDs go between the buttons
    std::vector<Shape> shapes(const std::vector<Button>& at, float mm) const;
    void name_shapes(const std::vector<Shape>& all, SDL_FRect area, std::vector<SDL_FRect> taken, float mm);
    void draw_shapes(const std::vector<Shape>& all, float mm, float alpha, const std::function<bool(int)>& held);
    void plain_face(const Face& f, const GameView& v, float alpha);
    // the buttons to touch (pieces.cpp)
    GameView* unit_view() const;   // the one with the whole unit, or null
    bool pieces_wanted() const;
    // the display as the face of the unit (face.h)
    std::shared_ptr<Face> face_;   // the one drawn last
    int pad_menu_on_ = -1;         // which display has the app's button among those to touch, as chips_on_,
    SDL_FRect pad_menu_{};         // and where, to touch
    bool measuring_ = false;       // touch_buttons(): only find out where they would be
    void controller(SDL_FRect all, SDL_FRect area); // all buttons to touch on this part of the display; area: without margins
    void corner_menu(SDL_FRect all, bool draw);
    int sideways_size(const App::Layout& l) const;
    SDL_FRect face_rest_{};
    bool face(SDL_FRect area, bool buttons, bool sides, const std::vector<SDL_FRect>& holes, const std::vector<SDL_FRect>& keep = {});
    bool controller_display() const { return kind() < 2 && !split() && layout().beside == App::Beside::Buttons; } // the other display is there for the buttons
    std::vector<std::pair<int, SDL_FRect>> menu_spots_; // display, "Menu" among the names of the buttons
    void note_box();

    App& a_;
    ControlsEditor edit_{a_};
    struct { const gw::GameInfo* info; std::string rom, art; } game_; // a copy: the library may be rescanned meanwhile
    std::unique_ptr<GameView> base_;            // the LCDs themselves, which all views show
    GameView* v_ = nullptr;                     // the view in use: of the whole unit or of the LCD alone
    GameView* unit_ = nullptr;                  // the whole unit, when v_ is the LCD alone and both are shown
    std::string error_, note_, rom_note_;
    bool rom_older_ = false;
    float note_time_ = 0;
    bool sound_asked_ = false;                  // whether it could be opened
    std::unique_ptr<Runner> run_;               // the machine and its sound
    std::map<int, std::set<int>> held_;         // input -> who is holding it
    std::map<int, int> touches_;                // pointer -> input
    std::vector<std::pair<SDL_FRect, int>> chips_;
    std::vector<HitArea> piece_hits_;           // the same on pieces of the unit's picture
    int chips_on_ = 0, unit_on_ = 0;            // which display (0: the game's, 1: the other) has the touch buttons and the unit's own
    std::set<std::pair<SDL_JoystickID, int>> axes_; // sticks and triggers that are pushed
    std::map<std::pair<SDL_JoystickID, int>, int> raw_; // how far, for sticks that point one way at a time
    bool stick(const SDL_GamepadAxisEvent& e);
    void tap(int input);                        // a short press of one of the unit's buttons
    struct { int id = -1; float x = 0, y = 0, time = 0; } hold_; // a finger resting beside the buttons
    float layout_held_ = -1;                    // how long the button for the next layout has been down
    float mouse_ = 0;                           // the menu button stays for this long after the mouse moved
    int two_ = 0;                            // games for two at once: 1 after Game A (one player), 2 after Game B, 0: not known yet
    bool started_ = false;
    bool away_ = false, resting_ = false;
    std::string second_shown_;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

void open_folder_dialog(App& a, bool artwork = false);
void open_art_dialog(App& a);

} // namespace ui
