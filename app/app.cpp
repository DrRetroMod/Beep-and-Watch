#include "app.h"
#include "splash.h"
#include "notices.inc"
#include "platform_android.h"
#include "platform_ios.h"
#include "../third_party/stb_image.h"
#include "../third_party/stb_image_write.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#ifdef __APPLE__
#include <pthread.h>
#endif
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace ui {

// --- worker ------------------------------------------------------------------

Worker::Worker(bool foreground, int threads) : foreground_(foreground) { while (threads-- > 0) t_.emplace_back([this] { loop(); }); }
Worker::~Worker() {
    { std::lock_guard<std::mutex> l(m_); quit_ = true; }
    cv_.notify_all();
    for (auto& t : t_) t.join();
    jobs_.clear(); // only now: what they hold may belong to the thread
}
void Worker::post(std::function<void()> job, bool urgent) {
    { std::lock_guard<std::mutex> l(m_); if (urgent) jobs_.push_front(std::move(job)); else jobs_.push_back(std::move(job)); }
    cv_.notify_one();
}
void Worker::clear() { std::lock_guard<std::mutex> l(m_); jobs_.clear(); }
void Worker::hold(bool on) { { std::lock_guard<std::mutex> l(m_); hold_ = on; } cv_.notify_all(); }
void Worker::loop() {
#ifdef __APPLE__
    pthread_set_qos_class_self_np(foreground_ ? QOS_CLASS_USER_INITIATED : QOS_CLASS_UTILITY, 0);
#endif
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock<std::mutex> l(m_);
            cv_.wait(l, [&] { return quit_ || (!hold_ && !jobs_.empty()); });
            if (quit_) return;
            job = std::move(jobs_.front());
            jobs_.pop_front();
        }
        job();
    }
}

// --- settings ----------------------------------------------------------------

void App::load_settings() {
    guide[0] = guide[1] = false;
    // The standard: the LCD as large as it can be with the unit around it, on two displays; the whole unit on one
    usual[0] = {false, false, Beside::Buttons, Place::Split, true};
    usual[1] = {false, false, Beside::Buttons, Place::Split, true};
    usual[3].place = Place::Stacked;
    bool device_around = false; // up to 0.0.5: one setting for all, and only with black
    bool lcds = false, large = false, layouts_known = false, one_screen = false;
    int layouts_since = 0;
    std::ifstream f(fs::u8path(pref + "settings.txt"));
    std::error_code none;
    if (!f.is_open() && !fs::exists(fs::u8path(pref + "library.txt"), none)) tour = Tour::Art; // a new installation
    for (std::string line; std::getline(f, line);) {
        const auto sp = line.find(' ');
        if (sp == std::string::npos) continue;
        const std::string k = line.substr(0, sp), v = line.substr(sp + 1);
        if (k == "folder") folders.push_back(v);
        else if (k == "volume") volume = std::clamp(float(std::atof(v.c_str())), 0.f, 1.f);
        else if (k == "ghost") ghost = std::clamp(float(std::atof(v.c_str())), 0.f, .3f);
        else if (k == "theme" && !mode_fixed) mode = v == "light" ? Mode::Light : v == "dark" ? Mode::Dark : Mode::System;
        else if (k == "keys") show_keys = v == "1";
        else if (k == "splitkeys") split_keys = v == "1";
        else if (k == "touch") touch_look = v == "plain" ? TouchLook::Plain : TouchLook::Unit; // "large", up to 0.0.3, and "panels", up to 0.0.8, are now this one
        else if (k == "swap") { int one = 0, two = -1; std::sscanf(v.c_str(), "%d %d", &one, &two); swap[0] = one != 0; swap[1] = swap[0]; (void)two; } // up to 0.0.7 the games with two screens had their own
        else if (k == "closeup") large = v == "1"; // up to 0.0.1
        else if (k == "onescreen") one_screen = v == "1"; // up to 0.0.8: "Use both screens" off
        else if (k == "starts") starts = std::atoi(v.c_str());
        else if (k == "screenonly") lcds = v == "1"; // up to 0.0.1
        else if (k == "guide") { int one = guide[0], two = guide[1]; std::sscanf(v.c_str(), "%d %d", &one, &two); guide[0] = one != 0; guide[1] = two != 0; }
        else if (k == "updates") { long long last = 0; int on = 1; std::sscanf(v.c_str(), "%d %lld", &on, &last); update_auto = on != 0; update_last = last; }
        else if (k == "skipupdate") update_skip = v;
        else if (k == "setclocks") set_clocks = v == "1";
        else if (k == "noted") noted.insert(v);
        else if (k == "black") black = v == "1";
        else if (k == "device_around") device_around = v == "1";
        else if (k == "buttons_at_start") { int how = 0; std::sscanf(v.c_str(), "%d %d", &how, &start_shuts); at_start = AtStart(std::clamp(how, 0, 2)); start_shuts = start_shuts == 3 || start_shuts == 5 ? start_shuts : 0; }
        else if (k == "buttons_shown") start_shown.insert(v);
        else if (k == "letters") { char id[40]; int l = 0; if (std::sscanf(v.c_str(), "%39s %d", id, &l) == 2 && l > 0 && l <= int(Letters::None)) all_letters()[id] = l; }
        else if (k == "match") match = std::clamp(float(std::atof(v.c_str())), .7f, 1.4f);
        else if (k == "layouts") layouts_since = std::atoi(v.c_str());
        else if (k == "layout") {
            char id[64];
            int kind = 0, device = 0, fill = 0, beside = 0, place = int(Place::Split), around = 0, size = 0;
            if (std::sscanf(v.c_str(), "%63[^/]/%d %d %d %d %d %d %d", id, &kind, &device, &fill, &beside, &place, &around, &size) < 5 || kind < 0 || kind > 3 || beside < 0 || beside > 4 || (beside == 3 && device && layouts_since < 5)) continue;
            if (beside == 0) beside = int(Beside::Buttons); // up to 0.0.3: a display full of button names
            if (kind == 3 && layouts_since >= 8) place = place == int(Place::Side) ? place : int(Place::Stacked); // held sideways
            else if (kind == 3) place = int(Place::Stacked);
            else if (kind != 1 || (device && layouts_since < 7) || (fill && layouts_since < 5) || place < 0 || place > 3) place = int(Place::Split);
            const Layout l{device != 0, fill != 0, Beside(beside), Place(place) == Place::Best ? layouts_since == 7 && std::string(id) == "*" ? Place::Split : Place::Stacked : Place(place), around != 0, kind == 2 && size > 0 && size < 3 ? size : 0};
            if (std::string(id) == "*") usual[kind] = l; else layouts[id + ("/" + std::to_string(kind))] = l;
            layouts_known = true;
        }
        else if (k == "players") { char id[64]; int n = 0; if (std::sscanf(v.c_str(), "%63s %d", id, &n) == 2 && (n == 1 || n == 2)) players[id] = n; }
        else if (k == "tour") tour = Tour(std::clamp(std::atoi(v.c_str()), 0, int(Tour::Menu)));
        else if (k == "own_labels") own_labels.insert(v);
        else if (k == "last") last_game = v;
        else if (k == "view") { const auto p = v.find(' '); if (p != std::string::npos) views[v.substr(0, p)] = v.substr(p + 1); }
    }
    if (!layouts_known) { // what was chosen in 0.0.1
        if (lcds) { for (int i : {2, 3}) usual[i].device = false; usual[1].place = Place::Split; }
        if (large) usual[1].fill = true, usual[1].place = Place::Split;
    } else if (layouts_since < 4 && usual[1] == Layout{true, false, Beside::Buttons, Place::Split}) usual[1].place = Place::Stacked, usual[1].device = false; // the standard until 0.0.3 was written down too
    if (layouts_known && layouts_since < 6) { // the device around both screens of two is new, and the standard
        for (int i : {1, 3}) usual[i].around = !usual[i].device;
        for (auto& [who, l] : layouts) if (const auto* g = gw::find_game(who.substr(0, who.size() - 2)); g && g->screen_count > 1) l.around = !l.device;
    }
    if (layouts_known && layouts_since < 5 && black && device_around) {
        const auto put = [](Layout& l) { l.around = !l.device; };
        for (int i : {0, 2}) put(usual[i]);
        for (auto& [who, l] : layouts) if (who.back() == '0' || who.back() == '2') put(l);
    }
    if (layouts_known && layouts_since < 7) { // games with two screens had choices of their own for all this
        const Layout one{false, false, Beside::Buttons, Place::Split}, two{false, false, Beside::Buttons, Place::Stacked, true}; // the standards then
        if (usual[1] == two) usual[1].place = Place::Split;
        if (usual[0] == one) usual[0].around = true;
        set_usual(0, usual[0]);
        set_usual(2, usual[2]);
    }
    if (layouts_since < 8) guide[0] = guide[1] = false; // on until 0.0.8; the guide before a game says it better
    if (one_screen) { // now a choice of each game: "Other apps"
        for (int i : {0, 1}) usual[i].beside = Beside::Apps;
        for (auto& [who, l] : layouts) if (who.back() < '2') l.beside = Beside::Apps;
    }
}

