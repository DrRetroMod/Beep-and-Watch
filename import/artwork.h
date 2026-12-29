// Reads MAME .lay artwork packs into a flat, renderer-neutral draw list.
#pragma once
#include "../core/machine.h"
#include "zip.h"
#include <map>
#include <string>
#include <vector>

namespace gw {

struct Image {
    int full_w = 0, full_h = 0;     // size in the file
    int x = 0, y = 0, w = 0, h = 0; // the part that is not fully transparent
    Bytes rgba;                     // w * h * 4
};

enum class Blend : uint8_t { None, Alpha, Multiply, Add };
struct RectF { float x = 0, y = 0, w = 0, h = 0; };

struct LayoutItem {
    int screen = -1;           // >= 0: LCD panel
    std::string image;         // otherwise an image file, or a solid colour when empty
    RectF bounds;
    Blend blend = Blend::Alpha;
    float color[4] = {1, 1, 1, 1};
    bool swap_xy = false, flip_x = false, flip_y = false;
    int port = -1, mask = 0;   // button artwork: shown only while this input is pressed
};

struct View { std::string name; RectF bounds; std::vector<LayoutItem> items; };

std::vector<View> parse_layout(const Bytes& lay, std::string& error);
// Plain LCD-only view, used when there is no artwork pack.
View plain_view(const GameInfo& g);
// Best starting view: the whole unit.
int default_view(const std::vector<View>& views);
// The layout file of a pack ("" when it has none), and all its views with image names as in the pack.
std::string layout_name(const Zip& pack);
std::vector<View> read_pack(const Zip& pack, std::string& error);
bool image_size(const Bytes& file, int& w, int& h); // false when unusable or absurdly large
bool decode_image(const Bytes& file, Image& out, int max_dim);

} // namespace gw
