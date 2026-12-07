#pragma once
#include <stdint.h>
#include <stddef.h>

#define TAG "ADoFaiLoader"

#ifdef __cplusplus
extern "C" {
#endif
enum { LOG_INFO = 1, LOG_WARN = 2, LOG_ERROR = 3 };
// Log a line to logcat AND the on-disk log file
// (/sdcard/Android/data/com.fizzd.connectedworlds/files/log/adofailoader.log).
void log_line(int level, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
void log_info(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void log_error(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
// The persistent switch controls both loader logcat and the on-disk log.
bool log_enabled();
bool log_set_enabled(bool enabled);
// Delete the on-disk log file (the next enabled log line recreates it).
void log_clear();
// The game data dir base (resolved from /proc/self/cmdline at runtime).
const char* get_data_dir();
#ifdef __cplusplus
}
#endif

#define LOGI(...) log_line(LOG_INFO, __VA_ARGS__)
#define LOGW(...) log_line(LOG_WARN, __VA_ARGS__)
#define LOGE(...) log_line(LOG_ERROR, __VA_ARGS__)

#ifdef __cplusplus
#include <string>

struct LoaderSettings {
    bool english = false;
    bool light_theme = false;
    bool no_fail = false;
    bool autoplay = false;
    bool show_only_levels = true;
    bool logging = true;
    int difficulty = 1;
    std::string last_level_dir;
};

LoaderSettings loader_read_settings();
bool loader_save_settings(const LoaderSettings& settings);
#endif

// Find the base address of a loaded module by name (returns 0 if not loaded).
uint64_t find_module_base(const char* name);

// Read a file fully into memory (caller frees).
uint8_t* read_file(const char* path, size_t* out_size);
