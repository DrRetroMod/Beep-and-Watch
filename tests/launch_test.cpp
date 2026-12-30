// What front ends and links send, and what they must not be able to do. The table in docs/LAUNCHING.md is a promise: never change an expectation here.
#include "../app/launch.h"
#include "../import/zip.h"
#include "../core/machine.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace ui::launch;
static int bad = 0;
static void expect(bool ok, const std::string& what) { if (!ok) { std::printf("FAILED %s\n", what.c_str()); bad++; } }
static void game(const std::string& sent, const char* id, const char* path) {
    const Wanted w = parse(sent);
    const auto* g = game_named(w.name);
    expect(id ? g && std::string(g->id) == id : !g, sent + " -> " + w.name);
    expect(w.path == path, sent + " opens " + w.path);
}

int main() {
    // paths
    game("/roms/gameandwatch/gnw_dkong.zip", "gnw_dkong", "/roms/gameandwatch/gnw_dkong.zip");
    game("/r\xC3\xB6ms/G & W (all)/GNW_DKong.ZIP", "gnw_dkong", "/r\xC3\xB6ms/G & W (all)/GNW_DKong.ZIP");
    game("/roms/dkong.zip", "gnw_dkong", "/roms/dkong.zip");
    game("gnw_dkong", "gnw_dkong", "gnw_dkong");
    game("dkong", "gnw_dkong", "dkong");
    game("/roms/100%25/gnw_ball.zip", "gnw_ball", "/roms/100%25/gnw_ball.zip"); // a path is not an address
    // addresses
    game("content://com.android.externalstorage.documents/tree/primary%3AROMs/document/primary%3AROMs%2Fgnw%2Fgnw_dkong.zip", "gnw_dkong",
        "content://com.android.externalstorage.documents/tree/primary%3AROMs/document/primary%3AROMs%2Fgnw%2Fgnw_dkong.zip");
    game("content://org.es_de.frontend.files/storage/emulated/0/ROMs/gameandwatch/gnw_ball.zip", "gnw_ball", "content://org.es_de.frontend.files/storage/emulated/0/ROMs/gameandwatch/gnw_ball.zip");
    game("content://media/external/file/1234", nullptr, "content://media/external/file/1234");
    game("file:///storage/emulated/0/My%20Games/gnw_ball.zip", "gnw_ball",
#ifdef _WIN32
        "/storage/emulated/0/My Games/gnw_ball.zip");
    game("file:///C:/My%20Games/gnw_ball.zip", "gnw_ball", "C:/My Games/gnw_ball.zip");
    game("C:\\My Games\\gnw_ball.zip", "gnw_ball", "C:\\My Games\\gnw_ball.zip");
#else
        "/storage/emulated/0/My Games/gnw_ball.zip");
#endif
    game("file://localhost/a/gnw_ball.zip", "gnw_ball", "/a/gnw_ball.zip");
    // links
    game("beepwatch://play/gnw_dkong", "gnw_dkong", "");
    game("BeepWatch://play/dkong/", "gnw_dkong", "");
    game("beepwatch://play/gnw_dkong?from=x#y", "gnw_dkong", "");
    // a link names a game and nothing else
    for (const char* s : {"beepwatch://play/", "beepwatch://play", "beepwatch://", "beepwatch:gnw_dkong", "beepwatch://settings/gnw_dkong", "beepwatch://play/..%2F..%2Fgnw_dkong", "beepwatch://play//etc/passwd",
            "beepwatch://play/--data", "beepwatch://play/file:%2F%2F%2Fgnw_dkong"}) game(s, nullptr, "");
    // no game, and no harm
    for (const char* s : {" ", "/", "..", ".", "--data", "-e", "%", "%zz", "\n", "gnw_", "gnw_dkong/..", "file:", "tree:gnw", "@art/x"}) { const Wanted w = parse(s); expect(!game_named(w.name), std::string("no game: ") + s); }
    expect(parse(std::string("gnw_dkong\0.zip", 14)).path == "gnw_dkong" && parse("file:///a%00b").path == "/a%00b", "a zero byte does not hide the rest");
    expect(parse("/a/x\x1b[31m\n.zip").shown == "x[31m.zip" && parse(std::string(5000, 'x')).shown.size() == 80, "messages stay readable");
    {
        std::string wide = "a";
        for (int i = 0; i < 60; i++) wide += "\xC3\xA4";
        const std::string s = parse(wide).shown;
        expect(s.size() <= 80 && s.compare(s.size() - 5, 5, "\xC3\xA4...") == 0, "a letter is not cut in half");
    }
    // files
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "beepwatch-launch-test";
    fs::create_directories(dir);
    const std::string text = (dir / "gnw_ball.zip").u8string();
    std::ofstream(fs::u8path(text)) << "this is not a zip file, whatever its name says";
    expect(may_open(text) && !identify(text, gw::find_game("gnw_ball")), "a file that is no game");
    expect(!may_open(dir.u8string()) && !may_open("") && !may_open((dir / "none.zip").u8string()) && !identify(dir.u8string(), nullptr), "folders and missing files");
