#include "input.hpp"
#include "hooks.hpp"
#include "il2cpp.hpp"
#include "game.hpp"
#include "util.hpp"
#include <string.h>
#include <algorithm>
#include <mutex>
#include <atomic>
#include <string>

// RVAs (from dump)
static const uint64_t RVA_Input_get_touchCount    = 0x46206DC; // static int Input.get_touchCount()
static const uint64_t RVA_Input_GetTouch          = 0x461FE20; // static Touch Input.GetTouch(int)
static const uint64_t RVA_Input_get_touches       = 0x4620818; // static Touch[] Input.get_touches()
static const uint64_t RVA_Input_GetMouseButton    = 0x461FD44; // static bool Input.GetMouseButton(int)
static const uint64_t RVA_Input_GetMouseButtonDown= 0x461FD80;
static const uint64_t RVA_Input_GetMouseButtonUp  = 0x461FDBC;
static const uint64_t RVA_Input_get_mousePosition = 0x4620204; // static Vector3 (HFA)

// Touch struct layout (verified in dump): fingerId @0, position @4, phase @36
#define TOUCH_POS   4
#define TOUCH_PHASE 36
#define TOUCH_SIZE  68

// asm helpers (hooks_asm.S)
extern "C" void call_get_touch_orig(void* fn, void* retbuf, int index);
extern "C" void hk_GetTouch_asm(void);

static std::atomic<bool> g_ui_open{false};
static std::atomic<bool> g_button_tapped{false};
static FloatingButtonLayout g_btn{};
static std::mutex g_btn_mutex;
static float g_display_w = 0.0f, g_display_h = 0.0f;

// Floating-button gesture and touch consumption share the rect mutex.
static int32_t g_btn_finger = -1;
static float g_btn_press_x = 0, g_btn_press_y = 0;
static float g_btn_origin_x = 0, g_btn_origin_y = 0;
static bool  g_btn_moved = false;

static std::mutex g_touch_mutex;
static TouchEvent g_touches[16];
static int  g_touch_count = -1; // no sample pending for the renderer

static int32_t g_consumed_finger = -1;

// main-thread action queue
static std::mutex g_act_mutex;
static std::string g_pending_load;
static bool g_pending_pause = false;
static bool g_pending_resume = false;

typedef int32_t (*pfn_get_touchcount)(void);
typedef bool    (*pfn_get_mouse_button)(int32_t button);
typedef void*   (*pfn_get_touches)(void);

// il2cpp returns UnityEngine.Vector3 (12-byte HFA) in s0/s1/s2 (AAPCS64),
// NOT via sret. Model it as a 3-float struct so clang uses the same convention.
struct Vec3 { float x, y, z; };
typedef Vec3    (*pfn_get_mouse_position)(void);

static pfn_get_touchcount   orig_touchcount = nullptr;
static void* raw_gettouch = nullptr;  // trampoline or unpatched managed entry
static pfn_get_touchcount raw_touchcount = nullptr;
static pfn_get_mouse_button orig_mouse_btn      = nullptr;
static pfn_get_mouse_button orig_mouse_btn_down = nullptr;
static pfn_get_mouse_button orig_mouse_btn_up   = nullptr;
static pfn_get_mouse_position orig_mouse_pos = nullptr;
static pfn_get_touches      orig_get_touches = nullptr;

// ---------------------------------------------------------------- helpers

static void process_main_thread_actions() {
    std::string load;
    bool pause = false, resume = false;
    {
        std::lock_guard<std::mutex> lk(g_act_mutex);
        load = g_pending_load;
        pause = g_pending_pause;
        g_pending_pause = false;
        resume = g_pending_resume;
        g_pending_resume = false;
    }
    if (resume) {
        game_resume_overlay_pause();
    }
    if (pause) {
        game_pause_for_overlay();
    }
    if (!load.empty()) {
        if (!game_load_level(load.c_str())) {
            // keep it pending and retry on a later poll
            std::lock_guard<std::mutex> lk(g_act_mutex);
            if (g_pending_load.empty()) g_pending_load = load;
        } else {
            std::lock_guard<std::mutex> lk(g_act_mutex);
            g_pending_load.clear();
        }
    }
    game_apply_queued_options();
}

static TouchEvent unpack_touch(const uint8_t* raw) {
    TouchEvent touch;
    memcpy(&touch.finger, raw, sizeof(touch.finger));
    memcpy(&touch.x, raw + TOUCH_POS, sizeof(touch.x));
    memcpy(&touch.y, raw + TOUCH_POS + sizeof(touch.x), sizeof(touch.y));
    memcpy(&touch.phase, raw + TOUCH_PHASE, sizeof(touch.phase));
    return touch;
}

