// Looks for a newer version among this project's releases on GitHub. Sends nothing but the request itself.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ui::update {

// "v0.0.10-alpha" -> 0.0.10, "alpha". Not valid: anything else.
struct Version { int n[3] = {0, 0, 0}; std::string pre; bool valid = false; };
Version parse_version(const std::string& tag);
int compare(const Version& a, const Version& b); // <0, 0, >0; a version is newer than its own "-alpha"

struct Release {
    std::string tag, page;                       // page: where a person can read about it and get it
    std::string apk, sha256;                     // empty when the release has none that can be trusted
    int64_t size = 0;
};
enum class Answer { Newer, None, Failed };
// The newest release in GitHub's list that is newer than `current`.
Answer choose(const std::string& json, const std::string& current, Release& out, std::string& error);

// Where things may come from. `root` is only ever something else in the tests.
#define GW_PROJECT "DrRetroMod/Beep-and-Watch" // on GitHub; the only place that says so
struct Source {
    std::string api = "https://api.github.com/repos/" GW_PROJECT "/releases?per_page=30";
    std::string pages = "https://github.com/" GW_PROJECT "/releases/";
};
const Source& source();
#ifdef GW_UPDATE_TEST
void use_source(const Source& s);
#endif

// One GET with a plain User-Agent; https only, also after being sent elsewhere. Blocks: not on the main thread.
// With `file`, the answer is written there. `limit`: more bytes than this is a failure.
bool allowed(const std::string& url);              // https; also checked wherever an answer leads to
struct Reply { int status = 0; std::string body, error; };
Reply get(const std::string& url, const std::string& file, int64_t limit, const std::function<bool(int64_t)>& progress = nullptr); // progress returns false to stop

Answer check(const std::string& current, Release& out, std::string& error);
// Fetches the APK into `file` and returns "" when size and SHA-256 are as GitHub says; the file is gone otherwise.
std::string download(const Release& r, const std::string& file, const std::function<bool(int64_t)>& progress);

class Sha256 {
public:
    void add(const void* data, size_t size);
    std::string hex();                           // ends it
private:
    void block(const uint8_t* p);
    uint32_t h_[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    uint8_t rest_[64] = {};
    size_t have_ = 0;
    uint64_t size_ = 0;
};

} // namespace ui::update