#ifndef _WIN32
    expect(!may_open("/dev/zero") && !identify("/dev/zero", nullptr), "a device");
#endif
    expect(!may_open("tree:/") && !may_open("content://x/gnw_ball.zip"), "addresses only Android can open");
    expect(art_beside(text, "gnw_ball").empty(), "no artwork folder");
    fs::remove_all(dir);
    { // the data of Crystal32, as the app was called
        const fs::path all = fs::temp_directory_path() / fs::u8path("beepwatch-d\xC3\xA4ta-test"), old = all / "Crystal32", now = all / "BeepWatch";
        fs::remove_all(all);
        const auto put = [](const fs::path& p, const std::string& t) { fs::create_directories(p.parent_path()); std::ofstream(p, std::ios::binary) << t; };
        const auto get = [](const fs::path& p) { std::ifstream in(p, std::ios::binary); return std::string(std::istreambuf_iterator<char>(in), {}); };
        const std::string was = old.u8string(), is = now.u8string();
        fs::create_directories(now / "states");
        expect(ui::adopt_old_data(is + "/") && !fs::exists(now / "settings.txt"), "old data: none");
        const std::string settings = "folder /games\nfolder " + was + "/art\nfolder " + was + "2/x\nvolume 0.4\n";
        put(old / "settings.txt", settings); put(old / "controls.txt", "pad * 1 2\n"); put(old / "library.txt", "gnw_ball\n/a.zip\n" + was + "/art/b.zip\n");
        put(old / "states/gnw_ball.sav", std::string("GWS2\0\1\2", 7)); put(old / "art/b.zip", "pictures"); put(old / "thumbs/x.png", "p"); put(old / "update.apk", "large");
        std::error_code none;
        fs::create_directories(now / "controls.txt"); // in the way
        expect(!ui::adopt_old_data(is) && !fs::exists(now / "settings.txt"), "old data: a copy that fails does not count");
        fs::remove_all(now / "controls.txt");
        expect(ui::adopt_old_data(is + "/"), "old data: copied");
        expect(get(now / "settings.txt") == "folder /games\nfolder " + is + "/art\nfolder " + was + "2/x\nvolume 0.4\n" && get(now / "library.txt") == "gnw_ball\n/a.zip\n" + is + "/art/b.zip\n", "old data: its own files are found in the new place");
        expect(get(now / "states/gnw_ball.sav").size() == 7 && get(now / "art/b.zip") == "pictures" && get(now / "thumbs/x.png") == "p" && get(now / "controls.txt") == "pad * 1 2\n" && !fs::exists(now / "update.apk"), "old data: saves, artwork, controls");
        expect(get(old / "settings.txt") == settings && get(old / "states/gnw_ball.sav").size() == 7, "old data: stays");
        put(now / "settings.txt", "volume 1\n");
        expect(ui::adopt_old_data(is) && get(now / "settings.txt") == "volume 1\n", "old data: only once");
        fs::remove_all(all, none);
    }
    // the newest request counts, once
    std::string s;
    expect(!take(s), "nothing asked");
    request("one"); request("two");
    expect(take(s) && s == "two" && !take(s), "newest request");
    // the promised exit codes
    expect(kDone == 0 && kBroken == 1 && kUsage == 2 && kNoGame == 3, "exit codes");
    // the promised names on Android
    std::ifstream f(fs::u8path(GW_SOURCE) / "android/app/src/main/AndroidManifest.xml");
    const std::string m{std::istreambuf_iterator<char>(f), {}};
    const auto a = m.find("android:name=\".GwActivity\" android:exported=\"true\"");
    expect(a != std::string::npos && m.find("android:scheme=\"beepwatch\" android:host=\"play\"", a) != std::string::npos, "the activity in the manifest");
    std::ifstream b(fs::u8path(GW_SOURCE) / "android/app/build.gradle");
    expect(std::string(std::istreambuf_iterator<char>(b), {}).find("applicationId 'app.beepwatch'") != std::string::npos, "the package name");
    std::printf(bad ? "%d failed\n" : "all passed\n", bad);
    return bad ? 1 : 0;
}
