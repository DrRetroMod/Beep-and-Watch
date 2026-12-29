#include "import.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <set>

namespace fs = std::filesystem;

namespace ui {
namespace {
constexpr uint64_t kMaxPack = 1ull << 30, kSpare = 200ull << 20;
constexpr size_t kMaxFiles = 5000;
constexpr int64_t kMaxViewPixels = 400'000'000;

std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
bool ends(const std::string& s, const char* e) { const std::string x = e; return s.size() > x.size() && lower(s).compare(s.size() - x.size(), x.size(), x) == 0; }
std::string base_name(const std::string& p) { const auto i = p.find_last_of("/\\"); return i == std::string::npos ? p : p.substr(i + 1); }
std::string stem(const std::string& p) { const auto b = base_name(p); return ends(b, ".zip") || ends(b, ".lay") ? b.substr(0, b.size() - 4) : b; }

// "Game & Watch: Fire (Silver)" -> key "fire", marks {"silver"}
struct Title { std::string key; std::set<std::string> marks; };
Title title_of(const std::string& text) {
    std::string t = lower(text);
    if (const auto c = t.find(':'); c != std::string::npos && (t.find("watch") < c || t.find("micro") < c)) t = t.substr(c + 1);
    if (const auto c = t.find('/'); c != std::string::npos) t = t.substr(0, c); // "Boxing/Punch-Out!!"
    Title out;
    std::string word;
    std::vector<std::string> words;
    bool inside = false;
    t += ' ';
    for (char c : t) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { word += c; continue; }
        if (c == '\'') continue;
        if (!word.empty()) {
            static const std::set<std::string> marks{"crystal", "panorama", "silver", "table", "new", "wide", "purple", "green"};
            const bool gold = word == "gold" && inside; // but Gold Cliff
            if (word == "green" && !inside) words.push_back(word); // Green House
            else if (marks.count(word) || gold) out.marks.insert(word);
            else if (word != "screen" && !inside) words.push_back(word);
            word.clear();
        }
        if (c == '(') inside = true;
        if (c == ')') inside = false;
    }
    for (auto& w : words) out.key += w;
    return out;
}

const gw::GameInfo* by_title(const std::string& text) {
    const Title want = title_of(text);
    if (want.key.empty()) return nullptr;
    const gw::GameInfo* hit = nullptr;
    for (auto* g : gw::all_games()) {
        const Title t = title_of(g->title);
        if (t.key != want.key || !std::includes(t.marks.begin(), t.marks.end(), want.marks.begin(), want.marks.end())) continue;
        if (hit) return nullptr; // more than one version
        hit = g;
    }
    return hit;
}
} // namespace

const gw::GameInfo* recognise(const std::string& name, const gw::Zip* pack) {
    std::string n = lower(stem(name));
    for (;;) {
        if (auto* g = gw::find_game(n)) return g;
        if (auto* g = gw::find_game("gnw_" + n)) return g;
        // "gnw_ball (1)", "gnw_ball copy", "gnw_ball-new"
        const auto cut = n.find_last_of(" (-.");
        if (cut == std::string::npos || n.rfind("gnw_", 0) != 0) break;
        n.resize(cut);
    }
    if (auto* g = by_title(stem(name))) return g;
    if (!pack) return nullptr;
    const std::string lay_name = gw::layout_name(*pack);
    if (auto* g = gw::find_game(lower(stem(lay_name)))) return g;
    const auto lay = pack->read(lay_name);
    if (!lay) return nullptr;
    const std::string text(lay->begin(), lay->end());
    const gw::GameInfo* hit = nullptr;
    for (size_t p = 0; (p = text.find("<!--", p)) != std::string::npos; p += 4) {
        const auto end = text.find("-->", p);
        if (end == std::string::npos) break;
        const std::string c = text.substr(p + 4, std::min<size_t>(end - p - 4, 200)), l = lower(c);
        if (l.find("game & watch:") == std::string::npos && l.find("micro vs") == std::string::npos) continue;
        auto* g = by_title(c);
        if (!g || (hit && hit != g)) return nullptr;
        hit = g;
    }
    return hit;
}

std::string check_pack(const std::string& path) {
    const auto pack = gw::Zip::open(path);
    if (!pack) return "damaged, or not a zip file";
    const auto names = pack->names();
    if (names.size() > kMaxFiles || pack->unpacked_size() > kMaxPack) return "too large to be an artwork pack";
    if (gw::layout_name(*pack).empty()) return "no artwork inside (no .lay file)";
    std::string err;
    const auto views = gw::read_pack(*pack, err);
    if (views.empty()) return "the layout cannot be used: " + err;
    std::map<std::string, int64_t> pixels; // -1: not in the pack
    std::string first_missing;
    bool usable = false;
    for (auto& v : views) {
        bool whole = false, lost = false;
        int64_t total = 0;
        std::set<std::string> counted;
        for (auto& i : v.items) {
            whole |= i.screen >= 0;
            if (i.image.empty() || !counted.insert(i.image).second) continue;
            auto it = pixels.find(i.image);
            if (it == pixels.end()) {
                bool there = false;
                const auto same = [](std::string a) { a = lower(a); std::replace(a.begin(), a.end(), '\\', '/'); return a; };
                for (auto& n : names) if (same(n) == same(i.image)) { there = true; break; }
                int64_t n = -1;
                if (there) {
                    const auto file = pack->read(i.image);
                    int w = 0, h = 0;
                    gw::Image img;
                    // A zip's checksum has just vouched for the contents; a loose file has none, so decode it.
                    if (!file || !gw::image_size(*file, w, h) || (pack->is_folder() && !gw::decode_image(*file, img, 256)))
                        return base_name(i.image) + " inside it is damaged or not a usable picture";
                    n = int64_t(w) * h;
                }
                it = pixels.emplace(i.image, n).first;
            }
            if (it->second < 0) { lost = true; if (first_missing.empty()) first_missing = i.image; }
            else total += it->second;
        }
        if (total > kMaxViewPixels) return "its pictures are too large";
        usable |= whole && !lost;
    }
    return usable ? "" : first_missing.empty() ? "no view shows the game's screen" : base_name(first_missing) + " is missing from it";
}

