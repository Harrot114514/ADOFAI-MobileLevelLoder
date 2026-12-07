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
#include <limits.h>
#include <string_view>
#include <unistd.h>

// ------------------------------------------------------------------ logging
// Every line goes to logcat AND is appended to the on-disk log:
//   /storage/emulated/0/Android/data/com.fizzd.connectedworlds/files/log/adofailoader.log
// Levels: [I] info / [W] warn / [E] error.
static std::mutex g_log_mutex;
static FILE* g_log_file = nullptr;
static bool g_log_tried = false;
static LoaderSettings g_settings;
static bool g_settings_loaded = false;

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

static std::string settings_file() {
    return std::string(get_data_dir()) + "/adofai_loader.ini";
}

static std::string legacy_log_marker() {
    return std::string(get_data_dir()) + "/adofailoader-log.disabled";
}

static std::string_view trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r");
    if (first == text.npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

static std::string quote_ini(std::string_view value) {
    std::string text = "\"";
    for (char c : value) {
        switch (c) {
            case '\\': text += "\\\\"; break;
            case '"': text += "\\\""; break;
            case '\n': text += "\\n"; break;
            case '\r': text += "\\r"; break;
            case '\t': text += "\\t"; break;
            default: text += c; break;
        }
    }
    text += '"';
    return text;
}

static bool read_ini_value(std::string_view raw, std::string& value) {
    raw = trim(raw);
    value.clear();
    if (raw.empty() || raw.front() != '"') {
        value.assign(raw);
        return true;
    }
    if (raw.size() < 2 || raw.back() != '"') return false;

    for (size_t i = 1; i + 1 < raw.size(); ++i) {
        char c = raw[i];
        if (c == '"') return false;
        if (c == '\\') {
            if (++i + 1 >= raw.size()) return false;
            switch (raw[i]) {
                case 'n': c = '\n'; break;
                case 'r': c = '\r'; break;
                case 't': c = '\t'; break;
                case '"':
                case '\\': c = raw[i]; break;
                default: return false;
            }
        }
        value += c;
    }
    return true;
}

static void read_boolean(std::string_view value, bool& setting) {
    if (value == "true" || value == "1") setting = true;
    if (value == "false" || value == "0") setting = false;
}

static void read_difficulty(std::string_view value, LoaderSettings& settings) {
    if (value.size() == 1 && value[0] >= '0' && value[0] <= '2') {
        settings.difficulty = value[0] - '0';
    }
}

static void read_directory_setting(std::string_view path, LoaderSettings& settings) {
    if (path.empty() ||
        (path.size() < PATH_MAX && path.front() == '/' && path.find('\0') == path.npos)) {
        settings.last_level_dir.assign(path);
    }
}

static void read_key_value_settings(std::string_view contents, LoaderSettings& settings) {
    if (contents.substr(0, 3) == "\xef\xbb\xbf") contents.remove_prefix(3);
    std::string value;
    while (!contents.empty()) {
        const size_t end = contents.find('\n');
        const auto line = trim(contents.substr(0, end));
        contents.remove_prefix(end == contents.npos ? contents.size() : end + 1);
        const size_t eq = line.find('=');
        if (eq == line.npos || line.front() == '#' || line.front() == ';' ||
            !read_ini_value(line.substr(eq + 1), value)) continue;
        const auto key = trim(line.substr(0, eq));
        if (key == "language" && (value == "zh" || value == "en")) settings.english = value == "en";
        if (key == "color" && (value == "dark" || value == "light")) settings.light_theme = value == "light";
        if (key == "no_fail") read_boolean(value, settings.no_fail);
        if (key == "autoplay") read_boolean(value, settings.autoplay);
        if (key == "show_only_levels") read_boolean(value, settings.show_only_levels);
        if (key == "logging") read_boolean(value, settings.logging);
        if (key == "difficulty") read_difficulty(value, settings);
        if (key == "last_level_dir") read_directory_setting(value, settings);
    }
}

static void read_legacy_settings(std::string_view contents, LoaderSettings& settings) {
    const size_t end = contents.find('\n');
    auto header = contents.substr(0, end);
    std::string_view fields[6]{};
    int count = 0;
    while (count < 6) {
        const auto sep = header.find('|');
        fields[count++] = header.substr(0, sep);
        if (sep == header.npos) break;
        header.remove_prefix(sep + 1);
    }
    settings.english = fields[0] == "en";
    settings.light_theme = fields[1] == "light";
    read_directory_setting(fields[2], settings);
    if (count > 3) read_boolean(trim(fields[3]), settings.no_fail);
    if (count > 4) read_difficulty(trim(fields[4]), settings);
    if (count > 5) read_boolean(trim(fields[5]), settings.show_only_levels);
    if (end != contents.npos && end + 1 < contents.size()) {
        read_directory_setting(contents.substr(end + 1), settings);
    }
}

// The temporary file is renamed over the INI before the legacy marker is removed.
static bool write_settings_locked(const LoaderSettings& settings) {
    mkdirs(get_data_dir());
    const auto path = settings_file();
    std::string temporary = path + ".tmp.XXXXXX";
    int fd = mkstemp(temporary.data());
    if (fd < 0) return false;
    FILE* file = fdopen(fd, "w");
    if (!file) {
        close(fd);
        unlink(temporary.c_str());
        return false;
    }
    const auto directory = quote_ini(settings.last_level_dir);
    const auto flag = [](bool value) { return value ? "true" : "false"; };
    bool written = fprintf(file,
        "language=\"%s\"\ncolor=\"%s\"\nno_fail=\"%s\"\nautoplay=\"%s\"\n"
        "difficulty=\"%d\"\nshow_only_levels=\"%s\"\nlogging=\"%s\"\nlast_level_dir=%s\n",
        settings.english ? "en" : "zh", settings.light_theme ? "light" : "dark",
        flag(settings.no_fail), flag(settings.autoplay), settings.difficulty,
        flag(settings.show_only_levels), flag(settings.logging), directory.c_str()) >= 0;
    if (fclose(file) != 0) written = false;
    if (!written || rename(temporary.c_str(), path.c_str()) != 0) {
        unlink(temporary.c_str());
        return false;
    }
    unlink(legacy_log_marker().c_str());
    return true;
}

// Load before the first startup log, so logging="false" takes effect at launch.
static void load_settings_locked() {
    if (g_settings_loaded) return;
    g_settings_loaded = true;
    const bool old_marker = access(legacy_log_marker().c_str(), F_OK) == 0;
    g_settings.logging = !old_marker;
    FILE* file = fopen(settings_file().c_str(), "r");
    if (!file) {
        if (errno == ENOENT) write_settings_locked(g_settings);
        return;
    }
    char buffer[2 * PATH_MAX + 1024];
    const size_t size = fread(buffer, 1, sizeof(buffer), file);
    const bool valid = feof(file) && !ferror(file);
    fclose(file);
    if (!valid) return;
    std::string_view contents(buffer, size);
    const bool legacy = contents.substr(0, 3) == "zh|" || contents.substr(0, 3) == "en|";
    if (legacy) read_legacy_settings(contents, g_settings);
    else read_key_value_settings(contents, g_settings);
    if (legacy || old_marker) write_settings_locked(g_settings);
}

static bool save_settings_locked(const LoaderSettings& settings) {
    if (!write_settings_locked(settings)) return false;
    if (g_settings.logging != settings.logging) {
        if (g_log_file) {
            fclose(g_log_file);
            g_log_file = nullptr;
        }
        g_log_tried = false;
    }
    g_settings = settings;
    return true;
}

LoaderSettings loader_read_settings() {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    load_settings_locked();
    return g_settings;
}

bool loader_save_settings(const LoaderSettings& settings) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    load_settings_locked();
    return save_settings_locked(settings);
}

bool log_enabled() {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    load_settings_locked();
    return g_settings.logging;
}

bool log_set_enabled(bool enabled) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    load_settings_locked();
    if (g_settings.logging == enabled) return true;
    auto settings = g_settings;
    settings.logging = enabled;
    return save_settings_locked(settings);
}

void log_line(int level, const char* fmt, ...) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    load_settings_locked();
    if (!g_settings.logging) return;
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
