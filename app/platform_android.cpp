#ifdef __ANDROID__
#include "platform_android.h"
#include "app.h"
#include "launch.h"
#include "second.h"
#include <cstdio>
#include <fstream>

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
void android_shown() {
    JNIEnv* e = env();
    e->CallStaticVoidMethod(g_cls, e->GetStaticMethodID(g_cls, "shown", "()V"));
    failed(e);
}
void android_mode(const char* mode) {
    JNIEnv* e = env();
    jstring m = e->NewStringUTF(mode);
    e->CallStaticVoidMethod(g_cls, e->GetStaticMethodID(g_cls, "mode", "(Ljava/lang/String;)V"), m);
    e->DeleteLocalRef(m);
    failed(e);
}
void android_second(bool use) {
    JNIEnv* e = env();
    e->CallStaticVoidMethod(g_cls, e->GetStaticMethodID(g_cls, "useSecond", "(Z)V"), jboolean(use));
    failed(e);
}
static std::vector<SDL_FRect> g_cuts;
static float g_corner = 0;
static bool g_cuts_new = false;
bool android_cuts(std::vector<SDL_FRect>& cuts, float& corner) {
    std::lock_guard<std::mutex> l(g_m);
    if (!g_cuts_new) return false;
    g_cuts_new = false;
    cuts = g_cuts;
    corner = g_corner;
    return true;
}
void android_leave() {
    JNIEnv* e = env();
    e->CallStaticVoidMethod(g_cls, e->GetStaticMethodID(g_cls, "leave", "()V"));
    failed(e);
}
std::string android_built_in_pad() {
    JNIEnv* e = env();
    auto n = static_cast<jstring>(e->CallStaticObjectMethod(g_cls, e->GetStaticMethodID(g_cls, "builtInPad", "()Ljava/lang/String;")));
    if (failed(e)) return "";
    const std::string r = str(e, n);
    if (n) e->DeleteLocalRef(n);
    return r;
}
std::string android_name(const std::string& uri) {
    JNIEnv* e = env();
    jstring u = e->NewStringUTF(uri.c_str());
    auto n = static_cast<jstring>(e->CallStaticObjectMethod(g_cls, e->GetStaticMethodID(g_cls, "nameOf", "(Ljava/lang/String;)Ljava/lang/String;"), u));
    e->DeleteLocalRef(u);
    if (failed(e)) return "";
    const std::string r = str(e, n);
    if (n) e->DeleteLocalRef(n);
    return r;
}
void android_pick_art() {
    JNIEnv* e = env();
    e->CallStaticVoidMethod(g_cls, e->GetStaticMethodID(g_cls, "pickArt", "()V"));
    failed(e);
}
void android_install(const std::string& apk) {
    JNIEnv* e = env();
    jstring f = e->NewStringUTF(apk.c_str());
    e->CallStaticVoidMethod(g_cls, e->GetStaticMethodID(g_cls, "install", "(Ljava/lang/String;)V"), f);
    e->DeleteLocalRef(f);
    failed(e);
}

static const std::function<bool(int64_t)>* g_progress = nullptr; // one request at a time
update::Reply android_get(const std::string& url, const std::string& file, int64_t limit, const std::function<bool(int64_t)>& progress) {
    static std::mutex one;
    std::lock_guard<std::mutex> l(one);
    update::Reply r;
    std::string to = file;
    { std::lock_guard<std::mutex> a(g_m); if (to.empty() && g_app) to = g_app->pref + "answer.tmp"; }
    if (to.empty()) { r.error = "closing"; return r; }
    g_progress = progress ? &progress : nullptr;
    JNIEnv* e = env();
    jstring u = e->NewStringUTF(url.c_str()), f = e->NewStringUTF(to.c_str());
    const jint status = e->CallStaticIntMethod(g_cls, e->GetStaticMethodID(g_cls, "fetch", "(Ljava/lang/String;Ljava/lang/String;J)I"), u, f, jlong(limit));
    e->DeleteLocalRef(u);
    e->DeleteLocalRef(f);
    const bool threw = failed(e);
    g_progress = nullptr;
    if (threw || status <= 0) r.error = !threw && status == -2 ? "stopped" : "no connection"; else r.status = status;
    if (file.empty()) {
        if (r.status) { std::ifstream in(to, std::ios::binary); r.body.assign(std::istreambuf_iterator<char>(in), {}); }
        std::remove(to.c_str());
    }
    return r;
}
} // namespace ui

