#include "second.h"
#include "../third_party/stb_image_write.h"
#include <cstring>
#include <mutex>
#ifdef __ANDROID__
#include "app.h"
#include "platform_android.h"
#include <android/native_window_jni.h>
#endif

namespace ui {
namespace {
std::mutex g_m;
SecondInfo g_info;
std::vector<Touch> g_touches;
std::vector<uint8_t> g_fake;
#ifdef __ANDROID__
ANativeWindow* g_win = nullptr;
#endif
} // namespace

SecondInfo second_info() { std::lock_guard<std::mutex> l(g_m); return g_info; }
std::vector<Touch> second_touches() { std::lock_guard<std::mutex> l(g_m); std::vector<Touch> t; t.swap(g_touches); return t; }

void second_present(const uint8_t* rgba, int w, int h, int pitch) {
    std::lock_guard<std::mutex> l(g_m);
#ifdef __ANDROID__
    if (!g_win || w != g_info.w || h != g_info.h) return;
    ANativeWindow_Buffer b;
    if (ANativeWindow_lock(g_win, &b, nullptr) != 0) return;
    for (int y = 0; y < h && y < b.height; y++)
        std::memcpy(static_cast<uint8_t*>(b.bits) + size_t(y) * b.stride * 4, rgba + size_t(y) * pitch, size_t(w < b.width ? w : b.width) * 4);
    ANativeWindow_unlockAndPost(g_win);
#else
    g_fake.resize(size_t(w) * h * 4);
    for (int y = 0; y < h; y++) std::memcpy(&g_fake[size_t(y) * w * 4], rgba + size_t(y) * pitch, size_t(w) * 4);
#endif
}

void second_sizes(const DisplayInfo& own, const DisplayInfo& other, const std::string& model) {
    std::lock_guard<std::mutex> l(g_m);
    g_info.main_dpi = real_dpi(own, model);
    g_info.dpi = real_dpi(other, model);
    g_info.generation++;
}
void second_fake(int w, int h, float scale, float dpi, float main_dpi) { std::lock_guard<std::mutex> l(g_m); g_info.dpi = dpi; g_info.main_dpi = main_dpi; g_info.w = w; g_info.h = h; g_info.scale = scale; g_info.generation++; }
void second_fake_touch(Touch t) { std::lock_guard<std::mutex> l(g_m); g_touches.push_back(t); }
bool second_fake_save(const std::string& png) {
    std::lock_guard<std::mutex> l(g_m);
    return !g_fake.empty() && stbi_write_png(png.c_str(), g_info.w, g_info.h, 4, g_fake.data(), g_info.w * 4) != 0;
}

#ifdef __ANDROID__
void second_surface(JNIEnv* env, jobject surface, float density) {
    std::lock_guard<std::mutex> l(g_m);
    if (g_win) { ANativeWindow_release(g_win); g_win = nullptr; }
    g_touches.clear();
    g_info.w = g_info.h = 0;
    g_info.scale = 1;
    g_info.generation++;
    if (!surface || !(g_win = ANativeWindow_fromSurface(env, surface))) return;
    const int w = ANativeWindow_getWidth(g_win), h = ANativeWindow_getHeight(g_win);
    ANativeWindow_setBuffersGeometry(g_win, w, h, WINDOW_FORMAT_RGBA_8888);
    g_info.w = w; g_info.h = h; g_info.scale = density;
}
#endif
} // namespace ui
