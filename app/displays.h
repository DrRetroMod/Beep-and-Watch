// How large the displays really are, so that both halves of a unit can be shown at the same size.
#pragma once
#include <algorithm>
#include <cctype>
#include <string>

namespace ui {

struct DisplayInfo { int w = 0, h = 0; float xdpi = 0, ydpi = 0, scale = 1; }; // as the system reports it

// Dots per inch. Some devices report nonsense: the displays of known ones are listed, and anything
// unlikely is replaced by the density the system draws at.
inline float real_dpi(const DisplayInfo& d, std::string model) {
    std::transform(model.begin(), model.end(), model.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    const int a = std::max(d.w, d.h), b = std::min(d.w, d.h);
    if (model.find("thor") != std::string::npos) { // AYN Thor: 6.0 and 3.92 inches
        if (a == 1920 && b == 1080) return 1920 / 5.23f;
        if (a == 1240 && b == 1080) return 1240 / 2.96f;
    }
    const float usual = std::max(.5f, d.scale) * 160;
    const bool sane = d.xdpi > 60 && d.ydpi > 60 && d.xdpi < 900 && d.ydpi < 900 && d.xdpi < d.ydpi * 1.1f && d.ydpi < d.xdpi * 1.1f;
    const float said = (d.xdpi + d.ydpi) / 2;
    return sane && said > usual * .5f && said < usual * 2 ? said : usual;
}

} // namespace ui
