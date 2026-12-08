#include "util.hpp"
#include "il2cpp.hpp"
#include "game.hpp"
#include "input.hpp"
#include "render.hpp"
#include <jni.h>
#include <pthread.h>
#include <unistd.h>
#include <dlfcn.h>
#include <string.h>
#include <atomic>
#include <dirent.h>
#include <errno.h>

// Worker: waits for the game's il2cpp runtime, resolves the API and installs
// the render + input hooks. It is started either by JNI_OnLoad (repacked APK:
// dex-injected System.loadLibrary, very early) or by the constructor below
// (injection: JsHook / Zygisk / ptrace + dlopen, at any time).
// In both cases the game may still be booting when we start.
//
// IMPORTANT: this thread must NOT call any il2cpp API function — the il2cpp
// runtime is not initialized yet and calling e.g. il2cpp_thread_attach or
// domain lookups here crashes the process. Only dlsym (symbol resolution)
// and code patching are done here; all il2cpp calls are lazy, executed on
// the game main thread from the input hook (by then the runtime is up).

// Diagnostic probe: which shared-storage paths can this process open directly?
// (Scoped storage on targetSdk 30+ hides almost everything outside the app's
// own directories, and MANAGE_EXTERNAL_STORAGE cannot be granted to a package
// that does not declare it.)
static void probe_storage() {
    static const char* kPaths[] = {
        "/sdcard",
        "/sdcard/ADOFAILevels",
        "/sdcard/Download",
        "/sdcard/Android/data",
        "/storage/emulated/0/ADOFAILevels",
        nullptr,
    };
    for (int i = 0; kPaths[i]; i++) {
        DIR* d = opendir(kPaths[i]);
        if (!d) {
            LOGI("probe: opendir(\"%s\") -> DENIED (errno=%d)", kPaths[i], errno);
            continue;
        }
        // opendir() alone is not proof: scoped storage may open the directory
        // and then hide/fail the entries. Count what readdir() actually gives.
        int n = 0, err = 0;
        struct dirent* de;
        errno = 0;
        while ((de = readdir(d)) != nullptr) { n++; if (n >= 500) break; }
        err = errno;
        closedir(d);
        LOGI("probe: \"%s\" -> %s, entries=%d%s", kPaths[i], (n > 2 || err == 0) ? "OK" : "DENIED",
             n, err ? " (readdir errno)" : "");
    }
}

static void* bootstrap_thread(void*) {
    // 1) wait for libil2cpp.so
    for (int i = 0; i < 2000; i++) {
        g_il2cpp_base = find_module_base("libil2cpp.so");
        if (g_il2cpp_base) break;
        usleep(20 * 1000);
    }
    if (!g_il2cpp_base) { LOGE("bootstrap: libil2cpp.so never loaded"); return nullptr; }
    LOGI("bootstrap: libil2cpp.so @ 0x%llx", (unsigned long long)g_il2cpp_base);

    // 2) resolve il2cpp API symbols (dlsym only, no calls into il2cpp)
    for (int i = 0; i < 1000 && !il2cpp_resolve(); i++) usleep(20 * 1000);
    if (!il2cpp_resolve()) { LOGE("bootstrap: il2cpp API missing"); return nullptr; }

    // 3) install input hooks (touch funnel) and the EGL render hook.
    //    Game bindings (GCS/scrController) init lazily on the main thread.
    input_hooks_install();
    render_install_egl_hook();
    // Load-level pipeline hooks force the custom-level branch and guard the
    // game's internal-level path split from crashing on our file paths.
    game_install_load_level_hooks();

    probe_storage();
    LOGI("bootstrap: done (game bindings init lazily on first input poll)");
    return nullptr;
}

// ---------------------------------------------------------------------------
// Two entry points, one bootstrap:
//   * repacked APK : System.loadLibrary -> JNI_OnLoad
//   * injection    : dlopen()          -> __attribute__((constructor))
//                    (dlopen never calls JNI_OnLoad)
// The atomic flag makes double-entry harmless.
// ---------------------------------------------------------------------------
static std::atomic<bool> g_started{false};

static void start_bootstrap() {
    if (g_started.exchange(true)) {
        LOGI("init: bootstrap already started, skip");
        return;
    }
    pthread_t th;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_create(&th, &attr, bootstrap_thread, nullptr);
    pthread_attr_destroy(&attr);
}

// Injection entry. Kept file-local (hidden visibility); the linker records it
// in .init_array, so ld.so runs it right after the library is mapped.
__attribute__((constructor)) static void lib_entry_ctor() {
    LOGI("constructor: injected via dlopen - starting bootstrap");
    start_bootstrap();
}

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void* reserved) {
    (void)vm; (void)reserved;
    LOGI("JNI_OnLoad: ADoFai Mobile Level Loader v1.5.9");
    // Coexistence note: if the original example libTool.so is also loaded,
    // we isolate our rendering to Unity's main GL context only (see
    // render.cpp) so the two tools can run side by side.
    if (dlopen("libTool.so", RTLD_NOLOAD)) {
        LOGI("JNI_OnLoad: libTool detected - coexistence mode");
    }
    start_bootstrap();
    return JNI_VERSION_1_6;
}
