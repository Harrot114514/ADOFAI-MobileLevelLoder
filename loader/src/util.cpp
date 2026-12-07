#include "util.hpp"
#include <android/log.h>
#include <link.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <mutex>
#include <errno.h>

// ------------------------------------------------------------------ logging
// Every line goes to logcat AND is appended to the on-disk log:
//   /storage/emulated/0/Android/data/com.fizzd.connectedworlds/files/log/adofailoader.log
// Levels: [I] info / [W] warn / [E] error.
static std::mutex g_log_mutex;
static FILE* g_log_file = nullptr;
static bool g_log_tried = false;
static bool g_log_enabled = true;
static bool g_log_setting_loaded = false;

// The game data dir base, resolved at runtime from /proc/self/cmdline
// (the process name == the package name), so renaming the package doesn't
// break the tool.
static char g_data_dir[512] = "";

static void resolve_data_dir() {
    char cmdline[256] = "";
    FILE* f = fopen("/proc/self/cmdline", "rb");
    if (f) {
        size_t n = fread(cmdline, 1, sizeof(cmdline) - 1, f);
        fclose(f);
        cmdline[n] = 0;
    }
    const char* pkg = cmdline[0] ? cmdline : "com.fizzd.connectedworlds";
    snprintf(g_data_dir, sizeof(g_data_dir),
             "/storage/emulated/0/Android/data/%s/files", pkg);
}

const char* get_data_dir() {
    static std::once_flag data_dir_once;
    std::call_once(data_dir_once, resolve_data_dir);
    return g_data_dir;
}

static void mkdirs(const char* path) {
    // create each path component (mkdir is not recursive); needed for
    // renamed packages whose /Android/data/<pkg> root doesn't exist yet
    char tmp[700];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char* p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0777);
            *p = '/';
        }
    }
    mkdir(tmp, 0777);
}

static void log_file_open() {
    if (g_log_file || g_log_tried) return;
    g_log_tried = true;
    const char* data_dir = get_data_dir();
    char dir[700];
    snprintf(dir, sizeof(dir), "%s/log", data_dir);
    mkdirs(data_dir);
    mkdirs(dir);
    char path[800];
    snprintf(path, sizeof(path), "%s/adofailoader.log", dir);
    g_log_file = fopen(path, "a");
}

static void log_marker_path(char* path, size_t size) {
    snprintf(path, size, "%s/adofailoader-log.disabled", get_data_dir());
}

// Caller holds g_log_mutex. Read this before the first startup log so an
// opted-out session does not create a file during JNI initialization.
static bool log_enabled_locked() {
    if (!g_log_setting_loaded) {
        char path[700];
        log_marker_path(path, sizeof(path));
        struct stat st;
        g_log_enabled = stat(path, &st) != 0;
        g_log_setting_loaded = true;
    }
    return g_log_enabled;
}

bool log_enabled() {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    return log_enabled_locked();
}

bool log_set_enabled(bool enabled) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    if (enabled == log_enabled_locked()) return true;

    char path[700];
    log_marker_path(path, sizeof(path));
    if (enabled) {
        if (remove(path) != 0 && errno != ENOENT) return false;
    } else {
        mkdirs(get_data_dir());
        FILE* marker = fopen(path, "w");
        if (!marker) return false;
        fclose(marker);
        if (g_log_file) {
            fclose(g_log_file);
            g_log_file = nullptr;
        }
    }
    g_log_tried = false;
    g_log_enabled = enabled;
    return true;
}

void log_line(int level, const char* fmt, ...) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    if (!log_enabled_locked()) return;
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    __android_log_print(level == LOG_ERROR ? ANDROID_LOG_ERROR :
                        level == LOG_WARN ? ANDROID_LOG_WARN : ANDROID_LOG_INFO,
                        TAG, "%s", msg);

    if (!g_log_file) log_file_open();
    if (g_log_file) {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        struct tm tmv;
        localtime_r(&ts.tv_sec, &tmv);
        char stamp[32];
        strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &tmv);
        fprintf(g_log_file, "[%s.%03ld] [%s] %s\n", stamp, ts.tv_nsec / 1000000,
                level == LOG_ERROR ? "E" : level == LOG_WARN ? "W" : "I", msg);
        fflush(g_log_file);
    }
}

void log_info(const char* fmt, ...) {
    char msg[1024];
    va_list ap; va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    log_line(LOG_INFO, "%s", msg);
}
void log_error(const char* fmt, ...) {
    char msg[1024];
    va_list ap; va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    log_line(LOG_ERROR, "%s", msg);
}

void log_clear() {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    if (g_log_file) {
        fclose(g_log_file);
        g_log_file = nullptr;
    }
    g_log_tried = false;
    char path[700];
    snprintf(path, sizeof(path), "%s/log/adofailoader.log", get_data_dir());
    remove(path);
}

static uint64_t g_found_base = 0;
static const char* g_find_name = nullptr;

static int dl_callback(struct dl_phdr_info* info, size_t size, void* data) {
    (void)size; (void)data;
    const char* name = info->dlpi_name;
    if (!name || !name[0]) return 0;
    // basename
    const char* base = strrchr(name, '/');
    base = base ? base + 1 : name;
    if (strcmp(base, g_find_name) == 0) {
        g_found_base = (uint64_t)info->dlpi_addr;
        return 1;
    }
    return 0;
}

uint64_t find_module_base(const char* name) {
    g_found_base = 0;
    g_find_name = name;
    dl_iterate_phdr(dl_callback, nullptr);
    return g_found_base;
}

uint8_t* read_file(const char* path, size_t* out_size) {
    FILE* f = fopen(path, "rb");
    if (!f) return nullptr;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return nullptr; }
    uint8_t* buf = (uint8_t*)malloc((size_t)sz);
    if (!buf) { fclose(f); return nullptr; }
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (rd != (size_t)sz) { free(buf); return nullptr; }
    if (out_size) *out_size = (size_t)sz;
    return buf;
}
