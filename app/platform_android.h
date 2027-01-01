#pragma once
#ifdef __ANDROID__
#include "update.h"
#include <SDL3/SDL.h>
#include <jni.h>
#include <string>
#include <utility>
#include <vector>
namespace ui {
struct App;
void android_start(App& a);
void android_stop();
void android_pick_folder(bool artwork);
void android_pick_art();
std::string android_built_in_pad(); // vendor:product of the controller that is part of the handheld, where the model is known
void android_shown(); // the first picture is on the display
void android_mode(const char* mode); // light, dark, system
bool android_cuts(std::vector<SDL_FRect>& cuts, float& corner); // where the camera is in the window and how round its corners are; false: nothing new
void android_second(bool use); // false: the system can show other apps there
void android_leave(); // back to the app that was open before
std::string android_name(const std::string& uri); // what its owner calls the file
void android_install(const std::string& apk); // hands it to the system, which asks the user
update::Reply android_get(const std::string& url, const std::string& file, int64_t limit, const std::function<bool(int64_t)>& progress);
void second_surface(JNIEnv* env, jobject surface, float density, uint32_t colour); // colour: 0xRRGGBB, until the app knows its own
} // namespace ui
#endif
