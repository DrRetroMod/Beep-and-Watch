// New versions: when to look, what to say, and on Android fetching the APK for the system's installer.
#include "app.h"
#include "platform_android.h"
#include <ctime>
#include <filesystem>
#include <thread>

namespace ui {

// Outlives the app: a request may still be waiting for an answer when it closes.
struct UpdateLink {
    std::mutex m;
    App* app = nullptr;
    std::atomic<bool> stop{false};
    void send(std::function<void(App&)> f) {
        std::lock_guard<std::mutex> l(m);
        if (app) app->finish([a = app, f = std::move(f)] { f(*a); });
    }
};

void App::updates_start() { update_link = std::make_shared<UpdateLink>(); update_link->app = this; }
void App::updates_stop() { if (!update_link) return; update_link->stop = true; std::lock_guard<std::mutex> l(update_link->m); update_link->app = nullptr; }

static std::string number(const std::string& tag) { return !tag.empty() && tag[0] == 'v' ? tag.substr(1) : tag; }

// In the library only, once a day: a game is never interrupted.
void App::updates_tick() {
    if (!update_link || panel || !asks.empty()) return;
    const int64_t now = int64_t(std::time(nullptr));
    if (update_auto && !update_tried && (now - update_last >= 24 * 3600 || now < update_last)) check_updates(false);
    if (update_waiting) { update_waiting = false; update_panel(true); }
}

void App::check_updates(bool asked) {
    if (!update_link || update_busy) return;
    update_busy = true;
    update_tried = true;
    if (asked) open_panel({"Looking for a new version...", {}, {{"Close", [] {}}}, 0});
    std::thread([link = update_link, asked] {
        update::Release r;
        std::string error;
        const auto answer = update::check(kVersion, r, error);
        link->send([=](App& a) {
            a.update_busy = false;
            if (answer != update::Answer::Failed) { a.update_last = int64_t(std::time(nullptr)); a.save_settings(); }
            if (answer == update::Answer::Newer) {
                a.update_found = r;
                if (asked) a.update_panel(false); else a.update_waiting = r.tag != a.update_skip;
            } else if (asked) {
                if (answer == update::Answer::None) a.open_panel({"This is the newest version", {std::string("You have ") + kVersion + "."}, {{"Close", [] {}}}, 0});
                else a.open_panel({"Could not look for a new version", {error}, {{"Close", [] {}}}, 0});
            }
            a.redraw();
        });
    }).detach();
}

void App::update_panel(bool own_accord) {
    Panel p;
    p.title = "Version " + number(update_found.tag) + " is available";
    p.lines = {std::string("You have ") + kVersion + ".", "Your games, saves and settings stay as they are."};
#ifdef __ANDROID__
    if (!update_found.apk.empty()) p.lines.push_back("Android closes the app to install it. Open it again afterwards.");
    if (!update_found.apk.empty()) p.choices.push_back({"Download and install", [this] { update_download(); }});
#endif
    p.choices.push_back({"Open its page", [this] { SDL_OpenURL(update_found.page.c_str()); }});
    if (own_accord) p.choices.push_back({"Skip this version", [this] { update_skip = update_found.tag; save_settings(); }});
    p.choices.push_back({"Later", [] {}});
    open_panel(std::move(p));
    redraw();
}

#ifdef __ANDROID__
void App::update_download() {
    if (update_busy) return;
    update_busy = true;
    update_link->stop = false;
    const std::string title = "Downloading " + number(update_found.tag);
    open_panel({title, {"0%"}, {{"Cancel", [link = update_link] { link->stop = true; }}}, 0, true}); // a stray tap must not end it
    std::thread([link = update_link, r = update_found, title, file = pref + "update.apk"] {
        int shown = 0;
        const std::string error = update::download(r, file, [&](int64_t got) {
            if (const int now = int(got * 100 / r.size); now != shown) {
                shown = now;
                link->send([now, title](App& a) { if (a.panel && a.panel->title == title) { a.panel->lines = {std::to_string(now) + "%"}; a.second_dirty = true; } });
            }
            return !link->stop;
        });
        link->send([=](App& a) {
            a.update_busy = false;
            if (a.panel && a.panel->title == title) a.panel.reset();
            a.second_dirty = true;
            if (error == "stopped") return;
            if (!error.empty()) { a.open_panel({"The update was not installed", {error}, {{"Open its page", [app = &a] { SDL_OpenURL(app->update_found.page.c_str()); }}, {"Close", [] {}}}, 0}); return; }
            if (a.save_game) a.save_game(); // the installer ends the app
            a.save_settings();
            android_install(file); // which asks the user
        });
    }).detach();
}
#endif

} // namespace ui
