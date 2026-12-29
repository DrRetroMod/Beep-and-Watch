#pragma once
#include "platform.h"
#include "controls.h"
#include "game.h"
#include "import.h"
#include "runner.h"
#include "second.h"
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

struct App {
    SDL_Window* window = nullptr;
    SDL_Renderer* r = nullptr;
    std::unique_ptr<Gfx> g;
    float s = 1;                   // pixels per UI point
    float w = 0, h = 0;            // window size in pixels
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
    bool swap = false;             // dual screen: exchange the two displays
    bool one_screen = false;       // dual screen: leave the second one dark
    int starts = 0;                // how often a game was started; the hint how to do it goes after a few
    bool screen_only = false;      // the LCDs alone, without the pictures of the device
    Controls controls;
    void save_controls() const { controls.save(pref + "controls.txt"); }
    bool started = false;
    SDL_JoystickID last_pad = 0;   // the controller used last; 0 after a key
    SDL_Gamepad* pad() const { return last_pad ? SDL_GetGamepadFromID(last_pad) : nullptr; }
    bool close_up = false;         // dual screen: only the LCD on the upper display
    std::map<std::string, std::string> views; // per game
    std::string last_game;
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

class LibraryScreen {
public:
    explicit LibraryScreen(App& a) : a_(a) {}
    std::string opened;            // set when the user picks a game
    void event(const SDL_Event& e);
    bool tick(float dt);           // time passes; returns whether there is something new to draw
    void frame(float dt);
    void second_frame();           // the selected game, large
private:
    std::vector<int> visible() const;
    void welcome();
    App& a_;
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
private:
    void set(int input, int source, bool down);
    void release_all();
    bool source(Device d, int src, int player, bool down);
    void pad(SDL_JoystickID id, int src, bool down);
    void rest();                   // pause or go on
    void options(int sel = 0);
    void show_screen_only(bool on);
    void sharpen();
    std::string view_key() const;  // what the chosen view is kept under
    std::string saved_view() const;
    void screens(SDL_FRect area);
    gw::RectF lcd_half(int i) const;
    struct { bool open = false, only_this = false, reveal = false; int sel = 0, cols = 1; float waiting = 0, scroll = 0, drag = -1; std::string note; } edit_; // the screen for changing the controls
    std::vector<int> edit_rows() const;
    void edit_pick(int i);
    void edit_press(Device d, int src, SDL_JoystickID id);
    void edit_close();
    void edit_frame();
    void start_hint(SDL_FRect area);
    bool started_ = false;
    void pointer(int id, float x, float y, bool down);
    void change_view();
    void reload_art(const std::string& path);
    void toolbar();
    void upper(SDL_FRect area);    // dual screen: the display without buttons
    void lower(SDL_FRect area);
    int quality() const;
    void controls(SDL_FRect area, bool large = false);
    App& a_;
    struct { const gw::GameInfo* info; std::string rom, art; } game_; // a copy: the library may be rescanned meanwhile
    std::unique_ptr<GameView> v_;
    std::string error_, note_;
    float note_time_ = 0;
    std::unique_ptr<Runner> run_;               // the machine and its sound
    std::map<int, std::set<int>> held_;         // input -> who is holding it
    std::map<int, int> touches_;                // pointer -> input
    std::vector<std::pair<SDL_FRect, int>> chips_;
    std::set<std::pair<SDL_JoystickID, int>> axes_; // sticks and triggers that are pushed
    int loaded_quality_ = 0;
    bool away_ = false, resting_ = false;
    std::string second_shown_;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
    bool busy_ = true;
};

void open_folder_dialog(App& a, bool artwork = false);
void open_art_dialog(App& a);

} // namespace ui