App::Below App::below(int kind, const Layout& l) {
    if (l.beside == Beside::Apps) return Below::Apps;
    if (kind == 1 && l.place == Place::Split) return Below::Lower;
    if (l.beside == Beside::Device && !l.device) return Below::Device;
    return l.beside == Beside::Black ? Below::Black : Below::Buttons;
}

App::Layout App::with_below(int kind, Layout l, Below b) {
    if (b == Below::Lower) l.place = Place::Split;
    else if (b != Below::Apps && kind == 1 && l.place == Place::Split) l.place = Place::Stacked;
    l.beside = b == Below::Device ? Beside::Device : b == Below::Black ? Beside::Black : b == Below::Apps ? Beside::Apps : Beside::Buttons;
    return l;
}

// Lets go of the second display, or takes it back.
void App::leave_second(bool on) {
    if (on == let_go) return;
    let_go = on;
    second_dirty = true;
    second_events.clear();
    if (!on && page_in >= kPageIn) page_in = 0;
#ifdef __ANDROID__
    android_second(!on);
#endif
    redraw();
}

void App::set_usual(int kind, const Layout& l) {
    usual[kind] = l;
    auto& other = usual[kind ^ 1];
    other.device = l.device;
    other.around = l.around;
    if (kind > 1) return;
    const auto now = below(kind, l), was = below(kind ^ 1, other);
    if (now == Below::Lower) { if (was == Below::Apps) other.beside = Beside::Buttons; } // the others have no lower screen to show
    else if (now == Below::Apps) other.beside = Beside::Apps;
    else if (was == Below::Apps && kind == 0) other = with_below(1, other, Below::Lower);
    else other.beside = l.beside;
}

int App::own_layouts() const {
    std::set<std::string> games;
    for (auto& [who, l] : layouts) if ((who.back() < '2') == dual() || (who.back() < '2' && two())) games.insert(who.substr(0, who.size() - 2));
    return int(games.size());
}

void App::save_settings() {
    std::ofstream f(fs::u8path(pref + "settings.txt"));
    for (auto& d : folders) f << "folder " << d << "\n";
    f << "volume " << volume << "\nghost " << ghost << "\nkeys " << (show_keys ? 1 : 0) << "\nsplitkeys " << (split_keys ? 1 : 0) << "\nswap " << int(swap[0]) << ' ' << int(swap[1]) << "\nstarts " << starts << "\nlast " << last_game << "\n";
    if (!mode_fixed) f << "theme " << (mode == Mode::Light ? "light" : mode == Mode::Dark ? "dark" : "system") << "\n";
    f << "guide " << int(guide[0]) << ' ' << int(guide[1]) << "\nblack " << int(black) << "\nmatch " << match << "\n";
    f << "touch " << (touch_look == TouchLook::Plain ? "plain" : "controller") << "\n";
    f << "updates " << int(update_auto) << ' ' << update_last << "\n";
    if (!update_skip.empty()) f << "skipupdate " << update_skip << "\n";
    f << "setclocks " << int(set_clocks) << "\n";
    for (auto& n : noted) f << "noted " << n << "\n";
    f << "buttons_at_start " << int(at_start) << ' ' << start_shuts << "\n";
    for (auto& n : start_shown) f << "buttons_shown " << n << "\n";
    for (auto& [id, l] : all_letters()) f << "letters " << id << ' ' << l << "\n";
    const auto put = [&](const std::string& who, const Layout& l) { f << "layout " << who << ' ' << int(l.device) << ' ' << int(l.fill) << ' ' << int(l.beside) << ' ' << int(l.place) << ' ' << int(l.around); if (l.size) f << ' ' << l.size; f << "\n"; };
    f << "layouts 8\n";
    for (int i = 0; i < 4; i++) put("*/" + std::to_string(i), usual[i]);
    for (auto& [who, l] : layouts) put(who, l);
    for (auto& [g, n] : players) f << "players " << g << ' ' << n << "\n";
    if (tour != Tour::None) f << "tour " << int(tour) << "\n";
    for (auto& g : own_labels) f << "own_labels " << g << "\n";
    for (auto& [g, v] : views) f << "view " << g << ' ' << v << "\n";
}

// --- library data ------------------------------------------------------------

void App::add_folder(const std::string& path) {
    std::error_code ec;
    std::string dir = path;
    if (path.rfind("content://", 0) != 0) {
        fs::path p = fs::u8path(path);
        if (!fs::exists(p, ec)) { say("That folder could not be found."); return; }
        if (!fs::is_directory(p, ec)) p = p.parent_path(); // a dropped zip: use its folder
        dir = p.u8string();
    }
    if (std::find(folders.begin(), folders.end(), dir) == folders.end()) folders.push_back(dir);
    say("Looking for games...");
    save_settings();
    rescan_later(games.size(), true);
}

void App::remove_folder(const std::string& path) {
    folders.erase(std::remove(folders.begin(), folders.end(), path), folders.end());
    save_settings();
    scanning = true;
    importer->post([this, dirs = folders] { finish([this, found = scan(dirs)] { scanning = false; set_games(found, true); say("Folder removed from the library. Your files were not changed."); }); });
}

void App::rescan_later(size_t before, bool announce) {
    scanning = true;
    size_t with_art = 0;
    for (auto& e : games) with_art += !e.art.empty();
    importer->post([this, before, announce, with_art, dirs = folders] {
        finish([this, before, announce, with_art, found = scan(dirs)] {
            scanning = false;
            if (found.empty() && !announce && !games.empty()) return; // storage not ready or unplugged: keep what is known
            set_games(found);
            for (auto& e : games) e.thumb_checked = false; // the same files may hold something else
            if (!announce) return;
            size_t art = 0;
            for (auto& e : games) art += !e.art.empty();
            const size_t more = games.size() - std::min(before, games.size()), more_art = art - std::min(with_art, art);
            const auto count = [](size_t n) { return std::to_string(n) + (n == 1 ? " game" : " games"); };
            if (games.empty()) say("No games found in that folder. It needs zips such as gnw_ball.zip.");
            else if (more) say("Added " + count(more) + ".");
            else if (more_art) say("Added artwork for " + count(more_art) + ".");
            else say("No new games or artwork found in that folder.");
        });
    });
}

