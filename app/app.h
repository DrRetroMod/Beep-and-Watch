#pragma once
#include "platform.h"
#include "controls.h"
#include "helper.h"
#include "game.h"
#include "face.h"
#include "import.h"
#include "runner.h"
#include "second.h"
#include "update.h"
#include <cstdio>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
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
    enum class TouchLook : uint8_t { Unit, Panels, Plain }; // the whole display as the face of the unit, all that is beside its LCD, or circles
    TouchLook touch_look = TouchLook::Unit;
    bool back_key = GW_BACK_KEY;   // there is a Back key, which opens the menu of a game; --back-key: as if
    bool as_touch = false;         // --touch: as on a phone without a controller
    bool guide[2];                 // a row with the names of the buttons, with one display and with two
    bool black = true;             // black around the game; otherwise the colour of the app
    // What is shown where. There are four kinds: games with one screen and with two, each on two displays (0, 1) and on one (2, 3).
    enum class Beside : uint8_t { Buttons = 1, Nothing, Device }; // Device: only with the LCD alone on the first
    enum class Place : uint8_t { Best, Stacked, Side, Split }; // fold-out games: both LCDs on the first display, or one on each. Best: up to 0.0.5, now Stacked
    struct Layout {
        bool device = true;        // the whole unit, or just its LCDs
        bool fill = false;         // two halves: each as large as its display allows, not the same size
        Beside beside = Beside::Buttons; // one-screen games: what the other display shows
        Place place = Place::Split;
        bool around = false;       // the LCD of a one-screen game: the rest of the unit around it, as far as the display reaches
        bool operator==(const Layout& o) const { return device == o.device && fill == o.fill && beside == o.beside && place == o.place && around == o.around; }
    };
    Layout usual[4];
    std::map<std::string, int> players;    // games for two at once: 1 after Game A, 2 after Game B, as in the saved game
    std::map<std::string, Layout> layouts; // "GAME/KIND", for games that differ
    std::set<std::string> noted;   // ROM files whose oddity the user has been told about
    float match = 1;               // correction for the size of the lower half
    bool swap[2] = {false, false}; // dual screen: exchange the two displays, for one-screen and for two-screen games
    bool swapped(int kind) const { return kind < 2 && swap[kind]; }
    bool one_screen = false;       // dual screen: leave the second one dark
    int starts = 0;                // how often a game was started; the hint how to do it goes after a few
    Controls controls;
    void save_controls() const { controls.save(pref + "controls.txt"); }
    bool started = false;
    SDL_JoystickID last_pad = 0;   // the controller used last; 0 after a key
    static bool real_pad(SDL_JoystickID id); // Android calls anything with arrow keys a controller, even a fingerprint sensor
    mutable SDL_JoystickID helper_last_ = 0;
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
    struct Panel { std::string title; std::vector<std::string> lines; std::vector<std::pair<std::string, std::function<void()>>> choices; int sel = 0; bool stays = false; int id = 0; bool logo = false; int after = -1; }; // after: only a press that began later than this one (see presses) can answer
    std::unique_ptr<Panel> panel;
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
    std::string thumb_path(const gw::GameInfo& g) const { return pref + "thumbs/" + g.id + ".png"; }
    std::string state_path(const gw::GameInfo& g) const { return pref + "states/" + g.id + ".sav"; }

    // finished background work, run on the main thread
    std::mutex done_m;
    std::vector<std::function<void()>> done;
    void finish(std::function<void()> f) { std::lock_guard<std::mutex> l(done_m); done.push_back(std::move(f)); }
    void run_finished();
    std::unique_ptr<Worker> worker, loader, importer;

    // pointer, in pixels
    float mx = -1, my = -1;
    bool clicked = false;          // left button went down, or a finger tapped, this frame
    bool pressed = false;          // left button or finger is down
    void touch(int phase, float x, float y); // window or second display, whichever is current
    // What lies over the screen now. A press that begins and ends outside it, on either display, closes it.
    struct Modal { int id = 0, display = 0; SDL_FRect box{}; } modal;
    int presses = 0;               // of the mouse or a finger so far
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
    std::pair<int, uint32_t> blank_{-1, 0}; // the second display as last blanked
    bool dual() const { return second.w > 0 && !one_screen; }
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

// A box with rows to choose from.
struct RowList {
    int sel = 0;
    std::string on;                // the text of that row, which it follows when others come and go
    float scroll = 0, drag = -1;
    std::function<void(SDL_FRect)> drawing; // above the rows, or beside them where that is too high
    bool shut = false, reveal = false; // shut: until the finger that opened it is lifted
    bool aside = false;            // not in the middle
    int id = 0;                    // see App::Modal
    // Draws it; returns the row that was pressed, or -1. way: what to call it with; 0: only choose it
    int frame(App& a, const std::string& title, const std::string& beside, bool pause, const std::vector<Row>& rows, int& way);
    void follow(const std::vector<Row>& rows);
    void select(const std::vector<Row>& rows, int i) { sel = i; on = i >= 0 && i < int(rows.size()) ? rows[size_t(i)].text : ""; }
    void move(const std::vector<Row>& rows, int by) { follow(rows); const int n = int(rows.size()); select(rows, (sel + by + n) % n); reveal = true; }
};

