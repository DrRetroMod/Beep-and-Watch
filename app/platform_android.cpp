#ifdef __ANDROID__
#include "platform_android.h"
#include "app.h"
#include "second.h"

namespace ui {
namespace {
jclass g_cls = nullptr;
std::mutex g_m;
App* g_app = nullptr;

JNIEnv* env() { return static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv()); }
bool failed(JNIEnv* e) { if (!e->ExceptionCheck()) return false; e->ExceptionDescribe(); e->ExceptionClear(); return true; }
std::string str(JNIEnv* e, jstring s) {
    const char* c = s ? e->GetStringUTFChars(s, nullptr) : nullptr;
    std::string r = c ? c : "";
    if (c) e->ReleaseStringUTFChars(s, c);
    return r;
}
int open_uri(const std::string& uri) {
    JNIEnv* e = env();
    jstring u = e->NewStringUTF(uri.c_str());
    const jint fd = e->CallStaticIntMethod(g_cls, e->GetStaticMethodID(g_cls, "openUri", "(Ljava/lang/String;)I"), u);
    e->DeleteLocalRef(u);
    return failed(e) ? -1 : fd;
}
} // namespace

std::vector<std::string> strings(JNIEnv* e, jobjectArray list) {
    std::vector<std::string> out;
    for (jsize i = 0, n = list ? e->GetArrayLength(list) : 0; i < n; i++) {
        auto s = static_cast<jstring>(e->GetObjectArrayElement(list, i));
        out.push_back(str(e, s));
        e->DeleteLocalRef(s);
    }
    return out;
}

static std::vector<gw::Zip::Listed> list_tree(const std::string& tree) {
    JNIEnv* e = env();
    jstring t = e->NewStringUTF(tree.c_str());
    auto list = static_cast<jobjectArray>(e->CallStaticObjectMethod(g_cls, e->GetStaticMethodID(g_cls, "listFiles", "(Ljava/lang/String;)[Ljava/lang/String;"), t));
    e->DeleteLocalRef(t);
    if (failed(e) || !list) return {};
    const auto s = strings(e, list);
    e->DeleteLocalRef(list);
    std::vector<gw::Zip::Listed> out;
    for (size_t i = 0; i + 2 < s.size(); i += 3) out.push_back({s[i], s[i + 1], "tree:" + s[i + 2]});
    return out;
}

void android_start(App& a) { gw::Zip::open_uri = open_uri; gw::Zip::list_tree = list_tree; std::lock_guard<std::mutex> l(g_m); g_app = &a; }
void android_stop() { std::lock_guard<std::mutex> l(g_m); g_app = nullptr; }
void android_pick_folder(bool artwork) {
    JNIEnv* e = env();
    e->CallStaticVoidMethod(g_cls, e->GetStaticMethodID(g_cls, "pickFolder", "(Z)V"), jboolean(artwork));
    failed(e);
}
void android_pick_art() {
    JNIEnv* e = env();
    e->CallStaticVoidMethod(g_cls, e->GetStaticMethodID(g_cls, "pickArt", "()V"));
    failed(e);
}
} // namespace ui

extern "C" {
JNIEXPORT void JNICALL Java_app_crystal32_GwActivity_nativeInit(JNIEnv* e, jclass c) { if (!ui::g_cls) ui::g_cls = static_cast<jclass>(e->NewGlobalRef(c)); }
JNIEXPORT void JNICALL Java_app_crystal32_GwActivity_nativeSecond(JNIEnv* e, jclass, jobject surface, jfloat density) { ui::second_surface(e, surface, density); }
JNIEXPORT void JNICALL Java_app_crystal32_GwActivity_nativeTouch(JNIEnv*, jclass, jint phase, jint id, jfloat x, jfloat y) { ui::second_fake_touch({phase, id, x, y}); }
JNIEXPORT void JNICALL Java_app_crystal32_GwActivity_nativeFolder(JNIEnv* e, jclass, jstring uri) {
    const std::string u = ui::str(e, uri);
    std::lock_guard<std::mutex> l(ui::g_m);
    if (auto* a = ui::g_app) a->finish([a, u] { a->add_folder(u); });
}
JNIEXPORT void JNICALL Java_app_crystal32_GwActivity_nativeArt(JNIEnv* e, jclass, jobjectArray list) {
    const auto s = ui::strings(e, list);
    std::vector<ui::Source> chosen;
    for (size_t i = 0; i + 1 < s.size(); i += 2) chosen.push_back({s[i], s[i + 1]});
    std::lock_guard<std::mutex> l(ui::g_m);
    if (auto* a = ui::g_app) a->finish([a, chosen] { a->start_import(chosen); });
}
}
#endif