App::Found App::scan(const std::vector<std::string>& folders) {
    Found found;
    std::multimap<std::string, std::string> broken; // still listed, so the user learns why it will not start
    const auto consider = [&](const std::string& path, const std::string& stem) {
        const auto* g = gw::find_game(stem);
        if (!g) return;
        const auto zip = gw::Zip::open(path);
        if (!zip) { broken.emplace(g->id, path); return; }
        const bool layout = !gw::layout_name(*zip).empty();
        auto& slot = layout ? found[g->id].second : found[g->id].first;
        if (slot.empty()) slot = path;
    };
    const auto lower_end = [](const std::string& n, const char* e) { return n.size() > 4 && SDL_strcasecmp(n.c_str() + n.size() - 4, e) == 0; };
    for (auto& dir : folders)
        for (auto& f : gw::Zip::list(dir.rfind("content://", 0) == 0 ? "tree:" + dir : dir)) {
            const auto slash = f.name.find_last_of('/');
            const std::string file = slash == std::string::npos ? f.name : f.name.substr(slash + 1);
            if (lower_end(file, ".zip")) consider(f.path, file.substr(0, file.size() - 4));
            else if (lower_end(file, ".lay") && file[0] != '.' && slash != std::string::npos) { // an unpacked pack, as MAME also takes
                const auto up = f.name.find_last_of('/', slash - 1);
                if (auto* g = gw::find_game(f.name.substr(up == std::string::npos ? 0 : up + 1, slash - (up == std::string::npos ? 0 : up + 1))))
                    if (auto& slot = found[g->id].second; slot.empty()) slot = f.folder;
            }
        }
    for (auto& [id, path] : broken) {
        auto& z = found[id];
        if (z.first.empty()) z.first = path; else if (z.second.empty()) z.second = path; // likely its artwork
    }
    return found;
}

void App::load_index() {
    std::ifstream f(fs::u8path(pref + "library.txt"));
    Found found;
    for (std::string id, rom, art; std::getline(f, id) && std::getline(f, rom) && std::getline(f, art);) {
#ifdef GW_IOS
        rom = ios_here(rom); art = ios_here(art);
#endif
        found[id] = {rom, art};
    }
    set_games(found);
}

void App::set_games(const Found& found, bool force) {
    if (found != known) {
        std::ofstream f(fs::u8path(pref + "library.txt"));
        for (auto& [id, z] : found) f << id << "\n" << z.first << "\n" << z.second << "\n";
        known = found;
    } else if (!games.empty() && !force) return;
    std::error_code ec;
    std::vector<Entry> next;
    for (auto* g : gw::all_games()) {
        const auto f = found.find(g->id);
        if (f == found.end() || f->second.first.empty()) continue;
        Entry e;
        e.info = g; e.rom = f->second.first; e.art = art_for(g->id, f->second.second);
        if (auto* old = entry(g->id)) {
            if (old->rom == e.rom && old->art == e.art) {
                e.thumb = std::move(old->thumb); e.halo = std::move(old->halo); e.unit = old->unit;
                e.thumb_wanted = old->thumb_wanted; e.thumb_read = old->thumb_read; e.thumb_known = old->thumb_known;
                e.thumb_stale = old->thumb_stale; // not thumb_failed: it may work now, nor thumb_checked
            } else { fs::remove(fs::u8path(thumb_path(*g)), ec); fs::remove(fs::u8path(thumb_note(*g)), ec); } // new files, new picture
        }
        next.push_back(std::move(e));
    }
    games = std::move(next);
}

// --- imported artwork --------------------------------------------------------

std::string App::art_for(const std::string& id, const std::string& in_folders) const {
    const auto extra = extra_art.find(id);
    const std::string& scanned = extra == extra_art.end() ? in_folders : extra->second;
    const auto it = packs.find(id);
    if (it == packs.end()) return scanned;
    for (auto p = it->second.rbegin(); p != it->second.rend(); ++p) {
        const std::string path = own_path(*p);
        std::error_code ec;
        if (path.find("content://") != std::string::npos || fs::exists(fs::u8path(path), ec)) return path;
    }
    return scanned; // moved or on an unplugged drive; the choice is kept for when it is back
}

