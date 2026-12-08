#include "text_input.hpp"
#include "il2cpp.hpp"
#include "util.hpp"
#include <string>
#include <mutex>
#include <string.h>

namespace {

std::mutex  g_mx;
std::string g_text;
int         g_state = 0;          // 0 idle, 1 open, 2 done
bool        g_begin_req = false;
std::string g_initial;

Il2CppClass*       g_kb = nullptr;
const MethodInfo*  g_mOpen = nullptr;
const MethodInfo*  g_mGetText = nullptr;
const MethodInfo*  g_mGetStatus = nullptr;
Il2CppObject*      g_obj = nullptr;
// -1 = 还没试过, 1 = 可用, -2 = 这个 Unity 版本里没有
volatile int       g_avail = -1;

// il2cpp 的装箱对象：Il2CppObject{klass,monitor} + 值，64 位下偏移 16
inline int boxed_int(Il2CppObject* o) { return o ? *(int*)((char*)o + 16) : -1; }

std::string to_ascii(Il2CppString* s) {
    std::string out;
    if (!s) return out;
    for (int32_t i = 0; i < s->length; i++) {
        uint16_t c = s->chars[i];
        out.push_back(c < 0x80 ? (char)c : '?');
    }
    return out;
}

bool resolve() {
    if (g_kb) return true;
    if (g_avail == -2) return false;
    if (!il2cpp_resolve()) return false;       // il2cpp 还没起来，下次再试

    g_kb = il2cpp_find_class("UnityEngine.InputLegacyModule", "UnityEngine", "TouchScreenKeyboard");
    if (!g_kb) g_kb = il2cpp_find_class("UnityEngine.CoreModule", "UnityEngine", "TouchScreenKeyboard");
    if (!g_kb) {
        LOGE("ime: TouchScreenKeyboard not found");
        g_avail = -2;
        return false;
    }
    g_mOpen      = il2cpp.class_get_method_from_name(g_kb, "Open", 8);
    if (!g_mOpen) g_mOpen = il2cpp.class_get_method_from_name(g_kb, "Open", 6);
    g_mGetText   = il2cpp.class_get_method_from_name(g_kb, "get_text", 0);
    g_mGetStatus = il2cpp.class_get_method_from_name(g_kb, "get_status", 0);

    if (!g_mOpen || !g_mGetText) {
        LOGE("ime: methods missing (Open=%p get_text=%p)", (void*)g_mOpen, (void*)g_mGetText);
        g_avail = -2;
        return false;
    }
    g_avail = 1;
    LOGI("ime: TouchScreenKeyboard ready (Open=%p)", (void*)g_mOpen);
    return true;
}

} // namespace

// 只读缓存，绝不在渲染线程调用 il2cpp（会崩）。
bool ti_available() { return g_avail != -2; }

void ti_begin(const char* initial) {
    std::lock_guard<std::mutex> lk(g_mx);
    g_initial = initial ? initial : "";
    g_begin_req = true;
    g_state = 0;
}

void ti_end() {
    std::lock_guard<std::mutex> lk(g_mx);
    g_state = 2;
    g_begin_req = false;
    g_obj = nullptr;
}

int ti_state() {
    std::lock_guard<std::mutex> lk(g_mx);
    return g_state;
}

const char* ti_text() {
    static thread_local char buf[64];
    std::lock_guard<std::mutex> lk(g_mx);
    snprintf(buf, sizeof buf, "%s", g_text.c_str());
    return buf;
}

void ti_tick() {
    // 不在启动时解析：只有用户点了「系统键盘」才调用 il2cpp，
    // 避免在游戏启动早期碰到未完全初始化的运行时。
    bool begin = false;
    std::string initial;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        if (g_begin_req) { g_begin_req = false; begin = true; initial = g_initial; }
    }

    if (begin) {
        if (!resolve()) {
            std::lock_guard<std::mutex> lk(g_mx);
            g_state = 2;
            return;
        }
        Il2CppString* text = il2cpp.string_new(initial.c_str());
        Il2CppString* hint = il2cpp.string_new("ADOFAILoader-XXXXXXXXXX");
        int32_t type = 0;                 // TouchScreenKeyboardType.Default
        bool autocorrect = false, multiline = false, secure = false, alert = false;
        int32_t limit = 10;
        Il2CppException* exc = nullptr;
        Il2CppObject* obj = nullptr;

        if (il2cpp.class_get_method_from_name(g_kb, "Open", 8)) {
            void* args[8] = { text, &type, &autocorrect, &multiline, &secure, &alert, hint, &limit };
            obj = il2cpp.runtime_invoke(g_mOpen, nullptr, args, &exc);
        } else {
            void* args[6] = { text, &type, &autocorrect, &multiline, &secure, &alert };
            obj = il2cpp.runtime_invoke(g_mOpen, nullptr, args, &exc);
        }
        if (exc) {
            LOGE("ime: Open threw");
            obj = nullptr;
        }
        LOGI("ime: keyboard opened (%p)", (void*)obj);

        std::lock_guard<std::mutex> lk(g_mx);
        g_obj = obj;
        g_state = obj ? 1 : 2;
        if (!obj) g_text.clear();
        return;
    }

    if (!g_obj) return;

    Il2CppException* exc = nullptr;
    Il2CppObject* t = il2cpp.runtime_invoke(g_mGetText, g_obj, nullptr, &exc);
    std::string txt = to_ascii((Il2CppString*)t);

    int status = -1;
    if (g_mGetStatus) {
        exc = nullptr;
        Il2CppObject* st = il2cpp.runtime_invoke(g_mGetStatus, g_obj, nullptr, &exc);
        status = boxed_int(st);
    }

    std::lock_guard<std::mutex> lk(g_mx);
    if (g_state == 1) g_text = txt;
    // 1=Done 2=Canceled 3=LostFocus
    if (status >= 1 && status <= 3) {
        g_state = 2;
        g_obj = nullptr;
        LOGI("ime: closed (status=%d, text='%s')", status, g_text.c_str());
    }
}
