// Minimal read-only zip reader (stored + deflate), enough for MAME romsets.
// Opens an unpacked folder the same way.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace gw {
using Bytes = std::vector<uint8_t>;
uint32_t crc32(const uint8_t* data, size_t size);

class Zip {
public:
    // Android: turns a content:// URI into a file descriptor (or -1).
    static int (*open_uri)(const std::string& uri);
    // Android: every file below a "tree:" folder.
    struct Listed { std::string name, path, folder; }; // path below the listed folder, how to open it, how to open its folder
    static std::vector<Listed> (*list_tree)(const std::string& tree);
    // Every file below a folder, a few levels deep. Links are not followed.
    static std::vector<Listed> list(const std::string& folder);
    static bool copy(const std::string& from, const std::string& to, uint64_t max_size);
    static uint64_t file_size(const std::string& path); // 0: cannot be read
    static std::optional<Zip> open(const std::string& path);
    uint64_t unpacked_size() const;
    bool is_folder() const { return folder_; }
    // Case-insensitive, tolerant of backslashes, as MAME layouts are written on Windows.
    std::optional<Bytes> read(const std::string& name) const;
    std::optional<Bytes> read_crc(uint32_t crc) const;
    std::vector<std::string> names() const;
private:
    struct Entry { std::string name; uint32_t offset = 0, packed = 0, size = 0, crc = 0; uint16_t method = 0; std::string file; };
    std::optional<Bytes> extract(const Entry& e) const;
    std::string path_;
    bool folder_ = false;
    std::map<std::string, Entry> entries_;
};
} // namespace gw
