// Turns a game's SVG into LCD segments and composes them into an image.
#pragma once
#include "../core/machine.h"
#include <memory>
#include <string>
#include <vector>

namespace gw {

struct Rect { int x0 = 0, y0 = 0, x1 = 0, y1 = 0; bool empty() const { return x1 <= x0 || y1 <= y0; } };

// What a handheld looks like at one moment: enough to draw it while the machine runs on elsewhere.
struct Snapshot {
    static constexpr int kGroups = 9, kBits = 16, kCommons = 4;
    float level[kGroups][kBits][kCommons] = {};
    uint8_t held[PORT_COUNT] = {}; // buttons
    Snapshot() = default;
    explicit Snapshot(const Machine& m);
    bool pressed(int port, int mask) const { return port >= 0 && port < PORT_COUNT && (held[port] & mask); }
    float segment_level(int group, int bit, int common) const {
        return group >= 0 && group < kGroups && bit >= 0 && bit < kBits && common >= 0 && common < kCommons ? level[group][bit][common] : 0;
    }
};

class LcdPanel {
public:
    // Rasterises every segment once. Slow (tens of ms); safe on a worker thread.
    static std::unique_ptr<LcdPanel> build(const std::string& svg, int w, int h);

    // Updates pixels(). Returns the area that changed.
    // `ghost`: how visible switched-off segments are (0 = invisible).
    Rect update(const Snapshot& now, float ghost);

    int width() const { return w_; }
    int height() const { return h_; }
    const uint8_t* pixels() const { return out_.data(); } // opaque RGBA
    std::vector<Rect> places() const { std::vector<Rect> r; for (auto& s : segs_) r.push_back(s.box); return r; } // of all segments, in pixels
    int segment_count() const { return int(segs_.size()); }
    int lit_count() const;

private:
    struct Segment {
        int group, bit, common;
        Rect box;
        std::vector<uint8_t> rgba;
        int level = 0, wanted = 0; // 0..255
    };
    int w_ = 0, h_ = 0;
    std::vector<uint8_t> back_, out_;
    std::vector<Segment> segs_;
};

} // namespace gw