void App::load_packs() {
    std::ifstream f(fs::u8path(pref + "artwork.txt"));
    std::set<std::string> used;
    for (std::string id, p; std::getline(f, id) && std::getline(f, p);) if (gw::find_game(id)) { packs[id].push_back(p); used.insert(p); }
    // copies left over from an import that was cut short
    std::error_code ec;
    for (fs::directory_iterator it(fs::u8path(pref + "art"), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        const auto age = fs::file_time_type::clock::now() - it->last_write_time(e2);
        if (!used.count("@art/" + it->path().filename().u8string()) && !e2 && age > std::chrono::hours(1) && it->is_regular_file(e2)) fs::remove(it->path(), e2);
    }
}

void App::save_packs() {
    const auto path = fs::u8path(pref + "artwork.txt"), tmp = fs::u8path(pref + "artwork.tmp");
    std::ofstream f(tmp);
    for (auto& [id, list] : packs) for (auto& p : list) f << id << "\n" << p << "\n";
    f.close();
    std::error_code ec;
    if (f) fs::rename(tmp, path, ec);
    if (!f || ec) SDL_Log("artwork.txt could not be saved");
}

void App::use_pack(const std::string& id, const std::string& path) {
    auto& list = packs[id];
    list.erase(std::remove(list.begin(), list.end(), path), list.end());
    list.push_back(path);
    std::error_code ec;
    while (list.size() > 3) { // two steps back are enough; do not fill the disk
        if (list.front().rfind("@art/", 0) == 0) fs::remove(fs::u8path(own_path(list.front())), ec);
        list.erase(list.begin());
    }
}

bool App::undo_art(const std::string& id) {
    const auto it = packs.find(id);
    if (it == packs.end() || it->second.empty()) return false;
    const std::string p = it->second.back();
    it->second.pop_back();
    if (it->second.empty()) packs.erase(it);
    save_packs();
    set_games(known, true);
    std::error_code ec;
    if (p.rfind("@art/", 0) == 0) fs::remove(fs::u8path(own_path(p)), ec); // only ever the app's own copy
    return true;
}

void App::start_import(std::vector<Source> chosen, const std::string& game) {
    if (chosen.empty()) return;
    importing = true;
    say("Importing artwork...");
    importer->post([this, chosen, game] {
        const auto report = import_packs(chosen, pref, game, stop, [this](int n, int of) {
            if (of > 1) finish([this, n, of] { say("Importing artwork: " + std::to_string(n + 1) + " of " + std::to_string(of)); });
        });
        finish([this, report] { importing = false; import_done(report); });
    });
}

void App::import_done(const ImportReport& r) {
    int shown = 0;
    for (auto& i : r.added) { use_pack(i.game, i.path); }
    if (!r.added.empty()) { save_packs(); set_games(known, true); }
    for (auto& i : r.added) shown += entry(i.game) != nullptr;
    auto skipped = r.skipped;
    for (auto& u : r.unknown) {
        if (games.empty()) skipped.push_back(u.name + ": could not tell which game it is for. Add your games first");
        else asks.push_back(u);
    }
    const auto count = [](size_t n) { return std::to_string(n) + (n == 1 ? " game" : " games"); };
    std::string text;
    if (r.added.size() == 1 && shown) text = "Added artwork for " + std::string(gw::find_game(r.added[0].game)->title) + ".";
    else if (shown) text = "Added artwork for " + count(shown) + ".";
    if (const size_t later = r.added.size() - shown) text += (text.empty() ? "" : " ") + std::string("Saved artwork for ") + count(later) + (later == 1 ? " that is not in the library yet." : " that are not in the library yet.");
    if (text.empty() && !skipped.empty()) text = "No artwork added.";
    say(text);
    if (skipped.empty()) return;
    Panel p;
    p.title = text;
    p.lines.push_back(skipped.size() == 1 ? "Skipped:" : "Skipped " + std::to_string(skipped.size()) + ":");
    for (size_t i = 0; i < skipped.size() && i < 6; i++) p.lines.push_back(skipped[i] + ".");
    if (skipped.size() > 6) p.lines.push_back("and " + std::to_string(skipped.size() - 6) + " more.");
    p.choices.push_back({"OK", [] {}});
    message.clear(); notice.clear();
    open_panel(std::move(p));
}

void App::answer(const std::string& game) {
    if (asks.empty()) return;
    const Source s = asks.front();
    asks.pop_front();
    if (!game.empty()) start_import({s}, game); else say("Skipped " + s.name + ".");
}

void App::dropped(const std::vector<std::string>& paths) {
    say("Looking at what you dropped...");
    importer->post([this, paths] {
        std::vector<Source> art;
        std::vector<std::string> dirs;
        std::error_code ec;
        for (auto& path : paths) {
            const auto p = fs::u8path(path);
            const std::string name = p.filename().empty() ? p.parent_path().filename().u8string() : p.filename().u8string();
            bool roms = false;
            if (fs::is_directory(p, ec)) {
                for (auto& [id, z] : scan({path})) roms |= !z.first.empty();
                if (!roms) { // no games: artwork, unless there is none of that either
                    bool any = false;
                    for (auto& f : gw::Zip::list(path)) {
                        const auto e = fs::u8path(f.name).extension().u8string();
                        if (!SDL_strcasecmp(e.c_str(), ".lay") || !SDL_strcasecmp(e.c_str(), ".7z")) any = true;
                        else if (!any && !SDL_strcasecmp(e.c_str(), ".zip")) { const auto z = gw::Zip::open(f.path); any = !z || !gw::layout_name(*z).empty(); }
                    }
                    roms = !any;
                }
            } else if (fs::exists(p, ec) && !SDL_strcasecmp(p.extension().u8string().c_str(), ".zip")) {
                const auto z = gw::Zip::open(path);
                roms = z && gw::layout_name(*z).empty() && recognise(name, nullptr);
            }
            if (roms || !fs::exists(p, ec)) dirs.push_back(path); else art.push_back({name, path});
        }
        finish([this, art, dirs] {
            for (auto& d : dirs) add_folder(d);
            start_import(art);
        });
    });
}

// --- box with choices --------------------------------------------------------

void App::art_panel(const Entry* playing) {
    Panel p;
    p.title = "Import artwork";
    p.lines = {"Choose artwork packs: .zip files, or a folder of packs. They replace the artwork in use now."};
    p.choices.push_back({"Choose files", [this] { open_art_dialog(*this); }});
    p.choices.push_back({"Choose a folder", [this] { open_folder_dialog(*this, true); }});
    if (playing) if (const auto it = packs.find(playing->info->id); it != packs.end())
        p.choices.push_back({it->second.size() > 1 ? "Back to the artwork before" : "Back to the original artwork", [this, id = std::string(playing->info->id)] {
            if (undo_art(id)) say("Imported artwork removed.");
        }});
    p.choices.push_back({"Cancel", [] {}});
    open_panel(std::move(p));
}

// A long text, its lines put together for one width
struct Reading { Scroller scroll; float width = 0; std::vector<std::pair<std::string, bool>> lines; };

bool App::panel_event(const SDL_Event& e) {
    if (!panel) return false;
    const int n = int(panel->choices.size());
    const auto move = [&](int d) { panel->sel = (panel->sel + d + n) % n; second_dirty = true; };
    const auto pick = [&](int i) { const auto f = panel->choices[i].second; panel.reset(); second_dirty = true; f(); };
    if (!panel->text.empty()) { // up and down, left and right are for reading
        const auto read = [&](float by) { reading->scroll.by(by); redraw(); second_dirty = true; return true; };
        const float line = 66 * s, sheet = h * .6f;
        if (e.type == SDL_EVENT_MOUSE_WHEEL) return read(-e.wheel.y * 60 * s);
        if (e.type == SDL_EVENT_KEY_DOWN) switch (e.key.scancode) {
        case SDL_SCANCODE_UP: return read(-line);
        case SDL_SCANCODE_DOWN: return read(line);
        case SDL_SCANCODE_LEFT: case SDL_SCANCODE_PAGEUP: return read(-sheet);
        case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_PAGEDOWN: return read(sheet);
        default: break;
        }
        if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) switch (menu_button(e.gbutton.button, e.gbutton.which)) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return read(-line);
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return read(line);
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return read(-sheet);
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return read(sheet);
        default: break;
        }
    }
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
        switch (e.key.scancode) {
        case SDL_SCANCODE_UP: move(-1); break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_TAB: move(1); break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: if (!e.key.repeat) pick(panel->sel); break;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: case SDL_SCANCODE_BACKSPACE: if (!e.key.repeat) pick(n - 1); break; // the last choice never does anything
        default: break;
        }
        return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        switch (menu_button(e.gbutton.button, e.gbutton.which)) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: move(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: move(1); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: pick(panel->sel); break;
        case SDL_GAMEPAD_BUTTON_EAST: pick(n - 1); break;
        }
        return true;
    case SDL_EVENT_TEXT_INPUT: case SDL_EVENT_MOUSE_WHEEL: case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: return true;
    }
    return false; // releases still reach the game
}

void App::with_panel(const std::function<void()>& draw) {
    if (!panel) { draw(); return; }
    const bool c = clicked, p = pressed;
    const float x = mx, y = my;
    clicked = pressed = false; mx = my = -1;
    draw();
    clicked = c; pressed = p; mx = x; my = y;
    if (!panel) return;
    g->fill({0, 0, w, h}, {theme.back.r, theme.back.g, theme.back.b, 170});
    if (!panel->text.empty()) { read_panel(); return; }
    const float bw = std::min(460 * s, w - 32 * s), inner = bw - 48 * s, size = 16 * s, row = std::min(46 * s, (h - 100 * s) / panel->choices.size()); // a small window: closer together
    std::vector<std::string> lines;
    for (auto& text : panel->lines) {
        std::istringstream words(text);
        std::string line;
        for (std::string word; words >> word;) {
            if (!line.empty() && g->text_width(line + " " + word, size) > inner) { lines.push_back(line); line.clear(); }
            line += (line.empty() ? "" : " ") + g->fit(word, size, inner);
        }
        lines.push_back(line);
    }
    const size_t room = size_t(std::max(1.f, (h - 100 * s - row * panel->choices.size()) / (22 * s)));
    if (lines.size() > room) lines.resize(room);
    const float bh = 76 * s + lines.size() * 22 * s + row * panel->choices.size();
    const SDL_FRect b{(w - bw) / 2, (h - bh) / 2, bw, bh};
    covers(panel->id, b);
    g->outline(b, 12 * s, std::max(1.f, 1.5f * s), theme.ink, theme.raised);
    float ty = b.y + 22 * s;
    const float mark = panel->logo && logo ? 38 * s : 0;
    if (mark > 0) logo->draw(*g, {b.x + 24 * s, ty - 8 * s, mark, mark}, theme.ink, theme.soft);
    g->text(g->fit(panel->title, 22 * s, inner - mark * 1.2f, Weight::SemiBold), b.x + 24 * s + mark * 1.2f, ty, 22 * s, theme.ink, Weight::SemiBold);
    ty += 34 * s;
    for (auto& l : lines) { g->text(l, b.x + 24 * s, ty, size, theme.ink); ty += 22 * s; }
    ty += 8 * s;
    int hit = -1;
    for (int i = 0; i < int(panel->choices.size()); i++, ty += row)
        if (button({b.x + 24 * s, ty, inner, row - 8 * s}, g->fit(panel->choices[i].first, 15 * s, inner - 16 * s, Weight::SemiBold), i == panel->sel)) hit = i;
    if (hit >= 0) { const auto f = panel->choices[hit].second; panel.reset(); clicked = false; second_dirty = true; f(); }
}

void App::licences() {
    const auto all = [](const unsigned char* p, size_t n) { return std::string(reinterpret_cast<const char*>(p), n); };
    Panel p{"Licences", {}, {{"Close", [] {}}}};
    p.text = all(kLicence, sizeof kLicence) + "\n" + all(kNotices, sizeof kNotices);
    reading = std::make_shared<Reading>();
    open_panel(std::move(p));
}

