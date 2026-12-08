#include "sysinfo.hpp"
#include "game.hpp"
#include "il2cpp.hpp"
#include "util.hpp"
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/system_properties.h>
#include <stdlib.h>

namespace {

char g_pkg[128]   = "";
char g_unity[64]  = "";
char g_game[64]   = "";
char g_android[32] = "";
char g_device[96] = "";
char g_abi[16]    = "";
bool g_pkg_done = false;
bool g_ver_done = false;

void load_pkg() {
    if (g_pkg_done) return;
    g_pkg_done = true;
    FILE* f = fopen("/proc/self/cmdline", "rb");
    if (!f) return;
    size_t n = fread(g_pkg, 1, sizeof(g_pkg) - 1, f);
    fclose(f);
    if (n) {
        g_pkg[n] = 0;
        char* colon = strchr(g_pkg, ':');      // com.pkg:service → com.pkg
        if (colon) *colon = 0;
    }
}

void load_props() {
    static bool done = false;
    if (done) return;
    done = true;
    char v[PROP_VALUE_MAX] = "";
    if (__system_property_get("ro.build.version.release", v) > 0)
        snprintf(g_android, sizeof g_android, "%s", v);
    if (__system_property_get("ro.product.model", v) > 0)
        snprintf(g_device, sizeof g_device, "%s", v);
    snprintf(g_abi, sizeof g_abi, "%s",
#if defined(__aarch64__)
             "arm64-v8a"
#elif defined(__arm__)
             "armeabi-v7a"
#elif defined(__x86_64__)
             "x86_64"
#else
             "unknown"
#endif
    );
}

// 只在主线程、且 game_init() 之后调用
std::string app_static_string(const char* method) {
    Il2CppClass* app = il2cpp_find_class("UnityEngine.CoreModule", "UnityEngine", "Application");
    if (!app) app = il2cpp_find_class("UnityEngine", "UnityEngine", "Application");
    if (!app) return "";
    const MethodInfo* m = il2cpp.class_get_method_from_name(app, method, 0);
    if (!m) return "";
    Il2CppException* exc = nullptr;
    Il2CppObject* r = il2cpp.runtime_invoke(m, nullptr, nullptr, &exc);
    if (!r || exc) return "";
    Il2CppString* str = (Il2CppString*)r;
    std::string out;
    for (int32_t i = 0; i < str->length; i++)
        out.push_back(str->chars[i] < 0x80 ? (char)str->chars[i] : '?');
    return out;
}

} // namespace

void si_refresh() {
    load_pkg();
    load_props();
    if (g_ver_done) return;
    if (!game_ready()) return;          // 等绑定就绪，避免过早调 il2cpp
    std::string u = app_static_string("get_unityVersion");
    std::string g = app_static_string("get_version");
    snprintf(g_unity, sizeof g_unity, "%s", u.c_str());
    snprintf(g_game, sizeof g_game, "%s", g.c_str());
    g_ver_done = true;
    LOGI("sysinfo: unity=%s game=%s pkg=%s", g_unity, g_game, g_pkg);
}

float si_density() {
    static float d = 0.0f;
    if (d <= 0.0f) {
        char v[PROP_VALUE_MAX] = "";
        int dpi = 0;
        if (__system_property_get("ro.sf.lcd_density", v) > 0) dpi = atoi(v);
        if (dpi <= 0) {
            if (__system_property_get("ro.sf.lcd_density_secondary", v) > 0) dpi = atoi(v);
        }
        d = (dpi > 0) ? (float)dpi / 160.0f : 2.75f;
        LOGI("sysinfo: density %.2f (dpi=%d)", d, dpi);
    }
    return d;
}

const char* si_package()        { load_pkg(); return g_pkg; }
const char* si_unity_version()  { return g_unity; }
const char* si_game_version()   { return g_game; }
const char* si_android_version(){ load_props(); return g_android; }
const char* si_abi()            { load_props(); return g_abi; }
const char* si_device()         { load_props(); return g_device; }
