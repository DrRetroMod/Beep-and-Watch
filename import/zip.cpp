#include "zip.h"
#include "../third_party/stb_image.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <cstdio>
#include <iterator>

namespace gw {
namespace {
constexpr uint32_t kMaxEntry = 256u << 20;
uint32_t le(const Bytes& d, size_t p, int n) {
    uint32_t v = 0;
    for (int i = 0; i < n; i++) v |= uint32_t(d[p + i]) << (8 * i);
    return v;
}
std::string normal(std::string s) {
    for (auto& c : s) c = c == '\\' ? '/' : char(c >= 'A' && c <= 'Z' ? c + 32 : c);
    return s;
}
} // namespace

uint32_t crc32(const uint8_t* p, size_t n) {
    static const auto table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    uint32_t c = ~0u;
    while (n--) c = table[(c ^ *p++) & 0xff] ^ (c >> 8);
    return ~c;
}

namespace {
struct File {
    std::FILE* f = nullptr;
    uint64_t size = 0;
    explicit File(const std::string& path) {
        if (path.rfind("content://", 0) == 0) {
#ifndef _WIN32
            const int fd = Zip::open_uri ? Zip::open_uri(path) : -1;
            if (fd >= 0) f = fdopen(fd, "rb");
#endif
        } else {
#ifdef _WIN32
            f = _wfopen(std::filesystem::u8path(path).c_str(), L"rb");
#else
            f = std::fopen(path.c_str(), "rb");
#endif
        }
        if (f && std::fseek(f, 0, SEEK_END) == 0) { const long n = std::ftell(f); size = n > 0 ? uint64_t(n) : 0; }
    }
    File(const File&) = delete;
    ~File() { if (f) std::fclose(f); }
    bool read(uint64_t pos, size_t n, Bytes& out) {
        if (!f || pos + n > size) return false;
        out.resize(n);
        return std::fseek(f, long(pos), SEEK_SET) == 0 && std::fread(out.data(), 1, n, f) == n;
    }
};
} // namespace

int (*Zip::open_uri)(const std::string&) = nullptr;

std::vector<Zip::Listed> (*Zip::list_tree)(const std::string&) = nullptr;

std::vector<Zip::Listed> Zip::list(const std::string& folder) {
    namespace fs = std::filesystem;
    if (folder.rfind("tree:", 0) == 0) return list_tree ? list_tree(folder.substr(5)) : std::vector<Listed>{};
    std::vector<Listed> out;
    std::error_code ec;
    const fs::path root = fs::u8path(folder);
    int budget = 20000; // do not crawl a whole disk by accident
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end && budget-- > 0; it.increment(ec)) {
        if (it.depth() > 4) it.disable_recursion_pending();
        std::error_code e2;
        if (it->is_symlink(e2) || !it->is_regular_file(e2)) continue;
        out.push_back({it->path().lexically_relative(root).generic_u8string(), it->path().u8string(), it->path().parent_path().u8string()});
    }
    return out;
}

uint64_t Zip::file_size(const std::string& path) { return File(path).size; }

bool Zip::copy(const std::string& from, const std::string& to, uint64_t max_size) {
    File f(from);
    if (!f.f || !f.size || f.size > max_size) return false;
#ifdef _WIN32
    std::FILE* o = _wfopen(std::filesystem::u8path(to).c_str(), L"wb");
#else
    std::FILE* o = std::fopen(to.c_str(), "wb");
#endif
    if (!o) return false;
    Bytes b;
    bool ok = true;
    for (uint64_t p = 0; ok && p < f.size; p += b.size())
        ok = f.read(p, size_t(std::min<uint64_t>(1 << 20, f.size - p)), b) && std::fwrite(b.data(), 1, b.size(), o) == b.size();
    return (std::fclose(o) == 0) && ok;
}