void App::read_panel() {
    const float bw = std::min(640 * s, w - 24 * s), bh = h - 24 * s, in = 24 * s, inner = bw - 2 * in, size = 14 * s, row = 19 * s;
    const SDL_FRect b{(w - bw) / 2, 12 * s, bw, bh};
    if (reading->lines.empty() || reading->width != inner) { // put together once: the files are broken into lines for a wide page
        reading->width = inner;
        reading->lines.clear();
        std::istringstream in_text(panel->text);
        std::string part;
        const auto put = [&](std::string t, bool title) {
            t.erase(std::remove(t.begin(), t.end(), '`'), t.end());
            std::string line;
            std::istringstream words(t);
            for (std::string word; words >> word;) {
                if (!line.empty() && g->text_width(line + " " + word, title ? size * 1.2f : size, title ? Weight::SemiBold : Weight::Medium) > inner) { reading->lines.push_back({line, title}); line.clear(); }
                line += (line.empty() ? "" : " ") + word;
                while (g->text_width(line, size) > inner && line.size() > 8) { // a long address: goes on in the next line, whole
                    size_t n = line.size() - 1;
                    while (n > 1 && (g->text_width(line.substr(0, n), size) > inner || (line[n] & 0xc0) == 0x80)) n--;
                    reading->lines.push_back({line.substr(0, n), title});
                    line.erase(0, n);
                }
            }
            if (!line.empty()) reading->lines.push_back({line, title});
        };
        const auto end = [&] { if (!part.empty()) put(part, false); part.clear(); };
        for (std::string line; std::getline(in_text, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const auto first = line.find_first_not_of(' ');
            if (first == std::string::npos) { end(); if (!reading->lines.empty() && !reading->lines.back().first.empty()) reading->lines.push_back({"", false}); continue; }
            if (line[0] == '#') { end(); put(line.substr(line.find_first_not_of("# ")), true); continue; }
            const std::string t = line.substr(first);
            if (t.rfind("Copyright", 0) == 0 || t.rfind("- ", 0) == 0 || t.rfind("All rights reserved.", 0) == 0 || (t.size() > 2 && t[0] >= '0' && t[0] <= '9' && t[1] == '.')) end();
            part += (part.empty() ? "" : " ") + t;
        }
        end();
    }
    covers(panel->id, b);
    g->outline(b, 12 * s, std::max(1.f, 1.5f * s), theme.ink, theme.raised);
    g->text(panel->title, b.x + in, b.y + 20 * s, 22 * s, theme.ink, Weight::SemiBold);
    const float top = b.y + 58 * s, view = bh - 58 * s - 62 * s, all = float(reading->lines.size()) * row;
    reading->scroll.step(*this, top, view, all - view);
    const SDL_Rect clip{int(b.x), int(top), int(bw), int(view)};
    SDL_SetRenderClipRect(r, &clip);
    for (size_t i = size_t(std::max(0.f, reading->scroll.at / row)); i < reading->lines.size() && float(i) * row - reading->scroll.at < view; i++) {
        const auto& [t, title] = reading->lines[i];
        g->text(t, b.x + in, top + float(i) * row - reading->scroll.at, title ? size * 1.2f : size, theme.ink, title ? Weight::SemiBold : Weight::Medium);
    }
    SDL_SetRenderClipRect(r, nullptr);
    if (all > view) { const float bar = std::max(20 * s, view * view / all); g->round({b.x + bw - 10 * s, top + reading->scroll.at / (all - view) * (view - bar), 3 * s, bar}, 1.5f * s, theme.soft); }
    if (button({b.x + in, b.y + bh - 50 * s, inner, 38 * s}, panel->choices[0].first, true)) { const auto f = panel->choices[0].second; panel.reset(); clicked = false; second_dirty = true; f(); }
}

void App::toast() {
    if (message.empty()) return;
    const float size = 16 * s, tw = std::min(g->text_width(message, size, Weight::SemiBold), w - 72 * s);
    const SDL_FRect b{(w - tw) / 2 - 18 * s, h - 60 * s, tw + 36 * s, 40 * s};
    g->round(b, 10 * s, theme.ink);
    g->text(g->fit(message, size, tw + 1, Weight::SemiBold), b.x + 18 * s, b.y + 12 * s, size, theme.back, Weight::SemiBold);
}

Entry* App::entry(const std::string& id) {
    for (auto& e : games) if (id == e.info->id) return &e;
    return nullptr;
}

// Name, size and time of a file, or of what is in a folder: enough to notice another one in its place. "?": cannot be told.
std::string file_stamp(const std::string& path) {
    if (path.empty()) return "-";
    const auto cut = path.find_last_of("/\\");
    const std::string name = path.substr(cut == std::string::npos ? 0 : cut + 1);
    std::string size = "?", time = "?";
#ifndef _WIN32
    if (path.find("content://") != std::string::npos) {
        struct stat st;
        const int fd = path.rfind("content://", 0) == 0 && gw::Zip::open_uri ? gw::Zip::open_uri(path) : -1;
        if (fd >= 0) {
            if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode)) { size = std::to_string((long long)st.st_size); if (st.st_mtime > 0) time = std::to_string((long long)st.st_mtime); }
            close(fd);
        }
        return name + "|" + size + "|" + time;
    }
#endif
    std::error_code ec;
    const fs::path p = fs::u8path(path);
    uint64_t bytes = 0;
    fs::file_time_type newest{};
    int n = 0;
    const auto add = [&](const fs::path& f) {
        std::error_code e1, e2;
        const auto b = fs::file_size(f, e1);
        const auto t = fs::last_write_time(f, e2);
        if (e1 || e2) return;
        if (!n++ || t > newest) newest = t;
        bytes += b;
    };
    if (fs::is_directory(p, ec)) { for (fs::directory_iterator it(p, ec), end; !ec && it != end && n < 2000; it.increment(ec)) add(it->path()); }
    else add(p);
    if (n) { size = std::to_string(bytes); time = std::to_string((long long)newest.time_since_epoch().count()); }
    return name + "|" + size + "|" + time;
}

namespace {
constexpr const char* kThumbs = "1"; // another number: all are made again

std::string thumb_stamp(const std::string& rom, const std::string& art, const char* labels) { return std::string(kThumbs) + labels + "|" + file_stamp(rom) + "|" + file_stamp(art); }
// What its labels are in: those made before there was a choice are made again
const char* labels_in(const App& a, const gw::GameInfo& g) { return !has_own_labels(g) ? "" : a.own_labels.count(g.id) ? "own" : "English"; }

bool same_stamp(const std::string& a, const std::string& b) {
    std::istringstream x(a), y(b);
    std::string s, t;
    for (;;) {
        const bool more = bool(std::getline(x, s, '|')), too = bool(std::getline(y, t, '|'));
        if (more != too) return false;
        if (!more) return true;
        if (s != t && s != "?" && t != "?") return false;
    }
}

App::Pixels read_thumb(const std::string& file) {
    std::ifstream f(fs::u8path(file), std::ios::binary);
    const gw::Bytes b((std::istreambuf_iterator<char>(f)), {});
    App::Pixels out;
    int n;
    unsigned char* px = b.empty() ? nullptr : stbi_load_from_memory(b.data(), int(b.size()), &out.w, &out.h, &n, 4);
    if (!px) return {};
    out.rgba.assign(px, px + size_t(out.w) * out.h * 4);
    stbi_image_free(px);
    return out;
}

void write_thumb(const App::Pixels& px, const std::string& file, const std::string& note, const std::string& stamp) {
    std::error_code ec;
    fs::remove(fs::u8path(note), ec); // without it the picture counts as old
    const auto put = [](void* to, void* data, int size) { static_cast<std::ofstream*>(to)->write(static_cast<const char*>(data), size); };
    bool ok = false;
    {
        std::ofstream f(fs::u8path(file + ".tmp"), std::ios::binary);
        ok = stbi_write_png_to_func(put, &f, px.w, px.h, 4, px.rgba.data(), px.w * 4) != 0 && f.good();
    }
    if (ok) fs::rename(fs::u8path(file + ".tmp"), fs::u8path(file), ec);
    if (ok && !ec) std::ofstream(fs::u8path(note), std::ios::binary) << stamp; else fs::remove(fs::u8path(file + ".tmp"), ec);
}
} // namespace

