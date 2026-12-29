#include "update.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>

namespace ui::update {

// --- versions ----------------------------------------------------------------

Version parse_version(const std::string& tag) {
    Version v;
    size_t p = !tag.empty() && (tag[0] == 'v' || tag[0] == 'V') ? 1 : 0;
    for (int i = 0; i < 3; i++) {
        const size_t from = p;
        while (p < tag.size() && std::isdigit(static_cast<unsigned char>(tag[p])) && p - from < 7) v.n[i] = v.n[i] * 10 + (tag[p++] - '0');
        if (p == from) return {};
        if (i < 2 && (p >= tag.size() || tag[p++] != '.')) return {};
    }
    if (p < tag.size()) {
        if (tag[p] != '-' || p + 1 >= tag.size() || tag.size() - p > 40) return {};
        v.pre = tag.substr(p + 1);
        for (unsigned char c : v.pre) if (!std::isalnum(c) && c != '.' && c != '-') return {};
    }
    v.valid = true;
    return v;
}

// "alpha" < "alpha.2" < "beta" < nothing; numbers by value
static int compare_pre(const std::string& a, const std::string& b) {
    if (a.empty() || b.empty()) return int(a.empty()) - int(b.empty());
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        const size_t x = std::min(a.find('.', i), a.size()), y = std::min(b.find('.', j), b.size());
        const std::string s = a.substr(i, x - i), t = b.substr(j, y - j);
        const auto digits = [](const std::string& w) { return !w.empty() && std::all_of(w.begin(), w.end(), [](unsigned char c) { return std::isdigit(c); }); };
        if (digits(s) != digits(t)) return digits(s) ? -1 : 1;
        if (digits(s) && s.size() != t.size()) return s.size() < t.size() ? -1 : 1;
        if (const int c = s.compare(t)) return c < 0 ? -1 : 1;
        i = x + 1; j = y + 1;
    }
    return int(i < a.size()) - int(j < b.size());
}

int compare(const Version& a, const Version& b) {
    for (int i = 0; i < 3; i++) if (a.n[i] != b.n[i]) return a.n[i] < b.n[i] ? -1 : 1;
    return compare_pre(a.pre, b.pre);
}

// --- just enough JSON --------------------------------------------------------