// The page "Screens" (screens.cpp). kind: see App::usual; lcds: of the game
struct Screens {
    int kind, lcds;
    bool swapped;
    App::Layout now;               // as chosen; shown_layout() is what comes of it
    std::function<void(const App::Layout&)> set;
    bool framed = true;            // there is room for the unit around the screen: not between buttons to touch
};
App::Layout shown_layout(App::Layout l);
std::vector<App::Layout> game_layouts(const Screens& p);
std::string game_name(const Screens& p, const App::Layout& l);
void next_game_layout(Screens& p, int way);
void screens_rows(App& a, std::vector<Row>& r, const Screens& p, const std::function<void()>& swap);
void screens_drawing(App& a, const Screens& p, SDL_FRect area);
Row volume_row(App& a);
Row theme_row(App& a);
Row hints_row(App& a);
Row helper_row(App& a);
Row helper_shuts_row(App& a);
void next_letters(App& a); // on the controller in use, see Letters
Row touch_row(App& a);
Row style_row(App& a);
Row unlit_row(App& a);
Row displays_row(App& a);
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
    float waiting = 0, scroll = 0, drag = -1;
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

class LibraryScreen {
public:
    explicit LibraryScreen(App& a) : a_(a) {}
    std::string opened;            // set when the user picks a game
    void event(const SDL_Event& e);
    bool tick(float dt);           // time passes; returns whether there is something new to draw
    void frame(float dt);
    void second_frame();           // the selected game, large
    bool settings_open() const { return open_ || edit_.open; }
    bool editing() const { return edit_.open; }
    void leave();                  // a tap outside the settings
    std::string where() const;     // for tests: what is open
    std::string helper_test(const std::string& folder);
    std::string menu_test();       // for tests: every row of every page, there and back
private:
    enum class Page { Main, One, Two, Folders };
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
    App& a_;
    ControlsEditor edit_{a_};
    std::string search_;
    int sel_ = 0, cols_ = 1;
    float scroll_ = 0, target_ = 0;
    bool reveal_ = false;
    float fling_ = 0;
    bool ready_ = false;
    HelperCheck* check_ = nullptr; // while testing
    std::string shown_;            // what the second display shows
};

class PlayScreen {
public:
    PlayScreen(App& a, const Entry& e);
    ~PlayScreen();
    bool closed = false, left = false; // left: with "Close game", so back to where it was started from
    bool is(const gw::GameInfo* g) const { return game_.info == g; }
    bool broken() const { return !error_.empty(); } // could not be opened
    void event(const SDL_Event& e);
    bool tick(float dt);           // time passes; returns whether there is something new to draw
    void frame();
    void save_state();
    Color surround() const { return a_.black ? Color{0, 0, 0} : theme.back; }
    std::string spots() const;
    std::string sizes() const;     // how large the buttons of the device controller are, in mm
    std::string held_test();       // for tests: what each held button changes on the device controller besides itself
    std::string input_test();      // for tests: every standard key and button, with virtual controllers through SDL's own path
    std::string touch_test();      // for tests: presses every button there is to touch
    std::string helper_test();
    std::string versions_test();   // for tests
    std::string menu_test();       // for tests: every row of every page, there and back
    bool in_menu() const { return paused(); }
    void leave();                  // a tap outside the menu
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
    struct { bool open = false, show = false; float left = 0; std::set<int> down; } start_; // left: seconds until it closes by itself; show: opened from the menu, to try the buttons (down)
    std::set<int> shut_;           // pointers that closed it: they do nothing until they are lifted
    void start_open();
    void start_close();
    HelperCheck* check_ = nullptr; // while testing
    bool start_event(const SDL_Event& e); // true: used up
    void start_frame();
    void show_buttons();
    bool show_event(const SDL_Event& e);
    SDL_FRect letters_box(float* size = nullptr) const; // in "Show buttons": what is printed on the controller, to change it
    void helper_page(const std::string& below); // the name of the game and the drawing, on the display being drawn
    bool helper_beside() const;    // on the display without the menu while paused

    // layouts (menu.cpp)
    int kind() const;              // see App::usual
    std::string layout_key() const { return std::string(game_.info->id) + "/" + std::to_string(kind()); }
    App::Layout layout() const;
    void set_layout(const App::Layout& l); // for this game
    App::Layout chosen_layout() const; // before shown_layout()
    Screens screens();
    void next_layout();
    void swap_screens();
    bool unit_below() const { return kind() == 0 && layout().beside == App::Beside::Device; } // the LCD large, the whole unit on the other display
    void changed();                // something shown is different now
    void note(const std::string& text, float seconds = 1.6f);