extern "C" {
JNIEXPORT void JNICALL Java_app_beepwatch_GameActivity_nativeGame(JNIEnv* e, jclass, jstring what) { ui::launch::request(ui::str(e, what)); }
JNIEXPORT jboolean JNICALL Java_app_beepwatch_GameActivity_nativeProgress(JNIEnv*, jclass, jlong got) { return !ui::g_progress || (*ui::g_progress)(got); }
JNIEXPORT void JNICALL Java_app_beepwatch_GameActivity_nativeInstallFailed(JNIEnv* e, jclass, jstring why) {
    const std::string w = ui::str(e, why);
    std::lock_guard<std::mutex> l(ui::g_m);
    if (auto* a = ui::g_app) a->finish([a, w] { a->open_panel({"The update was not installed", {w}, {{"Close", [] {}}}, 0}); });
}
JNIEXPORT void JNICALL Java_app_beepwatch_GameActivity_nativeInit(JNIEnv* e, jclass c) { if (!ui::g_cls) ui::g_cls = static_cast<jclass>(e->NewGlobalRef(c)); }
JNIEXPORT void JNICALL Java_app_beepwatch_GameActivity_nativeCuts(JNIEnv* e, jclass, jintArray list, jint corner) {
    std::vector<jint> v(size_t(e->GetArrayLength(list)));
    e->GetIntArrayRegion(list, 0, jsize(v.size()), v.data());
    std::lock_guard<std::mutex> l(ui::g_m);
    ui::g_cuts.clear();
    for (size_t i = 0; i + 3 < v.size(); i += 4) ui::g_cuts.push_back({float(v[i]), float(v[i + 1]), float(v[i + 2]), float(v[i + 3])});
    ui::g_corner = float(corner);
    ui::g_cuts_new = true;
}
JNIEXPORT void JNICALL Java_app_beepwatch_GameActivity_nativeSecond(JNIEnv* e, jclass, jobject surface, jfloat density, jint colour) { ui::second_surface(e, surface, density, uint32_t(colour)); }
JNIEXPORT void JNICALL Java_app_beepwatch_GameActivity_nativeSizes(JNIEnv* e, jclass, jint w0, jint h0, jfloat x0, jfloat y0, jfloat s0, jint w1, jint h1, jfloat x1, jfloat y1, jfloat s1, jstring model) {
    ui::second_sizes({w0, h0, x0, y0, s0}, {w1, h1, x1, y1, s1}, ui::str(e, model));
}
JNIEXPORT void JNICALL Java_app_beepwatch_GameActivity_nativeGone(JNIEnv*, jclass) { ui::second_gone(); }
JNIEXPORT void JNICALL Java_app_beepwatch_GameActivity_nativeTouch(JNIEnv*, jclass, jint phase, jint id, jfloat x, jfloat y) { ui::second_fake_touch({phase, id, x, y}); }
JNIEXPORT void JNICALL Java_app_beepwatch_GameActivity_nativeFolder(JNIEnv* e, jclass, jstring uri) {
    const std::string u = ui::str(e, uri);
    std::lock_guard<std::mutex> l(ui::g_m);
    if (auto* a = ui::g_app) a->finish([a, u] { a->add_folder(u); });
}
JNIEXPORT void JNICALL Java_app_beepwatch_GameActivity_nativeArt(JNIEnv* e, jclass, jobjectArray list) {
    const auto s = ui::strings(e, list);
    std::vector<ui::Source> chosen;
    for (size_t i = 0; i + 1 < s.size(); i += 2) chosen.push_back({s[i], s[i + 1]});
    std::lock_guard<std::mutex> l(ui::g_m);
    if (auto* a = ui::g_app) a->finish([a, chosen] { a->start_import(chosen); });
}
}
#endif