uint64_t Zip::unpacked_size() const {
    uint64_t n = 0;
    for (auto& [name, e] : entries_) n += e.file.empty() ? e.size : file_size(e.file);
    return n;
}

std::optional<Zip> Zip::open(const std::string& path) {
    std::error_code ec;
    const bool tree = path.rfind("tree:", 0) == 0;
    if (tree || (path.rfind("content://", 0) != 0 && std::filesystem::is_directory(std::filesystem::u8path(path), ec))) {
        Zip z;
        z.path_ = path;
        z.folder_ = true;
        for (auto& l : list(path)) {
            Entry e;
            e.name = l.name; e.file = l.path;
            z.entries_[normal(l.name)] = e;
        }
        return z;
    }
    File f(path);
    const uint64_t size = f.size;
    if (size < 22) return {};
    Bytes d;
    const size_t tail = size_t(std::min<uint64_t>(size, 22 + 65535));
    if (!f.read(size - tail, tail, d)) return {};
    size_t end = tail - 22;
    while (le(d, end, 4) != 0x06054b50) { if (end == 0) return {}; end--; }
    const int count = le(d, end + 10, 2);
    const uint32_t dir_size = le(d, end + 12, 4), dir = le(d, end + 16, 4);
    if (uint64_t(dir) + dir_size > size || !f.read(dir, dir_size, d)) return {};
    Zip z;
    z.path_ = path;
    size_t p = 0;
    for (int i = 0; i < count; i++) {
        if (p + 46 > d.size() || le(d, p, 4) != 0x02014b50) return {};
        const size_t nlen = le(d, p + 28, 2), xlen = le(d, p + 30, 2), clen = le(d, p + 32, 2);
        if (p + 46 + nlen > d.size()) return {};
        Entry e;
        e.name.assign(d.begin() + p + 46, d.begin() + p + 46 + nlen);
        e.method = le(d, p + 10, 2);
        e.crc = le(d, p + 16, 4);
        e.packed = le(d, p + 20, 4);
        e.size = le(d, p + 24, 4);
        e.offset = le(d, p + 42, 4);
        z.entries_[normal(e.name)] = e;
        p += 46 + nlen + xlen + clen;
    }
    return z;
}

std::optional<Bytes> Zip::extract(const Entry& e) const {
    if (!e.file.empty()) {
        File f(e.file);
        Bytes all;
        if (!f.f || f.size > kMaxEntry || !f.read(0, size_t(f.size), all)) return {};
        return all;
    }
    File f(path_);
    if (!f.f || e.size > kMaxEntry || e.packed > kMaxEntry || uint64_t(e.offset) + e.packed > f.size) return {};
    Bytes h, d;
    if (!f.read(e.offset, 30, h) || le(h, 0, 4) != 0x04034b50) return {};
    if (!f.read(uint64_t(e.offset) + 30 + le(h, 26, 2) + le(h, 28, 2), e.packed, d)) return {};
    Bytes out(e.size);
    if (e.method == 0 && e.packed == e.size) {
        out = std::move(d);
    } else if (e.method == 8) {
        const int n = stbi_zlib_decode_noheader_buffer(reinterpret_cast<char*>(out.data()), int(e.size),
            reinterpret_cast<const char*>(d.data()), int(e.packed));
        if (n != int(e.size)) return {};
    } else return {};
    if (crc32(out.data(), out.size()) != e.crc) return {};
    return out;
}

std::optional<Bytes> Zip::read(const std::string& name) const {
    const auto it = entries_.find(normal(name));
    if (it == entries_.end()) return {};
    return extract(it->second);
}
std::optional<Bytes> Zip::read_crc(uint32_t crc) const {
    for (auto& [n, e] : entries_) if (e.file.empty() && e.crc == crc) return extract(e);
    return {};
}
std::vector<std::string> Zip::names() const {
    std::vector<std::string> v;
    for (auto& [n, e] : entries_) v.push_back(e.name);
    return v;
}
} // namespace gw
