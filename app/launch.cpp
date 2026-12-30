#include "launch.h"
#include "../import/artwork.h"
#include "../import/romset.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace ui::launch {
namespace {
constexpr uint64_t kLargest = 64u << 20; // the largest game file has less than 1 MB
std::mutex g_m;
std::string g_what;
bool g_new = false;

std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
bool starts(const std::string& s, const char* with) { const std::string w = with; return lower(s.substr(0, w.size())) == w; }
int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
std::string decoded(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        const int a = s[i] == '%' && i + 2 < s.size() ? hex(s[i + 1]) : -1, b = a >= 0 ? hex(s[i + 2]) : -1;
        if (b >= 0 && a * 16 + b != 0) { out += char(a * 16 + b); i += 2; } else out += s[i];
    }
    return out;
}
std::string last_part(const std::string& s, const char* ends) { const auto p = s.find_last_of(ends); return p == std::string::npos ? s : s.substr(p + 1); }
std::string printable(const std::string& s) {
    std::string out;
    for (char c : s) if (static_cast<unsigned char>(c) >= 32 && c != 127) out += c;
    if (out.size() > 80) { size_t n = 77; while (n > 0 && (static_cast<unsigned char>(out[n]) & 0xC0) == 0x80) n--; out = out.substr(0, n) + "..."; }
    return out;
}
} // namespace

Wanted parse(const std::string& given) {
    Wanted w;
    const std::string what = given.substr(0, given.find('\0'));
    std::string file;
    if (starts(what, "beepwatch:")) {
        const std::string play = "beepwatch://play/";
        if (starts(what, play.c_str())) file = decoded(what.substr(play.size(), what.find_first_of("/?#", play.size()) - play.size()));
        w.name = lower(file);
        w.shown = printable(file.empty() ? what : file);
        return w;
    }
    if (starts(what, "content://")) {
        w.path = "content" + what.substr(7);
        file = last_part(decoded(last_part(what.substr(0, what.find_first_of("?#")), "/")), "/:\\");
    } else if (starts(what, "file://")) {
        const auto slash = what.find('/', 7); // after the name of a computer, which is empty as a rule
        w.path = slash == std::string::npos ? "" : decoded(what.substr(slash));
#ifdef _WIN32
        if (w.path.size() > 2 && w.path[2] == ':') w.path.erase(0, 1);
#endif
    } else w.path = what;
    if (file.empty()) {
#ifdef _WIN32
        file = last_part(w.path, "/\\");
#else
        file = last_part(w.path, "/");
#endif
    }
    w.shown = printable(file.empty() ? what : file);
    const auto dot = file.find_last_of('.');
    w.name = lower(dot == std::string::npos || dot == 0 ? file : file.substr(0, dot));
    return w;
}

const gw::GameInfo* game_named(const std::string& name) {
    if (auto* g = gw::find_game(name)) return g;
    return gw::find_game("gnw_" + name);
}

bool may_open(const std::string& path) {
    if (path.empty()) return false;
#ifdef __ANDROID__
    if (path.rfind("content://", 0) == 0) return true;
    char* real = realpath(path.c_str(), nullptr); // no way round through links and ".."
    const std::string p = real ? real : "";
    std::free(real);
    if (p.rfind("/storage/", 0) != 0 && p.rfind("/mnt/media_rw/", 0) != 0) return false;
#endif
    std::error_code ec;
    return fs::is_regular_file(fs::u8path(path), ec);
}

const gw::GameInfo* identify(const std::string& path, const gw::GameInfo* hint) {
    if (!may_open(path) || gw::Zip::file_size(path) > kLargest) return nullptr;
    const auto zip = gw::Zip::open(path);
    if (!zip || zip->unpacked_size() > kLargest) return nullptr;
    std::string why;
    if (hint && gw::load_romset(*hint, *zip, why)) return hint;
    for (auto* g : gw::all_games()) if (g != hint && gw::load_romset(*g, *zip, why)) return g;
    return nullptr;
}

std::string art_beside(const std::string& path, const std::string& id) {
    if (path.rfind("content://", 0) == 0) return "";
    const auto dir = fs::u8path(path).parent_path() / "artwork";
    std::error_code ec;
    for (const auto& p : {dir / (id + ".zip"), dir / id}) {
        if (!fs::exists(p, ec)) continue;
        const auto pack = gw::Zip::open(p.u8string());
        if (pack && !gw::layout_name(*pack).empty()) return p.u8string();
    }
    return "";
}

void request(const std::string& what) { std::lock_guard<std::mutex> l(g_m); g_what = what; g_new = true; }
bool take(std::string& what) {
    std::lock_guard<std::mutex> l(g_m);
    if (!g_new) return false;
    what.swap(g_what);
    g_what.clear();
    g_new = false;
    return true;
}

// Windows gives a program with a window no way to print, unless it was started from a prompt or its output is read.
void print(std::FILE* to, const std::string& text) {
#ifdef _WIN32
    if (GetFileType(GetStdHandle(to == stderr ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE)) == FILE_TYPE_UNKNOWN && AttachConsole(ATTACH_PARENT_PROCESS)) {
        std::FILE* f = nullptr;
        freopen_s(&f, "CONOUT$", "w", to);
    }
#endif
    std::fputs(text.c_str(), to);
    std::fflush(to);
}

} // namespace ui::launch

namespace ui {
bool adopt_old_data(const std::string& folder) {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::string mine = folder;
    while (mine.size() > 1 && (mine.back() == '/' || mine.back() == '\\')) mine.pop_back();
    const fs::path to = fs::u8path(mine), from = to.parent_path() / "Crystal32";
    if (fs::exists(to / "settings.txt", ec) || !fs::is_regular_file(from / "settings.txt", ec)) return true;
    const std::string was = from.u8string(), is = to.u8string();
    const auto text = [&](const char* name, const char* as) { // these name files, some of them in this very folder
        std::ifstream in(from / name, std::ios::binary);
        if (!in) return !fs::exists(from / name, ec);
        std::string s((std::istreambuf_iterator<char>(in)), {});
        for (size_t p = 0; (p = s.find(was, p)) != std::string::npos;) {
            const char next = p + was.size() < s.size() ? s[p + was.size()] : '/';
            if (next != '/' && next != '\\') { p += was.size(); continue; }
            s.replace(p, was.size(), is);
            p += is.size();
        }
        std::ofstream out(to / as, std::ios::binary);
        out << s;
        out.close();
        return bool(out);
    };
    fs::create_directories(to, ec);
    for (const char* dir : {"states", "thumbs", "art"}) {
        if (!fs::is_directory(from / dir, ec)) continue;
        fs::copy(from / dir, to / dir, fs::copy_options::recursive | fs::copy_options::overwrite_existing | fs::copy_options::skip_symlinks, ec);
        if (ec) return false;
    }
    for (const char* name : {"controls.txt", "library.txt", "artwork.txt"}) if (!text(name, name)) return false;
    if (!text("settings.txt", "settings.tmp")) return false; // last: until it is there, nothing counts as copied
    fs::rename(to / "settings.tmp", to / "settings.txt", ec);
    return !ec;
}
} // namespace ui