static void dock_button(ButtonEdge edge) {
    constexpr float visible = 0.40f;
    g_btn.edge = edge;
    switch (edge) {
        case ButtonEdge::Left:   g_btn.x = -g_btn.width * (1.0f - visible); break;
        case ButtonEdge::Right:  g_btn.x = g_display_w - g_btn.width * visible; break;
        case ButtonEdge::Top:    g_btn.y = -g_btn.height * (1.0f - visible); break;
        case ButtonEdge::Bottom: g_btn.y = g_display_h - g_btn.height * visible; break;
        case ButtonEdge::None:   break;
    }
}

static void finish_button_gesture(bool cancelled) {
    if (g_btn_moved) {
        const float distances[] = {
            g_btn.x, g_display_w - g_btn.x - g_btn.width,
            g_btn.y, g_display_h - g_btn.y - g_btn.height,
        };
        const ButtonEdge edges[] = {
            ButtonEdge::Left, ButtonEdge::Right, ButtonEdge::Top, ButtonEdge::Bottom,
        };
        const float* nearest = std::min_element(distances, distances + 4);
        if (*nearest <= std::min(g_display_w, g_display_h) * 0.10f) {
            dock_button(edges[nearest - distances]);
        }
    } else if (!cancelled) {
        g_button_tapped.store(true);
    }
    g_btn_finger = -1;
}

static void update_button_drag(float x, float y) {
    const float dx = x - g_btn_press_x, dy = y - g_btn_press_y;
    if (dx * dx + dy * dy > 12.0f * 12.0f) g_btn_moved = true;
    if (!g_btn_moved) return;
    g_btn.edge = ButtonEdge::None;
    g_btn.x = std::clamp(g_btn_origin_x + dx, 0.0f, g_display_w - g_btn.width);
    g_btn.y = std::clamp(g_btn_origin_y + dy, 0.0f, g_display_h - g_btn.height);
}

using ScreenDimension = int (*)();

struct ScreenGetters {
    ScreenDimension width;
    ScreenDimension height;
};

static ScreenGetters resolve_screen_getters() {
    if (!il2cpp.resolve_icall) return {};
    // Use the native entry points registered by Unity. The caller is already
    // on the game thread and has read a touch from Unity's input system.
    return {
        reinterpret_cast<ScreenDimension>(il2cpp.resolve_icall("UnityEngine.Screen::get_width()")),
        reinterpret_cast<ScreenDimension>(il2cpp.resolve_icall("UnityEngine.Screen::get_height()")),
    };
}

static bool route_touch_samples(TouchEvent* touches, int count) {
    const bool ui_open = g_ui_open.load();
    int width = 0, height = 0;
    if (count > 0) {
        static const ScreenGetters screen = resolve_screen_getters();
        if (screen.width && screen.height) {
            width = screen.width();
            height = screen.height();
        }
    }
    bool consumed = false;
    {
        std::lock_guard<std::mutex> lock(g_btn_mutex);
        const float sx = width > 0 && g_display_w > 0 ? g_display_w / width : 1.0f;
        const float sy = height > 0 && g_display_h > 0 ? g_display_h / height : 1.0f;
        bool seen_button_finger = false;
        bool seen_consumed_finger = false;
        for (int i = 0; i < count; ++i) {
            TouchEvent& touch = touches[i];
            touch.x *= sx;
            touch.y *= sy;
            if (ui_open) continue;
            const float y = g_display_h - touch.y;
            if (touch.phase == 0 && g_btn_finger < 0 && !g_button_tapped.load() &&
                g_display_w > 0 && touch.x >= g_btn.x && touch.x <= g_btn.x + g_btn.width &&
                y >= g_btn.y && y <= g_btn.y + g_btn.height) {
                g_btn_finger = touch.finger;
                g_consumed_finger = touch.finger;
                g_btn_press_x = touch.x;
                g_btn_press_y = y;
                g_btn_moved = false;
                g_btn_origin_x = std::clamp(g_btn.x, 0.0f, g_display_w - g_btn.width);
                g_btn_origin_y = std::clamp(g_btn.y, 0.0f, g_display_h - g_btn.height);
            }
            if (touch.finger == g_btn_finger) {
                seen_button_finger = true;
                if (touch.phase != 4) update_button_drag(touch.x, y);
                if (touch.phase >= 3) finish_button_gesture(touch.phase == 4);
            }
            if (touch.finger == g_consumed_finger) seen_consumed_finger = true;
        }
        // Some Unity polling paths stop reporting a finger without an Ended
        // sample. Release the capture so the next gesture can still start.
        if (!ui_open && g_btn_finger >= 0 && !seen_button_finger) finish_button_gesture(false);
        if (!seen_consumed_finger) g_consumed_finger = -1;
        consumed = seen_consumed_finger;
    }

    {
        std::lock_guard<std::mutex> lock(g_touch_mutex);
        if (count == 0 && g_touch_count > 0) {
            // Keep a pending release across an empty Unity poll.
            int releases = 0;
            for (int i = 0; i < g_touch_count; ++i) {
                if (g_touches[i].phase >= 3) g_touches[releases++] = g_touches[i];
            }
            g_touch_count = releases;
        } else {
            memcpy(g_touches, touches, sizeof(TouchEvent) * count);
            g_touch_count = count;
        }
    }

    // Managed scene changes can re-enter an input hook on this thread.
    static thread_local bool processing = false;
    if (!processing) {
        processing = true;
        if (!game_ready()) game_init();
        if (game_ready()) process_main_thread_actions();
        processing = false;
    }
    return ui_open || consumed;
}