App::Pixels App::make_thumb(GameData&& d) {
    GameView v(std::make_unique<GameData>(std::move(d)));
    v.upload(r);
    const int w2 = 1200, h2 = 960;
    Texture target(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w2, h2));
    if (!target) return {};
    SDL_SetRenderTarget(r, target.get());
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    v.update(ghost);
    v.draw(r, {0, 0, float(w2), float(h2)});
    SDL_Surface* raw = SDL_RenderReadPixels(r, nullptr);
    SDL_SetRenderTarget(r, nullptr);
    SDL_Surface* px = raw && raw->format != SDL_PIXELFORMAT_RGBA32 ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : raw;
    if (px != raw) SDL_DestroySurface(raw);
    if (!px) return {};
    Pixels half{std::vector<uint8_t>(size_t(w2 / 2) * (h2 / 2) * 4), w2 / 2, h2 / 2};
    const auto* src = static_cast<const uint8_t*>(px->pixels);
    for (int y = 0; y < h2 / 2; y++)
        for (int x = 0; x < w2 / 2; x++)
            for (int c = 0; c < 4; c++) {
                const uint8_t* p = src + size_t(y) * 2 * px->pitch + x * 8 + c;
                half.rgba[(size_t(y) * (w2 / 2) + x) * 4 + c] = uint8_t((p[0] + p[4] + p[px->pitch] + p[px->pitch + 4] + 2) / 4);
            }
    SDL_DestroySurface(px);
    return half;
}

void App::show_thumb(Entry& e, const Pixels& px) {
    if (px.rgba.empty()) return;
    Texture t(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, px.w, px.h));
    if (!t) return;
    SDL_UpdateTexture(t.get(), nullptr, px.rgba.data(), px.w * 4);
    SDL_SetTextureBlendMode(t.get(), SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    e.thumb = std::move(t);
    e.halo = Halo::make(r, px.rgba.data(), px.w, px.h, px.w * 4);
    int x0 = px.w, y0 = px.h, x1 = 0, y1 = 0;
    for (int y = 0; y < px.h; y++) for (int x = 0; x < px.w; x++) if (px.rgba[(size_t(y) * px.w + x) * 4 + 3] > 40) x0 = std::min(x0, x), x1 = std::max(x1, x + 1), y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
    e.unit = x1 > x0 ? SDL_FRect{float(x0) / px.w, float(y0) / px.h, float(x1 - x0) / px.w, float(y1 - y0) / px.h} : SDL_FRect{0, 0, 1, 1};
    second_dirty = true;
    redraw();
}

void App::thumbs_tick(const std::vector<int>& near) {
    // Those read from disk, as many as fit into a few milliseconds
    for (const uint64_t start = SDL_GetTicksNS(); !thumbs_read_.empty() && SDL_GetTicksNS() - start < 4'000'000;) {
        const auto [id, px] = std::move(thumbs_read_.front());
        thumbs_read_.pop_front();
        if (auto* e = entry(id); e && !e->thumb) show_thumb(*e, px);
    }
    if (!thumbs_read_.empty()) redraw();
    std::vector<int> order;
    for (int i : near) if (i < int(games.size())) order.push_back(i);
    for (int i = 0; i < int(games.size()); i++) order.push_back(i);
    for (int i : order) { // all are read before any is made
        auto& e = games[size_t(i)];
        if (e.thumb_read) continue;
        e.thumb_read = true;
        worker->post([this, id = std::string(e.info->id), file = thumb_path(*e.info)] {
            auto px = std::make_shared<Pixels>(read_thumb(file));
            finish([this, id, px] { if (auto* e = entry(id)) { e->thumb_known = true; if (!px->rgba.empty()) thumbs_read_.emplace_back(id, std::move(*px)); } });
        });
    }
    for (int i : order) {
        auto& e = games[size_t(i)];
        if (e.thumb_checked || !e.thumb_known) continue;
        e.thumb_checked = true;
        worker->post([this, id = std::string(e.info->id), rom = e.rom, art = e.art, note = thumb_note(*e.info), in = labels_in(*this, *e.info)] {
            std::string was;
            std::getline(std::ifstream(fs::u8path(note)), was);
            if (!same_stamp(was, thumb_stamp(rom, art, in))) finish([this, id, rom, art] { if (auto* e = entry(id); e && e->rom == rom && e->art == art) e->thumb_stale = true; });
        });
    }
    // Missing ones first, then those that are out of date, which stay in place meanwhile
    for (const bool stale : {false, true}) for (int i : order) {
        if (thumbs_making_ > worker->threads()) return; // one waits, so that no thread is idle
        auto& e = games[size_t(i)];
        const bool there = e.thumb || std::any_of(thumbs_read_.begin(), thumbs_read_.end(), [&](const auto& t) { return t.first == e.info->id; });
        if (!e.thumb_known || e.thumb_wanted || e.thumb_failed || (stale ? !e.thumb_stale : there)) continue;
        e.thumb_wanted = true;
        e.thumb_stale = false;
        thumbs_making_++;
        worker->post([this, id = std::string(e.info->id), info = e.info, rom = e.rom, art = e.art, file = thumb_path(*e.info), note = thumb_note(*e.info), in = labels_in(*this, *e.info), own = own_labels.count(e.info->id) > 0] {
            const std::string stamp = thumb_stamp(rom, art, in);
            std::shared_ptr<GameData> d = load_game(*info, rom, art, "", 1400, false, true, own);
            if (d->error.empty()) { // play a few seconds so the picture shows a game in progress
                auto& m = *d->machine;
                m.run(32768 * 3);
                m.press(gw::Action::GameA, true); m.run(8000);
                m.press(gw::Action::GameA, false); m.run(32768 * 6);
            }
            finish([this, d, id, rom, art, file, note, stamp] {
                thumbs_making_--;
                auto* e = entry(id);
                if (!e) return;
                e->thumb_wanted = false;
                if (e->rom != rom || e->art != art) return; // the artwork was replaced meanwhile
                e->error = d->error;
                auto px = std::make_shared<Pixels>(d->error.empty() ? make_thumb(std::move(*d)) : Pixels{});
                if (px->rgba.empty()) { e->thumb_failed = true; return; }
                show_thumb(*e, *px);
                worker->post([px, file, note, stamp] { write_thumb(*px, file, note, stamp); }, true);
            });
        });
    }
}

void App::run_finished() {
    std::vector<std::function<void()>> now;
    { std::lock_guard<std::mutex> l(done_m); now.swap(done); }
    for (auto& f : now) f();
    if (!now.empty()) redraw();
}

bool App::button(const SDL_FRect& b, const std::string& label, bool on, float high) {
    const bool hot = hover(b);
    const Color inside = on ? theme.ink : hot ? theme.raised : theme.back;
    g->outline(b, 6 * s, std::max(1.f, 1.5f * s), theme.ink, inside);
    const float size = high * s;
    g->text(label, b.x + (b.w - g->text_width(label, size, Weight::SemiBold)) / 2, b.y + (b.h - size) / 2, size, on ? theme.back : theme.ink, Weight::SemiBold);
    return hot && clicked;
}

void App::apply_mode() {
    const bool dark = mode == Mode::Dark || (mode == Mode::System && SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK);
    theme = dark ? kDark : kLight;
    second_colour(theme.back.r, theme.back.g, theme.back.b);
    second_dirty = true;
}

// The system shows its start picture before the app runs: in the colours chosen here.
void App::system_mode() {
#ifdef __ANDROID__
    android_mode(mode == Mode::Light ? "light" : mode == Mode::Dark ? "dark" : "system");
#endif
}

