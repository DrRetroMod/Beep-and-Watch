#pragma once
#include "platform.h"
#include "controls.h"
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
    bool thumb_wanted = false, thumb_failed = false;
    std::string error;
};

// One thread for library work (low priority, so it never swamps the machine) and one for opening games.
class Worker {
public:
    explicit Worker(bool foreground);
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
    std::thread t_;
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
    void next_mode();
    bool mode_button(float right, float y, float height, float& width, bool small = false); // returns after drawing whether it was pressed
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
    enum class Place : uint8_t { Best, Stacked, Side, Split }; // fold-out games: both LCDs on the first display, or one on each
    struct Layout {
        bool device = true;        // the whole unit, or just its LCDs
        bool fill = false;         // two halves: each as large as its display allows, not the same size
        Beside beside = Beside::Buttons; // one-screen games: what the other display shows
        Place place = Place::Split;
        bool operator==(const Layout& o) const { return device == o.device && fill == o.fill && beside == o.beside && place == o.place; }
    };
    Layout usual[4];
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
    bool has_pad() const;          // a real one is connected, or whatever was used last served as one
    SDL_Gamepad* pad() const { return last_pad ? SDL_GetGamepadFromID(last_pad) : nullptr; }
    std::map<std::string, std::string> views; // per game
    std::string last_game;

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
    struct Panel { std::string title; std::vector<std::string> lines; std::vector<std::pair<std::string, std::function<void()>>> choices; int sel = 0; };
    std::unique_ptr<Panel> panel;
    void open_panel(Panel p) { panel = std::make_unique<Panel>(std::move(p)); second_dirty = true; }
    void art_panel(const Entry* playing); // where to import from; null in the library
    bool panel_event(const SDL_Event& e); // true: used up
    void with_panel(const std::function<void()>& draw); // draws the screen, then the box
    void load_index();             // the last scan, so the library appears at once
    Found known;
    Entry* entry(const std::string& id);
    // Renders the unit to an image file and returns whether it worked.
    bool make_thumb(GameData&& d, const std::string& file);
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
    float touch_x = 0, touch_y = 0;
    bool hover(const SDL_FRect& b) const { return mx >= b.x && mx < b.x + b.w && my >= b.y && my < b.y + b.h; }
    bool button(const SDL_FRect& b, const std::string& label, bool on = false);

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

struct Row { std::string text, value; std::function<void(int)> act; bool steps = false; std::function<void(SDL_FRect, Color)> sign; }; // act(+1 or -1); steps: has - and +

// A box with rows to choose from.
struct RowList {
    int sel = 0;
    float scroll = 0, drag = -1;
    bool shut = false, reveal = false; // shut: until the finger that opened it is lifted
    // Draws it; returns the row that was pressed, or -1.
    int frame(App& a, const std::string& title, const std::string& beside, bool pause, const std::vector<Row>& rows, int& way);
};

// `kind`: see App::usual; two: a game with two screens
std::string layout_name(int kind, bool two, const App::Layout& l);
std::vector<App::Layout> layouts_of(int kind); // in the order of the menu and of the button for the next one
void layout_sign(App& a, int kind, const App::Layout& l, SDL_FRect area, Color ink);
Row volume_row(App& a);
Row menus_row(App& a);
Row around_row(App& a);
Row guide_row(App& a);
Row touch_row(App& a);
Row look_row(App& a);
Row unlit_row(App& a);
Row displays_row(App& a);
Row updates_row(App& a);
Row check_row(App& a);

// The screen for changing the controls, of one game or of all.
class ControlsEditor {
public:
    explicit ControlsEditor(App& a) : a_(a) {}
    bool open = false, only_this = false, reveal = false;
    int sel = 0, cols = 1;
    float waiting = 0, scroll = 0, drag = -1;
    std::string note;
    void start(const gw::GameInfo* game); // null: all games
    bool event(const SDL_Event& e);       // true: used up
    void press(Device d, int src, SDL_JoystickID id);
    bool tick(float dt);
    void frame();
private:
    std::vector<int> rows() const;
    const std::vector<int> sources(Device d, int slot) const;
    void pick(int i);
    void close();
    App& a_;
    const gw::GameInfo* game_ = nullptr;
    bool general_ = false;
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
private:
    enum class Page { Main, One, Two, Folders };
    std::vector<Row> rows();
    void go(Page p, int sel = 0);
    void back();
    void act(int row, int way);
    void settings_event(int key);  // a gamepad button
    void settings_frame();
    void library_frame(float dt);
    bool open_ = false, head_ = false; // head_: the Settings button has the focus
    Page page_ = Page::Main;
    RowList list_;
    std::string note_;
    std::set<int> pushed_;         // directions of sticks
    std::vector<int> visible() const;
    void welcome();
    App& a_;
    ControlsEditor edit_{a_};
    std::string search_;
    int sel_ = 0, cols_ = 1;
    float scroll_ = 0, target_ = 0;
    bool reveal_ = false;
    float fling_ = 0;
    bool ready_ = false;
    std::string shown_;            // what the second display shows
};

class PlayScreen {
public:
    PlayScreen(App& a, const Entry& e);
    ~PlayScreen();
    bool closed = false;
    void event(const SDL_Event& e);
    bool tick(float dt);           // time passes; returns whether there is something new to draw
    void frame();
    void save_state();
    Color surround() const { return a_.black ? Color{0, 0, 0} : theme.back; }
    std::string sizes() const;     // how large the buttons of the device controller are, in mm
    std::string touch_test();      // for tests: presses every button there is to touch
private:
    // input
    void set(int input, int source, bool down);
    void release_all();
    bool source(Device d, int src, int player, bool down);
    void pad(SDL_JoystickID id, int src, bool down);
    void pointer(int id, float x, float y, bool down);
    void rest();                   // pause or go on
    bool paused() const { return menu_.open || edit_.open || bool(a_.panel); }