    // the menu (menu.cpp)
    enum class Page { Main, Screens, Settings };
    struct { bool open = false; Page page = Page::Main; RowList list; std::string note; } menu_;
    std::vector<Row> menu_rows();
    void menu_open(bool held = false);
    void menu_close();
    void menu_go(Page p, const std::string& row = "");
    void menu_back();
    void menu_move(int by);
    void menu_act(int row, int way);
    void to_start();               // back to before a game was chosen
    float starting_ = -1;          // for how long that has been going on
    void reset();                  // the ACL button, after a question
    void ask_reset(int finger = -1); // finger: the pointer that asked, if any
    bool menu_event(const SDL_Event& e);
    void menu_frame();
    void pause_sign(SDL_FRect area);
    void menu_button(float alpha);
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
    std::string view_key() const;  // what the chosen view is kept under
    std::string saved_view() const;
    void dress();                  // after new pictures
    struct Views { bool unit, ready; std::vector<Version> order; int now; std::string name; }; // those to choose from: of the whole unit, or of the LCD alone; now: -1: none of them
    struct { int state = 0; std::vector<Version> all; } versions_[2]; // of the unit, of the LCD; state: 1 being compared, 2 known
    bool next_version_ = false;    // asked for while they were being compared
    Views views();
    void change_view(int way = 1);
    void load_view();
    int want_ = -1;                // chosen, but its pictures are not there yet
    void reload_art(const std::string& path);
    int quality() const;
    std::vector<SDL_FRect> lcds(SDL_FRect area) const; // where its LCDs go there
    bool device_behind() const;    // the unit is drawn around its LCD
    void behind(SDL_FRect area);   // that, for an LCD in this place
    void whole(SDL_FRect area);    // the unit, or both or its only LCD, as large as they fit
    void half(int i);              // one half of a unit on this display
    void game_display();           // what the first display shows of the game,
    void other_display();          // the second one,
    void only_display();           // and the only one
    bool touch_needed(bool on_unit) const;
    bool menu_stays() const;       // the menu button is always there, for want of a controller or mouse
    void touch_buttons(SDL_FRect left, SDL_FRect right, SDL_FRect below);
    // buttons cut out of the unit's picture (pieces.cpp)
    struct Piece { gw::RectF cut; SDL_FRect box; Cut kind; };
    GameView* unit_view() const;   // the one with the whole unit, or null
    bool pieces_wanted() const;
    std::vector<Piece> place_pieces(SDL_FRect& a, bool panels, bool strict, bool sides) const;
    bool pieces(SDL_FRect& a, bool sides);
    // the display as the face of the unit (face.h)
    Face face_;
    std::string face_key_;
    bool face_ok_ = false;
    std::set<std::string> face_no_;          // what it cannot be made for
    int pad_menu_on_ = -1;         // which display has the app's button among those to touch, as chips_on_,
    SDL_FRect pad_menu_{};         // and where, to touch
    bool measuring_ = false;       // touch_buttons(): only find out where they would be
    void controller(SDL_FRect all, SDL_FRect area); // all buttons to touch on this part of the display; area: without margins
    void corner_menu(SDL_FRect all, bool draw);
    SDL_FRect face_rest_{};
    bool face(SDL_FRect area, bool buttons, bool sides, const std::vector<SDL_FRect>& holes, const std::vector<SDL_FRect>& keep = {});
    bool controller_display() const { return kind() == 0 ? layout().beside == App::Beside::Buttons : kind() == 1 && layout().place != App::Place::Split; } // the other display is there for the buttons
    std::vector<std::pair<int, SDL_FRect>> menu_spots_; // display, "Menu" among the names of the buttons
    void note_box();

    App& a_;
    ControlsEditor edit_{a_};
    struct { const gw::GameInfo* info; std::string rom, art; } game_; // a copy: the library may be rescanned meanwhile
    std::unique_ptr<GameView> v_;
    std::unique_ptr<GameView> unit_;            // the whole unit, when v_ is the LCD alone and both are shown
    bool unit_busy_ = false;
    void load_unit();
    std::string error_, note_, rom_note_;
    float note_time_ = 0;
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
    int loaded_quality_ = 0;
    bool shown_device_ = true;                  // the pictures loaded now are those of the unit
    int two_ = 0;                            // games for two at once: 1 after Game A (one player), 2 after Game B, 0: not known yet
    bool started_ = false;
    bool away_ = false, resting_ = false;
    std::string second_shown_;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
    bool busy_ = true;
};

void open_folder_dialog(App& a, bool artwork = false);
void open_art_dialog(App& a);

} // namespace ui
