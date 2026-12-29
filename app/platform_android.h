#pragma once
#ifdef __ANDROID__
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
void second_surface(JNIEnv* env, jobject surface, float density);
} // namespace ui
#endif