static bool sample_touch_count(int count) {
    if (!raw_gettouch || count < 0) return g_ui_open.load();
    TouchEvent samples[16];
    const int n = std::min(count, 16);
    for (int i = 0; i < n; ++i) {
        uint8_t raw[TOUCH_SIZE];
        call_get_touch_orig(raw_gettouch, raw, i);
        samples[i] = unpack_touch(raw);
    }
    return route_touch_samples(samples, n);
}

static bool suppress_mouse_input(int button) {
    if (button == 0 && raw_touchcount && raw_gettouch) {
        return sample_touch_count(raw_touchcount());
    }
    return g_ui_open.load();
}

// ---------------------------------------------------------------- hooks

extern "C" int32_t hk_get_touchCount() {
    if (!orig_touchcount) return 0;
    const int count = orig_touchcount();
    return sample_touch_count(count) ? 0 : count;
}

extern "C" void hk_GetTouch_c(int32_t index, void* retbuf) {
    if (raw_gettouch) call_get_touch_orig(raw_gettouch, retbuf, index);
    bool consumed = false;
    {
        std::lock_guard<std::mutex> lock(g_btn_mutex);
        consumed = g_consumed_finger >= 0;
    }
    if (!raw_gettouch || g_ui_open.load() || consumed) {
        memset(retbuf, 0, TOUCH_SIZE);
        const int32_t cancelled = 4;
        memcpy(static_cast<uint8_t*>(retbuf) + TOUCH_PHASE, &cancelled, sizeof(cancelled));
    }
}

extern "C" bool hk_GetMouseButton(int32_t button) {
    const bool pressed = orig_mouse_btn && orig_mouse_btn(button);
    return suppress_mouse_input(button) ? false : pressed;
}
extern "C" bool hk_GetMouseButtonDown(int32_t button) {
    const bool pressed = orig_mouse_btn_down && orig_mouse_btn_down(button);
    return suppress_mouse_input(button) ? false : pressed;
}
extern "C" bool hk_GetMouseButtonUp(int32_t button) {
    const bool released = orig_mouse_btn_up && orig_mouse_btn_up(button);
    return suppress_mouse_input(button) ? false : released;
}
extern "C" Vec3 hk_get_mousePosition_c() {
    if (!orig_mouse_pos) return Vec3{0, 0, 0};
    Vec3 v = orig_mouse_pos();
    if (g_ui_open.load()) return Vec3{0, 0, 0};
    return v;
}

extern "C" void* hk_get_touches() {
    auto* array = orig_get_touches ? static_cast<uint8_t*>(orig_get_touches()) : nullptr;
    if (!array) return nullptr;

    // Unity's get_touches implementation calls the native input API directly.
    // Read the array before masking it so it feeds the same overlay path.
    uint64_t length;
    memcpy(&length, array + 0x18, sizeof(length));
    const int n = static_cast<int>(std::min<uint64_t>(length, 16));
    TouchEvent samples[16];
    for (int i = 0; i < n; ++i) samples[i] = unpack_touch(array + 0x20 + i * TOUCH_SIZE);
    if (route_touch_samples(samples, n)) {
        length = 0;
        memcpy(array + 0x18, &length, sizeof(length));
    }
    return array;
}

// ---------------------------------------------------------------- public

