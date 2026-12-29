#pragma once
#include "platform.h"
#ifdef GW_IOS
#include <string>
namespace ui {
struct App;
void ios_start(App& a);                    // the folders the app may read: its own in Files, and those chosen before
void ios_pick_folder(App& a, bool artwork);
void ios_pick_art(App& a);
std::string ios_here(const std::string& path); // the app's own folder moves with every update
} // namespace ui
#endif
