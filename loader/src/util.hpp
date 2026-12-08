#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>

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
// Delete the on-disk log file (next log line recreates it).
void log_clear();
// The game data dir base (resolved from /proc/self/cmdline at runtime).
const char* get_data_dir();
#ifdef __cplusplus
}
#endif

#define LOGI(...) log_line(LOG_INFO, __VA_ARGS__)
#define LOGW(...) log_line(LOG_WARN, __VA_ARGS__)
#define LOGE(...) log_line(LOG_ERROR, __VA_ARGS__)

// Find the base address of a loaded module by name (returns 0 if not loaded).
uint64_t find_module_base(const char* name);

// Read a file fully into memory (caller frees).
uint8_t* read_file(const char* path, size_t* out_size);

// ---------------------------------------------------------------------------
// Privileged filesystem access
//
// The loader runs inside the game process, i.e. as the game's uid. Directories
// like "/" or another app's data are not readable that way, so when `su` is
// available we shell out to it for listing / copying. Everything degrades
// gracefully: no root -> plain POSIX calls only.
// ---------------------------------------------------------------------------

// Quote a string for /system/bin/sh.
std::string shell_quote(const std::string& s);

// True when `su` exists and grants uid 0. Result is cached; `refresh` re-tests.
bool root_available(bool refresh = false);

// Run a shell command through su, return its stdout. `exit_code` receives the
// command's exit status (-1 when popen itself failed).
std::string root_exec(const std::string& cmd, int* exit_code = nullptr);

// Copy one file with root privileges (source may be unreadable by the app).
bool root_copy_file(const std::string& src, const std::string& dst);

// True when the current process can read the path.
bool path_readable(const char* path);