void App::next_mode(int way) {
    constexpr Mode all[] = {Mode::Light, Mode::Dark, Mode::System};
    const int now = mode == Mode::Light ? 0 : mode == Mode::Dark ? 1 : 2;
    mode_fixed = false;
    mode = all[(now + 3 + way) % 3];
    apply_mode();
    save_settings();
    system_mode();
}

void App::toggle_mode() {
    mode_fixed = false;
    mode = dark() ? Mode::Light : Mode::Dark;
    apply_mode();
    save_settings();
    system_mode();
}

// Shows what a press brings: the moon while it is light.
bool App::mode_button(const SDL_FRect& b, bool on) {
    const bool hit = button(b, "", on);
    const float size = std::round(22 * s);
    g->icon(dark() ? Icon::Sun : Icon::Moon, b.x + (b.w - size) / 2, b.y + (b.h - size) / 2, size, on ? theme.back : theme.ink);
    return hit;
}

// --- what lies over the screen -----------------------------------------------

void App::press_begins() {
    const bool in = modal.display == drawing && hover(modal.box);
    outside_[drawing] = modal.id && !in ? modal.id : 0;
}

void App::press_ends() {
    const int from = outside_[drawing];
    outside_[drawing] = 0;
    if (!from || from != modal.id || (modal.display == drawing && hover(modal.box))) return;
    dismissed = from;
    clicked = false;
    second_dirty = true;
    redraw();
}

void App::leave_panel() {
    if (!panel || panel->stays) return;
    const auto f = panel->choices.back().second;
    panel.reset();
    second_dirty = true;
    redraw();
    f();
}

int App::page() {
    std::string now = where ? where() : "";
    if (panel) now += " panel" + std::to_string(panel->id);
    if (now != page_name_) { page_name_ = std::move(now); page_++; }
    return page_;
}

int App::arrives(int display, int id, int phase, float x, float y) {
    const int now = page();
    const uint64_t time = SDL_GetTicksNS();
    auto& l = last_[display];
    const auto near = [&] { return std::abs(x - l.x) + std::abs(y - l.y) < 24 * (display ? second.scale : window_s); };
    if (phase == 0) {
        const bool again = l.page >= 0 && l.page != now && near() && shown_at_ < l.at + 600000000 && time - std::max(shown_at_, l.at) < 350000000; // since both it was lifted and the page was there to see; and it was that contact that led there
        const bool good = shown_ == now && !again;
        fingers_[id] = good ? now : -1;
        l = {again ? l.page : good ? now : -1, x, y, time};
    } else if (phase == 2 && near()) l.at = time;
    const auto f = fingers_.find(id);
    const int of = f == fingers_.end() ? -1 : f->second;
    if (phase == 2 && f != fingers_.end()) fingers_.erase(f);
    return of;
}

void App::settle() {
    if (clicked && click_page_ != page()) clicked = false;
    if (lead_[drawing] < 0 || counts(lead_[drawing])) return;
    if (lead_[drawing] > 0) mx = my = -1;
    pressed = false;
    drags[drawing].down = false;
    lead_[drawing] = -1;
    outside_[drawing] = 0;
}

void App::drag(int phase, float x, float y, int of, uint64_t at, bool mouse) {
    auto& d = drags[drawing];
    if (!at) at = SDL_GetTicksNS();
    if (phase == 0) { d = {d.number + 1, of, true, false, mouse, x, y, y, 0, {{at, y}}}; return; }
    if (!d.down || d.mouse != mouse) return;
    d.now = y;
    d.far |= std::abs(x - d.x) + std::abs(y - d.y) >= 14 * s;
    d.way.push_back({std::max(at, d.way.back().first), y});
    if (phase != 2) { if (d.way.size() > 400) d.way.erase(d.way.begin(), d.way.begin() + 200); return; }
    d.down = false;
    if (!mouse && of != d.page) { d.far = true; return; } // taken away by the system, or its page is gone: nothing comes of it
    // how far it came in the last 80 ms: nothing, if it rested
    const uint64_t end = d.way.back().first, begin = end > 80000000 ? end - 80000000 : 0;
    size_t i = d.way.size() - 1;
    while (i > 0 && d.way[i - 1].first >= begin) i--;
    float y0 = d.way[i].second;
    uint64_t t0 = d.way[i].first;
    if (i > 0) { const auto& [t, was] = d.way[i - 1]; y0 = was + (y0 - was) * float(begin - t) / float(std::max<uint64_t>(1, t0 - t)); t0 = begin; }
    const float took = std::max(.01f, (end - t0) / 1e9f), v = (y - y0) / took;
    d.speed = mouse || !d.far || std::abs(v) < 60 * s ? 0 : std::clamp(v, -6000 * s, 6000 * s);
}

void Scroller::step(App& a, float top, float view, float most, bool mouse) {
    const auto& d = a.drags[a.drawing];
    const uint64_t now = SDL_GetTicksNS();
    const float dt = last_ ? std::min((now - last_) / 1e9f, .1f) : 0;
    last_ = now;
    if (d.number != press_) {
        press_ = d.number;
        held_ = d.page == a.page() && d.y > top && d.y < top + view && (mouse || !d.mouse);
        caught_ = held_ && moving();
        if (held_) { from_ = at; speed_ = 0; goal_ = -1; }
    }
    if (caught_ && a.clicked) a.clicked = false; // that touch only stopped the list
    if (held_) {
        at = from_ - (d.now - d.y);
        if (!d.down) { held_ = false; speed_ = d.page == a.page() ? -d.speed : 0; }
    } else if (goal_ >= 0) {
        goal_ = std::min(goal_, std::max(0.f, most));
        at += (goal_ - at) * (1 - std::exp(-dt * 18));
        if (std::abs(goal_ - at) < .3f) { at = goal_; goal_ = -1; }
    } else if (speed_ != 0) {
        constexpr float kSlow = .35f; // seconds
        const float left = std::exp(-dt / kSlow);
        at += speed_ * kSlow * (1 - left);
        speed_ *= left;
        if (std::abs(speed_) < 14 * a.s) speed_ = 0;
    }
    const float in = std::clamp(at, 0.f, std::max(0.f, most));
    if (in != at) { at = in; speed_ = 0; }
    if (moving()) { a.redraw(); if (a.drawing == 1) a.second_dirty = true; }
}

void App::touch(int id, int phase, float x, float y, int of, uint64_t at) {
    const bool good = of == page();
    if (phase == 0 ? good : lead_[drawing] == id) drag(phase, good ? x : drags[drawing].x, good ? y : drags[drawing].now, of, at, false);
    if (phase == 0) {
        if (!good) return;
        lead_[drawing] = id;
        mx = touch_x = x; my = touch_y = y;
        pressed = true;
        if (!at) at = SDL_GetTicksNS();
        const auto& u = up_[drawing]; // a finger that bounces is still the same tap: nobody taps twice this fast
        bounced_[drawing] = u.at && at - u.at < 75000000 && std::abs(x - u.x) + std::abs(y - u.y) < 24 * s;
        press_begins();
        return;
    }
    if (lead_[drawing] != id) return;
    if (good) { mx = x; my = y; }
    if (phase != 2) return;
    lead_[drawing] = -1;
    pressed = false;
    if (!good) { outside_[drawing] = 0; return; }
    // a tap, not the end of a scroll
    if (!drags[drawing].far && !bounced_[drawing]) { clicked = true; click_page_ = of; }
    up_[drawing] = {of, x, y, at ? at : SDL_GetTicksNS()};
    press_ends();
}

