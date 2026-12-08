#include "util.hpp"
#include <android/log.h>
#include <link.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <mutex>

// ------------------------------------------------------------------ logging
// Every line goes to logcat AND is appended to the on-disk log:
//   /storage/emulated/0/Android/data/com.fizzd.connectedworlds/files/log/adofailoader.log
// Levels: [I] info / [W] warn / [E] error.
static std::mutex g_log_mutex;
static FILE* g_log_file = nullptr;
static bool g_log_tried = false;

// The game data dir base, resolved at runtime from /proc/self/cmdline
// (the process name == the package name), so renaming the package doesn't
// break the tool.
static char g_data_dir[512] = "";

static void resolve_data_dir() {
    if (g_data_dir[0]) return;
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
    resolve_data_dir();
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
    resolve_data_dir();
    char dir[700];
    snprintf(dir, sizeof(dir), "%s/log", g_data_dir);
    mkdirs(g_data_dir);
    mkdirs(dir);
    char path[800];
    snprintf(path, sizeof(path), "%s/adofailoader.log", dir);
    g_log_file = fopen(path, "a");
}

void log_line(int level, const char* fmt, ...) {
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    __android_log_print(level == LOG_ERROR ? ANDROID_LOG_ERROR :
                        level == LOG_WARN ? ANDROID_LOG_WARN : ANDROID_LOG_INFO,
                        TAG, "%s", msg);

    std::lock_guard<std::mutex> lk(g_log_mutex);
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
    {
        std::lock_guard<std::mutex> lk(g_log_mutex);
        if (g_log_file) { fclose(g_log_file); g_log_file = nullptr; }
    }
    // NOTE: do NOT call LOGI while holding g_log_mutex (log_line locks it
    // again -> deadlock). Build the path outside the lock.
    char path[700];
    snprintf(path, sizeof(path), "%s/log/adofailoader.log", g_data_dir);
    remove(path);
    log_line(LOG_INFO, "log: cleared");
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

// ------------------------------------------------- privileged filesystem

// Quote a string for /system/bin/sh (single quotes, embedded ones escaped).
std::string shell_quote(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

std::string root_exec(const std::string& cmd, int* exit_code) {
    // `timeout` keeps a silent root prompt from blocking the render thread
    // forever; 20s is enough for a human to tap "allow".
    std::string full = "timeout 20 su -c " + shell_quote(cmd) + " 2>/dev/null";
    FILE* p = popen(full.c_str(), "r");
    if (!p) {
        if (exit_code) *exit_code = -1;
        return std::string();
    }
    std::string out;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), p)) > 0) out.append(buf, n);
    int st = pclose(p);
    if (exit_code) *exit_code = (st == -1) ? -1 : WEXITSTATUS(st);
    return out;
}

bool root_available(bool refresh) {
    static int s = -1;   // -1 unknown, 0 no, 1 yes
    if (refresh) s = -1;
    if (s < 0) {
        int rc = -1;
        std::string out = root_exec("id", &rc);
        s = (rc == 0 && out.find("uid=0") != std::string::npos) ? 1 : 0;
        LOGI("root: su %s", s ? "available" : "not available");
    }
    return s == 1;
}

bool path_readable(const char* path) {
    return path && access(path, R_OK) == 0;
}

bool root_copy_file(const std::string& src, const std::string& dst) {
    int rc = -1;
    root_exec("cp -f " + shell_quote(src) + " " + shell_quote(dst) +
              " && chmod 644 " + shell_quote(dst), &rc);
    if (rc != 0) LOGE("root: copy '%s' -> '%s' failed (rc=%d)", src.c_str(), dst.c_str(), rc);
    else LOGI("root: copied '%s' -> '%s'", src.c_str(), dst.c_str());
    return rc == 0;
}