    // layouts (menu.cpp)
    int kind() const;              // see App::usual
    std::string layout_key() const { return std::string(game_.info->id) + "/" + std::to_string(kind()); }
    App::Layout layout() const;
    void set_layout(const App::Layout& l); // for this game
    int layout_index() const;
    void next_layout();
    void swap_screens();
    std::string layout_name(const App::Layout& l) const { return ui::layout_name(kind(), game_.info->screen_count > 1, l); }
    std::string layout_name() const { return layout_name(layout()); }
    bool unit_below() const { return kind() == 0 && layout().beside == App::Beside::Device; } // the LCD large, the whole unit on the other display
    void changed();                // something shown is different now
    void note(const std::string& text, float seconds = 1.6f);

    // the menu (menu.cpp)
    enum class Page { Main, Layout, Settings };
    struct { bool open = false; Page page = Page::Main; RowList list; std::string note; } menu_;
    std::vector<Row> menu_rows();
    void menu_open(bool held = false);
    void menu_close();
    void menu_go(Page p, int sel = 0);
    void menu_back();
    void menu_move(int by);
    void menu_act(int row, int way);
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
    void change_view();
    void reload_art(const std::string& path);
    int quality() const;
    std::vector<SDL_FRect> lcds(SDL_FRect area) const; // where its LCDs go there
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
    struct { int id = -1; float x = 0, y = 0, time = 0; } hold_; // a finger resting beside the buttons
    float layout_held_ = -1;                    // how long the button for the next layout has been down
    float mouse_ = 0;                           // the menu button stays for this long after the mouse moved
    int loaded_quality_ = 0;
    bool shown_device_ = true;                  // the pictures loaded now are those of the unit
    bool started_ = false;
    bool away_ = false, resting_ = false;
    std::string second_shown_;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
    bool busy_ = true;
};

void open_folder_dialog(App& a, bool artwork = false);
void open_art_dialog(App& a);

} // namespace ui