bool App::real_pad(SDL_JoystickID id) {
#ifdef __ANDROID__
    SDL_Gamepad* pad = SDL_GetGamepadFromID(id);
    SDL_Joystick* stick = pad ? SDL_GetGamepadJoystick(pad) : nullptr;
    // arrow keys and their centre are the buttons 0 and 11 to 14, those from 15 on exist on controllers only
    return stick && (SDL_GetNumJoystickAxes(stick) >= 2 || SDL_GetNumJoystickHats(stick) > 0 || SDL_GetNumJoystickButtons(stick) > 15
        || SDL_GamepadHasButton(pad, SDL_GAMEPAD_BUTTON_WEST) || SDL_GamepadHasButton(pad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER));
#else
    return SDL_GetGamepadFromID(id) != nullptr;
#endif
}

SDL_JoystickID App::helper_pad() const {
    const auto fit = [](SDL_JoystickID id) { // some devices only say that they are a controller
        SDL_Gamepad* p = id ? SDL_GetGamepadFromID(id) : nullptr;
        return p && real_pad(id) && (SDL_GamepadHasButton(p, SDL_GAMEPAD_BUTTON_DPAD_LEFT) || SDL_GamepadHasAxis(p, SDL_GAMEPAD_AXIS_LEFTX)) && SDL_GamepadHasButton(p, SDL_GAMEPAD_BUTTON_SOUTH) && SDL_GamepadHasButton(p, SDL_GAMEPAD_BUTTON_EAST);
    };
    if (fit(last_pad)) return helper_last_ = last_pad;
    if (fit(helper_last_)) return helper_last_; // a key was pressed in between
#ifdef GW_IOS // may report one that nobody holds
    return 0;
#else
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    const auto* one = ids ? std::find_if(ids, ids + n, fit) : nullptr;
    const SDL_JoystickID id = one && one != ids + n ? *one : 0;
    SDL_free(ids);
    return id;
#endif
}

bool App::fingers() const {
#ifdef GW_IOS
    return !last_pad; // it may report a controller that nobody holds
#else
    return handheld() && !has_pad();
#endif
}

std::vector<App::Turned> App::turns(float whole_w, float whole_h, SDL_FRect safe, const std::vector<SDL_FRect>& cuts, float point) {
    std::vector<Turned> r;
    const bool upright = whole_h > whole_w;
    const auto turn = [&](const auto& to) { std::vector<SDL_FRect> v; for (auto& b : cuts) v.push_back(to(b)); return v; };
    const auto left = [&](const SDL_FRect& b) { return SDL_FRect{b.y, whole_w - b.x - b.w, b.h, b.w}; };
    const auto right = [&](const SDL_FRect& b) { return SDL_FRect{whole_h - b.y - b.h, b.x, b.h, b.w}; };
    const auto round = [&](const SDL_FRect& b) { return SDL_FRect{whole_w - b.x - b.w, whole_h - b.y - b.h, b.w, b.h}; };
    if (safe.w >= whole_w && safe.h >= whole_h) {
        r.push_back({whole_h, whole_w, turn(left)});
        if (!cuts.empty()) r.push_back(upright ? Turned{whole_h, whole_w, turn(right)} : Turned{whole_w, whole_h, turn(round)}); // the camera is on either side then
        return r;
    }
    // iPhone: as much as the camera takes at the top is free on both sides when it is held sideways, and the game then goes down to the edge.
    if (upright) { const float side = safe.y > 24 * point ? safe.y : 0; r.push_back({whole_h - 2 * side, whole_w, {}}); }
    else { const float low = safe.x > 24 * point ? 34 * point : whole_h - safe.y - safe.h; r.push_back({whole_h, whole_w - safe.x - low, {}}); }
    return r;
}

bool App::has_pad() const {
    if (last_pad) return true;
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    const bool any = ids && std::any_of(ids, ids + n, real_pad);
    SDL_free(ids);
    return any;
}

void App::poll_second() {
    const SecondInfo now = second_info();
    if (now.generation != second.generation) { second_dirty = true; redraw(); } // also when it is gone
    if (now.w > 0 && second.w <= 0 && page_in >= kPageIn) page_in = 0; // it came later
    second = now;
    second_events = second_touches();
    for (auto& t : second_events) { t.page = arrives(1, 600 + t.id, t.phase, t.x, t.y); if ((t.phase == 2 && t.x < 0 && t.y < 0) || page_in < kPageIn) t.page = -1; } // cancelled, or nothing to be seen there yet
    if (!second_events.empty()) second_dirty = true;
    if (let_go) second_events.clear();
}

void App::draw_second(const std::function<void()>& draw) {
    if (!dual()) return;
    static float px = -1, py = -1, tx = 0, ty = 0; // this display's own finger
    static bool down = false;
    Texture target(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, second.w, second.h));
    if (!target) return;
    const float w0 = w, h0 = h, s0 = s, mx0 = mx, my0 = my, tx0 = touch_x, ty0 = touch_y;
    const bool c0 = clicked, p0 = pressed;
    w = float(second.w); h = float(second.h); s = second.scale;
    mx = px; my = py; touch_x = tx; touch_y = ty; pressed = down; clicked = false;
    drawing = 1;
    bool ended = false;
    for (auto& t : second_events) { touch(600 + t.id, t.phase, t.x, t.y, t.page, t.at); ended |= t.phase == 2; }
    ended &= lead_[1] < 0;
    if (lead_[1] >= 0) settle(); // its page may have gone since
    if (lead_[1] < 0 && !ended) { mx = my = -1; pressed = false; }
    SDL_SetRenderTarget(r, target.get());
    SDL_SetRenderDrawColor(r, theme.back.r, theme.back.g, theme.back.b, 255);
    SDL_RenderClear(r);
    second_dirty = ended; // draw once more without the finger
    draw();
    SDL_Surface* raw = SDL_RenderReadPixels(r, nullptr);
    SDL_SetRenderTarget(r, nullptr);
    SDL_Surface* rgba = raw && raw->format != SDL_PIXELFORMAT_RGBA32 ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : raw;
    if (rgba) second_present(static_cast<const uint8_t*>(rgba->pixels), rgba->w, rgba->h, rgba->pitch);
    if (rgba != raw) SDL_DestroySurface(rgba);
    SDL_DestroySurface(raw);
    if (ended) mx = my = -1;
    px = mx; py = my; tx = touch_x; ty = touch_y; down = pressed;
    w = w0; h = h0; s = s0; mx = mx0; my = my0; touch_x = tx0; touch_y = ty0; clicked = c0; pressed = p0;
    drawing = 0;
}

#ifdef __ANDROID__
void open_folder_dialog(App&, bool artwork) { android_pick_folder(artwork); }
void open_art_dialog(App&) { android_pick_art(); }
#elif defined(GW_IOS)
void open_folder_dialog(App& a, bool artwork) { ios_pick_folder(a, artwork); }
void open_art_dialog(App& a) { ios_pick_art(a); }
#else
static void SDLCALL folder_chosen(void* user, const char* const* list, int) {
    auto* a = static_cast<App*>(user);
    if (!list) { a->finish([a, e = std::string(SDL_GetError())] { a->say("Could not open the folder picker: " + e); }); return; }
    if (!*list) return; // cancelled
    a->finish([a, p = std::string(*list)] { a->add_folder(p); });
}
static void SDLCALL art_chosen(void* user, const char* const* list, int) {
    auto* a = static_cast<App*>(user);
    if (!list) { a->finish([a, e = std::string(SDL_GetError())] { a->say("Could not open the file picker: " + e); }); return; }
    std::vector<Source> chosen;
    for (; *list; list++) chosen.push_back({fs::u8path(*list).filename().u8string(), *list});
    a->finish([a, chosen] { a->start_import(chosen); });
}
void open_folder_dialog(App& a, bool artwork) { SDL_ShowOpenFolderDialog(artwork ? art_chosen : folder_chosen, &a, a.window, nullptr, false); }
void open_art_dialog(App& a) {
    static const SDL_DialogFileFilter kinds[] = {{"Artwork packs", "zip;lay;7z"}};
    SDL_ShowOpenFileDialog(art_chosen, &a, a.window, kinds, 1, nullptr, true);
}
#endif

} // namespace ui
