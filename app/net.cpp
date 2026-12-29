// The one GET the updater needs. Windows: WinHTTP. Android: HttpURLConnection. Linux: libcurl if it is installed.
#include "update.h"
#include <cstdio>
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#elif defined(__ANDROID__)
#include "platform_android.h"
#else
#include <dlfcn.h>
#endif

namespace ui::update {

#ifdef __ANDROID__
Reply get(const std::string& url, const std::string& file, int64_t limit, const std::function<bool(int64_t)>& progress) {
    if (!allowed(url)) return {0, "", "not allowed"};
    return android_get(url, file, limit, progress);
}
#else

namespace {
struct Sink { // where the answer goes, whichever system it comes from
    Reply& r;
    std::FILE* f;
    int64_t limit;
    const std::function<bool(int64_t)>& progress;
    int64_t got = 0;
    bool take(const char* p, size_t n) {
        got += int64_t(n);
        if (got > limit) { r.error = "too long"; return false; }
        if (f) { if (std::fwrite(p, 1, n, f) != n) { r.error = "cannot write"; return false; } } else r.body.append(p, n);
        if (progress && !progress(got)) { r.error = "stopped"; return false; }
        return true;
    }
};
} // namespace

#ifdef _WIN32
static std::wstring wide(const std::string& s) {
    std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
    return w;
}
static std::FILE* open_file(const std::string& name) { return _wfopen(wide(name).c_str(), L"wb"); }

static void fetch(const std::string& url, Sink& sink) {
    struct Handle { HINTERNET h; ~Handle() { if (h) WinHttpCloseHandle(h); } };
    const std::wstring u = wide(url);
    wchar_t host[256], path[2048];
    URL_COMPONENTS c{};
    c.dwStructSize = sizeof c;
    c.lpszHostName = host; c.dwHostNameLength = 256;
    c.lpszUrlPath = path; c.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(u.c_str(), 0, 0, &c)) { sink.r.error = "bad address"; return; }
    Handle s{WinHttpOpen(L"Crystal32", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!s.h) { sink.r.error = "no network"; return; }
    WinHttpSetTimeouts(s.h, 10000, 10000, 15000, 15000);
    Handle n{WinHttpConnect(s.h, host, c.nPort, 0)};
    Handle q{n.h ? WinHttpOpenRequest(n.h, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr};
    if (!q.h) { sink.r.error = "no network"; return; }
    DWORD never = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP, off = WINHTTP_DISABLE_COOKIES;
    WinHttpSetOption(q.h, WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof never);
    WinHttpSetOption(q.h, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
    if (!WinHttpSendRequest(q.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(q.h, nullptr)) { sink.r.error = "no connection"; return; }
    DWORD status = 0, size = sizeof status;
    WinHttpQueryHeaders(q.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    std::vector<char> part(1 << 16);
    for (;;) {
        DWORD got = 0;
        if (!WinHttpReadData(q.h, part.data(), DWORD(part.size()), &got)) { sink.r.error = "broke off"; return; }
        if (!got) break;
        if (!sink.take(part.data(), got)) return;
    }
    sink.r.status = int(status);
}
#else
static std::FILE* open_file(const std::string& name) { return std::fopen(name.c_str(), "wb"); }

static size_t written(char* p, size_t one, size_t n, void* to) { return static_cast<Sink*>(to)->take(p, one * n) ? one * n : 0; }

static void fetch(const std::string& url, Sink& sink) {
#ifdef __APPLE__ // only in the tests
    void* lib = dlopen("libcurl.4.dylib", RTLD_NOW);
#else
    void* lib = dlopen("libcurl.so.4", RTLD_NOW);
    if (!lib) lib = dlopen("libcurl-gnutls.so.4", RTLD_NOW);
#endif
    const auto init = lib ? reinterpret_cast<void* (*)()>(dlsym(lib, "curl_easy_init")) : nullptr;
    const auto set = lib ? reinterpret_cast<int (*)(void*, int, ...)>(dlsym(lib, "curl_easy_setopt")) : nullptr;
    const auto run = lib ? reinterpret_cast<int (*)(void*)>(dlsym(lib, "curl_easy_perform")) : nullptr;
    const auto info = lib ? reinterpret_cast<int (*)(void*, int, ...)>(dlsym(lib, "curl_easy_getinfo")) : nullptr;
    const auto end = lib ? reinterpret_cast<void (*)(void*)>(dlsym(lib, "curl_easy_cleanup")) : nullptr;
    void* c = init && set && run && info && end ? init() : nullptr;
    if (!c) { sink.r.error = "libcurl is not installed"; return; } // it stays loaded: it keeps things of its own
    // The numbers are part of libcurl's fixed interface
    constexpr int kUrl = 10002, kWriteTo = 10001, kWrite = 20011, kAgent = 10018, kFollow = 52, kMost = 68, kConnect = 78, kSlow = 19, kSlowFor = 20, kNoSignal = 99, kProtocols = 181, kNextProtocols = 182, kStatus = 0x200002;
    constexpr long kHttps = 2, kHttp = 1;
    set(c, kUrl, url.c_str());
    set(c, kAgent, "Crystal32");
    const long how = url.compare(0, 8, "https://") ? kHttp : kHttps; // http only in the tests, see allowed()
    bool safe = set(c, kProtocols, how) == 0;
    safe = set(c, kNextProtocols, how) == 0 && safe;
    set(c, kFollow, 1L); set(c, kMost, 5L); set(c, kConnect, 10L); set(c, kSlow, 100L); set(c, kSlowFor, 15L); set(c, kNoSignal, 1L);
    set(c, kWrite, &written);
    set(c, kWriteTo, static_cast<void*>(&sink));
    const int code = safe ? run(c) : 1;
    long status = 0;
    info(c, kStatus, &status);
    if (code == 0) sink.r.status = int(status); else if (sink.r.error.empty()) sink.r.error = "no connection";
    end(c);
}
#endif

Reply get(const std::string& url, const std::string& file, int64_t limit, const std::function<bool(int64_t)>& progress) {
    Reply r;
    if (!allowed(url)) { r.error = "not allowed"; return r; }
    std::FILE* f = file.empty() ? nullptr : open_file(file);
    if (!file.empty() && !f) { r.error = "cannot write"; return r; }
    Sink sink{r, f, limit, progress};
    fetch(url, sink);
    if (f && std::fclose(f)) { r.status = 0; r.error = "cannot write"; }
    return r;
}
#endif

} // namespace ui::update
