// The other display of a dual-screen device. The picture is drawn with the normal
// renderer, read back, and handed over only when it changes; LCD games change a few
// times a second, so this stays cheap and avoids sharing a GPU context across windows.
#pragma once
#include "displays.h"
#include <cstdint>
#include <string>
#include <vector>

namespace ui {
struct Touch { int phase, id; float x, y; int page = -1; uint64_t at = 0; }; // phase: 0 down, 1 move, 2 up; page: see App::arrives; at: when it came, in nanoseconds
struct SecondInfo { int w = 0, h = 0; float scale = 1; int generation = 0; float dpi = 160, main_dpi = 160; int there_w = 0, there_h = 0; }; // w == 0: none; main_dpi: of the display with the window; there_w, there_h: its size, also while another app is on it

SecondInfo second_info();
void second_colour(uint8_t r, uint8_t g, uint8_t b); // what that display shows before its first picture
void second_present(const uint8_t* rgba, int w, int h, int pitch);
std::vector<Touch> second_touches();
void second_sizes(const DisplayInfo& own, const DisplayInfo& other, const std::string& model);
void second_fake(int w, int h, float scale, float dpi = 160, float main_dpi = 160);            // desktop testing
void second_fake_touch(Touch t);
void second_gone(); // there is no such display any more
bool second_fake_save(const std::string& png);
} // namespace ui
