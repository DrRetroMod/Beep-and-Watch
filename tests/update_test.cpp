// The updater against a server on this computer that behaves well and badly: python3 tests/update_server.py LOG prints its port.
// Usage: gw-update-test PORT FOLDER LOG
#include "../app/update.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
using namespace ui::update;
static int bad = 0;
static void expect(bool ok, const std::string& what) { std::printf("%s %s\n", ok ? "ok    " : "FAILED", what.c_str()); if (!ok) bad++; }

int main(int argc, char** argv) {
    if (argc < 4) { std::fprintf(stderr, "gw-update-test PORT FOLDER LOG\n"); return 2; }
    const std::string port = argv[1], file = std::string(argv[2]) + "/update.apk";
    // versions
    const auto less = [](const char* a, const char* b) { const auto x = parse_version(a), y = parse_version(b); return x.valid && y.valid && compare(x, y) < 0 && compare(y, x) > 0; };
    expect(less("v0.0.2-alpha", "v0.0.10-alpha") && less("0.0.1-alpha", "v0.0.2-alpha") && less("v0.9.9", "v0.10.0") && less("v0.0.99", "v1.0.0"), "numbers by value");
    expect(less("v0.0.2-alpha", "v0.0.2") && less("v0.0.2", "v0.0.3-alpha") && less("v0.0.2-alpha", "v0.0.2-alpha.2") && less("v0.0.2-alpha.2", "v0.0.2-alpha.10") && less("v0.0.2-alpha", "v0.0.2-beta"), "suffixes");
    expect(less("0.0.8-alpha", "v0.1.0-beta") && less("0.0.8", "v0.1.0-beta") && less("0.1.0-beta", "v0.1.0") && less("0.1.0-beta", "v0.1.0-beta.2") && less("0.1.0-beta.2", "v0.1.0") && less("0.1.0-beta", "v0.1.1-beta"), "alpha, beta, final");
    expect(compare(parse_version("v0.0.2-alpha"), parse_version("0.0.2-alpha")) == 0, "with and without v");
    for (const char* t : {"", "v", "1", "1.2", "1.2.x", "v1.2.3.4", "v1.2.3-", "v1.2.3 alpha", "v1.2.3-a/b", "-1.0.0", "v99999999.0.0"}) expect(!parse_version(t).valid, std::string("not a version: \"") + t + "\"");
    // SHA-256: the standard's own examples
    const auto sum = [](const std::string& s) { Sha256 h; for (size_t i = 0; i < s.size(); i += 7) h.add(s.data() + i, std::min<size_t>(7, s.size() - i)); return h.hex(); };
    expect(sum("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" && sum("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
        && sum("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" && sum(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "SHA-256");
    // only https, only from this project's releases
    expect(!allowed("http://api.github.com/") && !allowed("file:///etc/passwd") && !allowed("http://127.0.0.1.example.com/") && allowed(source().api), "only https");
    expect(source().api == "https://api.github.com/repos/DrRetroMod/Beep-and-Watch/releases?per_page=30" && source().pages == "https://github.com/DrRetroMod/Beep-and-Watch/releases/", "the right project");

    Release r;
    std::string error;
    const auto ask = [&](const std::string& name, const std::string& at = "") {
        const std::string base = "http://127.0.0.1:" + (at.empty() ? port : at) + "/" + name + "/";
        use_source({base + "list", base + "releases/"});
        error.clear();
        return check("0.0.2-alpha", r, error);
    };
    expect(ask("newer") == Answer::Newer && r.tag == "v0.0.10-alpha" && !r.apk.empty() && r.page.find("/releases/tag/v0.0.10-alpha") != std::string::npos, "newer: the newest, not the first");
    expect(download(r, file, nullptr).empty() && std::filesystem::file_size(file) == size_t(r.size), "newer: downloaded and checked");
    std::filesystem::remove(file);
    for (const char* n : {"older", "equal", "empty", "draft", "oddtags"}) expect(ask(n) == Answer::None, std::string(n) + ": nothing new");
    expect(ask("final") == Answer::Newer && r.tag == "v0.0.2", "final: newer than its alpha");
    for (const char* n : {"malformed", "html", "object", "deep", "huge", "limited", "cutlist", "nowhere"}) { const auto a = ask(n); expect(a == Answer::Failed && !error.empty(), std::string(n) + ": " + error); }
    expect(ask("x", "1") == Answer::Failed && !error.empty(), "offline: " + error);
    for (const char* n : {"nodigest", "elsewhere", "othertag"}) expect(ask(n) == Answer::Newer && r.apk.empty() && !download(r, file, nullptr).empty(), std::string(n) + ": page only, nothing to download");
    for (const char* n : {"wrongdigest", "cutoff", "short", "long", "away", "missing"}) {
        const bool found = ask(n) == Answer::Newer && !r.apk.empty();
        const std::string e = download(r, file, nullptr);
        expect(found && !e.empty() && !std::filesystem::exists(file), std::string(n) + ": refused and deleted: " + e);
    }
    for (const char* n : {"moved", "moved301", "moved307"}) { expect(ask(n) == Answer::Newer && download(r, file, nullptr).empty(), std::string(n) + ": followed"); std::filesystem::remove(file); }
    // An app that still knows the project by its old name: it hears of the new version, and is sent to its page instead of installing it
    for (const char* n : {"renamed301", "renamed307"}) expect(ask(n) == Answer::Newer && r.tag == "v0.0.3" && r.apk.empty() && !r.page.empty(), std::string(n) + ": page only");
    std::filesystem::remove(file);
    ask("newer");
    int calls = 0;
    expect(download(r, file, [&](int64_t) { return ++calls < 2; }) == "stopped" && !std::filesystem::exists(file), "stopped by the user");
    // what was sent
    std::ifstream f(argv[3]);
    const std::string log((std::istreambuf_iterator<char>(f)), {});
    size_t agents = 0, asked = 0;
    for (size_t p = 0; (p = log.find("User-Agent: BeepWatch\n", p)) != std::string::npos; p++) agents++;
    for (size_t p = 0; p < log.size(); p = log.find('\n', p) + 1) { asked += log[p] == '/'; if (log.find('\n', p) == std::string::npos) break; }
    expect(agents > 10 && agents == asked && log.find("Cookie") == std::string::npos, "a plain User-Agent every time, no cookies");
    std::printf(bad ? "%d FAILED\n" : "all passed\n", bad);
    return bad != 0;
}