namespace {
struct Json {
    enum Kind { Null, Bool, Number, String, List, Object } kind = Null;
    bool yes = false;
    double number = 0;
    std::string text;
    std::vector<Json> list;
    std::map<std::string, Json> fields;
    const Json& operator[](const char* k) const { static const Json none; const auto f = fields.find(k); return f == fields.end() ? none : f->second; }
};

class Parser {
public:
    explicit Parser(const std::string& s) : s_(s) {}
    bool all(Json& out) { return value(out, 0) && (space(), p_ == s_.size()); }
private:
    void space() { while (p_ < s_.size() && std::strchr(" \t\r\n", s_[p_]) && s_[p_]) p_++; }
    bool word(const char* w) { const size_t n = std::strlen(w); if (s_.compare(p_, n, w)) return false; p_ += n; return true; }
    bool hex(unsigned& out) {
        out = 0;
        for (int i = 0; i < 4; i++) {
            if (p_ >= s_.size() || !std::isxdigit(static_cast<unsigned char>(s_[p_]))) return false;
            const char c = s_[p_++];
            out = out * 16 + unsigned(c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
        }
        return true;
    }
    bool string(std::string& out) {
        if (p_ >= s_.size() || s_[p_] != '"') return false;
        for (p_++; p_ < s_.size();) {
            const char c = s_[p_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 32) return false;
            if (c != '\\') { out += c; continue; }
            if (p_ >= s_.size()) return false;
            switch (const char e = s_[p_++]) {
            case '"': case '\\': case '/': out += e; break;
            case 'b': case 'f': out += ' '; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': { unsigned u; if (!hex(u)) return false; out += u < 128 ? char(u) : '?'; break; } // nothing that matters here has others
            default: return false;
            }
        }
        return false;
    }
    bool value(Json& out, int deep) {
        if (deep > 24) return false;
        space();
        if (p_ >= s_.size()) return false;
        const char c = s_[p_];
        if (c == '{' || c == '[') {
            const char end = c == '{' ? '}' : ']';
            out.kind = c == '{' ? Json::Object : Json::List;
            p_++;
            space();
            if (p_ < s_.size() && s_[p_] == end) { p_++; return true; }
            for (;;) {
                Json v;
                std::string k;
                if (c == '{') { space(); if (!string(k)) return false; space(); if (p_ >= s_.size() || s_[p_++] != ':') return false; }
                if (!value(v, deep + 1)) return false;
                if (c == '{') out.fields[k] = std::move(v); else out.list.push_back(std::move(v));
                space();
                if (p_ >= s_.size()) return false;
                if (s_[p_] == end) { p_++; return true; }
                if (s_[p_++] != ',') return false;
            }
        }
        if (c == '"') { out.kind = Json::String; return string(out.text); }
        if (c == 't') { out.kind = Json::Bool; out.yes = true; return word("true"); }
        if (c == 'f') { out.kind = Json::Bool; return word("false"); }
        if (c == 'n') return word("null");
        const size_t from = p_;
        while (p_ < s_.size() && s_[p_] && std::strchr("+-.0123456789eE", s_[p_])) p_++;
        if (p_ == from || p_ - from > 40) return false;
        out.kind = Json::Number;
        out.number = std::strtod(s_.substr(from, p_ - from).c_str(), nullptr);
        return true;
    }
    const std::string& s_;
    size_t p_ = 0;
};

Source g_source;
bool starts(const std::string& s, const std::string& with) { return s.compare(0, with.size(), with) == 0; }
// Nothing that could lead out of the release it seems to be in
bool plain(const std::string& url) { return url.size() < 600 && url.find("..") == std::string::npos && std::all_of(url.begin(), url.end(), [](unsigned char c) { return c && (std::isalnum(c) || std::strchr(":/.-_+%~", c)); }); }
} // namespace

const Source& source() { return g_source; }

bool allowed(const std::string& url) {
#ifdef GW_UPDATE_TEST
    if (starts(url, "http://127.0.0.1:")) return true;
#endif
    return starts(url, "https://");
}
#ifdef GW_UPDATE_TEST
void use_source(const Source& s) { g_source = s; }
#endif

// --- releases ----------------------------------------------------------------

Answer choose(const std::string& json, const std::string& current, Release& out, std::string& error) {
    out = {};
    Json all;
    if (!Parser(json).all(all) || all.kind != Json::List) { error = "The answer from GitHub could not be read."; return Answer::Failed; }
    const Version mine = parse_version(current);
    Version best = mine;
    for (auto& r : all.list) {
        const Version v = parse_version(r["tag_name"].text);
        if (!v.valid || r["draft"].yes || compare(v, best) <= 0) continue;
        best = v;
        out = {};
        out.tag = r["tag_name"].text;
        out.page = g_source.pages + "tag/" + out.tag; // not taken from the answer
        const std::string from = g_source.pages + "download/" + out.tag + "/";
        for (auto& a : r["assets"].list) {
            const std::string &name = a["name"].text, &url = a["browser_download_url"].text, &digest = a["digest"].text;
            if (name.size() < 5 || name.compare(name.size() - 4, 4, ".apk")) continue;
            const double size = a["size"].number;
            const std::string hash = starts(digest, "sha256:") ? digest.substr(7) : "";
            if (!starts(url, from) || !plain(url) || hash.size() != 64 || !std::all_of(hash.begin(), hash.end(), [](unsigned char c) { return std::isdigit(c) || (c >= 'a' && c <= 'f'); }) || size < 1 || size > 300e6) continue;
            out.apk = url; out.sha256 = hash; out.size = int64_t(size);
            break;
        }
    }
    return out.tag.empty() ? Answer::None : Answer::Newer;
}

Answer check(const std::string& current, Release& out, std::string& error) {
    const Reply r = get(g_source.api, "", 4 << 20);
    if (r.status == 200) return choose(r.body, current, out, error);
    error = r.status == 403 || r.status == 429 ? "GitHub answers no more questions for now. Try again later." : r.status ? "GitHub answered with error " + std::to_string(r.status) + "." : "GitHub could not be reached.";
    return Answer::Failed;
}

std::string download(const Release& r, const std::string& file, const std::function<bool(int64_t)>& progress) {
    namespace fs = std::filesystem;
    const auto path = fs::u8path(file);
    const auto fail = [&](const std::string& why) { std::error_code ec; fs::remove(path, ec); return why; };
    if (r.apk.empty()) return "This release has no file for this device.";
    const Reply a = get(r.apk, file, r.size, progress);
    if (a.status != 200) return fail(a.status ? "The download failed with error " + std::to_string(a.status) + "." : a.error == "stopped" ? a.error : "The download broke off.");
    std::ifstream f(path, std::ios::binary);
    Sha256 sum;
    int64_t size = 0;
    std::vector<char> part(1 << 16);
    while (f.read(part.data(), std::streamsize(part.size())), f.gcount() > 0) { sum.add(part.data(), size_t(f.gcount())); size += f.gcount(); }
    f.close();
    if (size != r.size) return fail("The download is incomplete.");
    if (sum.hex() != r.sha256) return fail("The downloaded file is not the one that was released. It was deleted.");
    return "";
}

// --- SHA-256 (FIPS 180-4) ----------------------------------------------------

void Sha256::block(const uint8_t* p) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    const auto turn = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    uint32_t w[64], v[8];
    for (int i = 0; i < 16; i++) w[i] = uint32_t(p[i * 4]) << 24 | uint32_t(p[i * 4 + 1]) << 16 | uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
    std::copy(h_, h_ + 8, v);
    for (int i = 0; i < 64; i++) {
        const uint32_t a = v[7] + (turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i];
        const uint32_t b = (turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        for (int n = 7; n > 0; n--) v[n] = v[n - 1];
        v[4] += a;
        v[0] = a + b;
    }
    for (int i = 0; i < 8; i++) h_[i] += v[i];
}

void Sha256::add(const void* data, size_t size) {
    const auto* p = static_cast<const uint8_t*>(data);
    size_ += size;
    while (size) {
        const size_t n = std::min(size, 64 - have_);
        std::memcpy(rest_ + have_, p, n);
        have_ += n; p += n; size -= n;
        if (have_ == 64) { block(rest_); have_ = 0; }
    }
}

std::string Sha256::hex() {
    const uint64_t bits = size_ * 8;
    const uint8_t one = 0x80, zero = 0;
    add(&one, 1);
    while (have_ != 56) add(&zero, 1);
    uint8_t end[8];
    for (int i = 0; i < 8; i++) end[i] = uint8_t(bits >> (56 - i * 8));
    add(end, 8);
    std::string s;
    for (uint32_t v : h_) for (int i = 28; i >= 0; i -= 4) s += "0123456789abcdef"[v >> i & 15];
    return s;
}

} // namespace ui::update