bool input_hooks_install() {
    if (orig_touchcount) return true; // already installed
    if (!g_il2cpp_base) return false;

    void* get_touch = reinterpret_cast<void*>(g_il2cpp_base + RVA_Input_GetTouch);
    void* touch_trampoline = hook_install(get_touch, reinterpret_cast<void*>(&hk_GetTouch_asm));
    raw_gettouch = touch_trampoline ? touch_trampoline : get_touch;
    void* touch_count = reinterpret_cast<void*>(g_il2cpp_base + RVA_Input_get_touchCount);
    orig_touchcount = reinterpret_cast<pfn_get_touchcount>(
        hook_install(touch_count, reinterpret_cast<void*>(&hk_get_touchCount)));
    raw_touchcount = orig_touchcount ? orig_touchcount : reinterpret_cast<pfn_get_touchcount>(touch_count);
    orig_mouse_btn = (pfn_get_mouse_button)hook_install(
        (void*)(g_il2cpp_base + RVA_Input_GetMouseButton), (void*)&hk_GetMouseButton);
    orig_mouse_btn_down = (pfn_get_mouse_button)hook_install(
        (void*)(g_il2cpp_base + RVA_Input_GetMouseButtonDown), (void*)&hk_GetMouseButtonDown);
    orig_mouse_btn_up = (pfn_get_mouse_button)hook_install(
        (void*)(g_il2cpp_base + RVA_Input_GetMouseButtonUp), (void*)&hk_GetMouseButtonUp);
    orig_mouse_pos = (pfn_get_mouse_position)hook_install(
        (void*)(g_il2cpp_base + RVA_Input_get_mousePosition), (void*)&hk_get_mousePosition_c);
    orig_get_touches = (pfn_get_touches)hook_install(
        (void*)(g_il2cpp_base + RVA_Input_get_touches), (void*)&hk_get_touches);

    const bool ok = orig_touchcount || orig_get_touches || orig_mouse_btn ||
                    orig_mouse_btn_down || orig_mouse_btn_up;
    LOGI("input: hooks %s (count=%p touch=%p array=%p mouse=%p down=%p up=%p)",
         ok ? "ok" : "FAILED", (void*)orig_touchcount, touch_trampoline,
         (void*)orig_get_touches, (void*)orig_mouse_btn,
         (void*)orig_mouse_btn_down, (void*)orig_mouse_btn_up);
    return ok;
}

FloatingButtonLayout input_layout_button(float display_w, float display_h, float width, float height) {
    std::lock_guard<std::mutex> lock(g_btn_mutex);
    width = std::min(width, display_w);
    height = std::min(height, display_h);
    if (g_display_w == display_w && g_display_h == display_h &&
        g_btn.width == width && g_btn.height == height) return g_btn;

    const float x = g_display_w > 0 ? g_btn.x * display_w / g_display_w : 10.0f;
    const float y = g_display_h > 0 ? g_btn.y * display_h / g_display_h : 10.0f;
    g_display_w = display_w;
    g_display_h = display_h;
    g_btn.width = width;
    g_btn.height = height;
    g_btn.x = std::clamp(x, 0.0f, display_w - width);
    g_btn.y = std::clamp(y, 0.0f, display_h - height);
    dock_button(g_btn.edge);
    // The viewport changed during a gesture. The next press starts from
    // the new bounds rather than from the old finger origin.
    g_btn_finger = -1;
    return g_btn;
}

bool input_button_tapped() {
    return g_button_tapped.exchange(false);
}

void input_set_ui_open(bool open) {
    {
        std::lock_guard<std::mutex> lk(g_btn_mutex);
        if (open) g_btn_finger = -1;
        else g_consumed_finger = -1;
    }
    g_ui_open.store(open);
}
bool input_ui_open() { return g_ui_open.load(); }

int input_pop_touches(TouchEvent* out, int n) {
    std::lock_guard<std::mutex> lk(g_touch_mutex);
    int c = g_touch_count < n ? g_touch_count : n;
    if (c > 0) memcpy(out, g_touches, sizeof(TouchEvent) * c);
    g_touch_count = -1;
    return c;
}

void input_queue_load_level(const char* path) {
    std::lock_guard<std::mutex> lk(g_act_mutex);
    g_pending_load = path;
}

void input_queue_pause_toggle_for_overlay() {
    std::lock_guard<std::mutex> lk(g_act_mutex);
    g_pending_pause = true;
}

void input_queue_resume_overlay_pause() {
    std::lock_guard<std::mutex> lk(g_act_mutex);
    g_pending_resume = true;
}

#ifdef INPUT_TEST
void input_test_set_orig(void* touchcount, void* gettouch, void* mb, void* mbd,
                         void* mbu, void* mousepos, void* gettouches) {
    orig_touchcount = (pfn_get_touchcount)touchcount;
    raw_touchcount = orig_touchcount;
    raw_gettouch = gettouch;
    orig_mouse_btn = (pfn_get_mouse_button)mb;
    orig_mouse_btn_down = (pfn_get_mouse_button)mbd;
    orig_mouse_btn_up = (pfn_get_mouse_button)mbu;
    orig_mouse_pos = (pfn_get_mouse_position)mousepos;
    orig_get_touches = (pfn_get_touches)gettouches;
}
#endif