ImportReport import_packs(const std::vector<Source>& chosen, const std::string& pref, const std::string& game,
    const std::atomic<bool>& stop, const std::function<void(int, int)>& progress) {
    ImportReport out;
    std::vector<Source> packs;
    std::error_code ec;
    for (auto& c : chosen) {
        const bool local = c.path.rfind("content://", 0) != 0 && c.path.rfind("tree:", 0) != 0;
        if (c.in_place) { packs.push_back(c); continue; } // one pack, already looked at
        const bool folder = c.path.rfind("tree:", 0) == 0 || (local && fs::is_directory(fs::u8path(c.path), ec));
        if (folder) {
            const auto files = gw::Zip::list(c.path);
            std::set<std::string> seen;
            size_t before = packs.size(), archives = 0;
            for (auto& f : files) {
                const std::string b = base_name(f.name);
                if (b[0] == '.' || f.name.rfind("__MACOSX", 0) == 0) continue;
                if (ends(b, ".zip")) {
                    const auto z = gw::Zip::open(f.path);
                    if (z && gw::layout_name(*z).empty()) continue; // a ROM set
                    packs.push_back({b, f.path, true});
                } else if (ends(b, ".lay")) {
                    if (!seen.insert(f.folder).second) continue;
                    const auto up = f.name.find_last_of('/');
                    packs.push_back({up == std::string::npos ? c.name : base_name(f.name.substr(0, up)), f.folder, true});
                } else if (ends(b, ".7z") || ends(b, ".rar")) archives++;
            }
            if (packs.size() == before) out.skipped.push_back(c.name + ": no artwork packs in this folder" + (archives ? ". Unpack the .7z files first" : ""));
        } else if (ends(c.name, ".7z") || ends(c.name, ".rar") || ends(c.name, ".gz") || ends(c.name, ".tar")) {
            out.skipped.push_back(c.name + ": unpack this first, then import the folder it makes");
        } else if (ends(c.name, ".lay") && local) {
            const auto dir = fs::u8path(c.path).parent_path();
            packs.push_back({dir.filename().u8string(), dir.u8string(), true});
        } else packs.push_back(c);
    }

    std::map<std::string, std::string> used; // game -> the pack chosen for it
    int n = 0;
    for (auto& p : packs) {
        if (stop) break;
        progress(n++, int(packs.size()));
        const auto skip = [&](const std::string& why) { out.skipped.push_back(p.name + ": " + why); };
        const auto pack = gw::Zip::open(p.path);
        if (!pack) { skip(gw::Zip::file_size(p.path) ? "damaged, or not a zip file" : "could not be read"); continue; }
        if (gw::layout_name(*pack).empty()) {
            skip(gw::find_game(lower(stem(p.name))) ? "this is a game, not artwork" : "no artwork inside (no .lay file)");
            continue;
        }
        const auto* g = !game.empty() ? gw::find_game(game) : recognise(p.name, &*pack);
        if (g && used.count(g->id)) { skip("a second pack for " + std::string(g->title) + "; used " + used[g->id]); continue; }

        std::string path = p.path, own;
        if (!p.in_place && g) { // the original may be moved or deleted later
            const uint64_t size = gw::Zip::file_size(p.path);
            if (size > kMaxPack) { skip("too large to be an artwork pack"); continue; }
            fs::create_directories(fs::u8path(pref + "art"), ec);
            const auto room = fs::space(fs::u8path(pref + "art"), ec);
            if (!ec && room.available < size + kSpare) { skip("not enough free disk space"); continue; }
            const auto stamp = std::chrono::system_clock::now().time_since_epoch() / std::chrono::microseconds(1);
            own = std::string(g->id) + "-" + std::to_string(stamp) + ".zip";
            path = pref + "art/" + own + ".tmp";
            if (!gw::Zip::copy(p.path, path, kMaxPack)) { fs::remove(fs::u8path(path), ec); skip("could not be copied"); continue; }
        }
        // checks the copy, so a bad copy is caught too
        if (const auto why = check_pack(path); !why.empty()) { if (!own.empty()) fs::remove(fs::u8path(path), ec); skip(why); continue; }
        if (!g) { out.unknown.push_back(p); continue; }
        if (!own.empty()) {
            fs::rename(fs::u8path(path), fs::u8path(pref + "art/" + own), ec);
            if (ec) { fs::remove(fs::u8path(path), ec); skip("could not be saved"); continue; }
            path = "@art/" + own;
        }
        used[g->id] = p.name;
        out.added.push_back({g->id, path});
    }
    return out;
}

} // namespace ui
