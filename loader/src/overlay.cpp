#include "overlay.hpp"
#include "input.hpp"
#include "util.hpp"
#include "game.hpp"
#include "zipimport.hpp"

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "font_embedded.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <limits.h>

// ------------------------------------------------------------------ i18n
// Chinese is the default. English strings are provided (interface reserved).

enum Lang { LANG_ZH, LANG_EN };
static Lang g_lang = LANG_ZH;

#define S(zh, en) (g_lang == LANG_ZH ? (zh) : (en))

// ------------------------------------------------------------------ theme
// Two themes (dark default / light) sharing the same accent: the violet of
// the biuret reaction (双缩脲试剂 + 豆浆 → 紫色).

enum Theme { THEME_DARK, THEME_LIGHT };
static Theme g_theme = THEME_DARK;
static bool g_nofail_setting = false;   // 不败模式
static bool g_custom_autoplay = false;
static int  g_diff_setting = 1;         // 难度: 0=宽松 1=普通 2=严格

static const ImVec4 kViolet       = ImVec4(0.55f, 0.36f, 0.71f, 1.0f);
static const ImVec4 kVioletHover  = ImVec4(0.65f, 0.47f, 0.80f, 1.0f);
static const ImVec4 kVioletActive = ImVec4(0.45f, 0.29f, 0.60f, 1.0f);

// destructive-action red (delete button / confirm dialog)
static const ImVec4 kDel       = ImVec4(0.72f, 0.22f, 0.25f, 1.0f);
static const ImVec4 kDelHover  = ImVec4(0.82f, 0.30f, 0.32f, 1.0f);
static const ImVec4 kDelActive = ImVec4(0.62f, 0.18f, 0.22f, 1.0f);

static void apply_theme(float scale) {
    ImGuiStyle& st = ImGui::GetStyle();
    st = ImGuiStyle(); // reset defaults
    st.WindowRounding    = 10.0f * scale;
    st.ChildRounding     = 8.0f * scale;
    st.FrameRounding     = 7.0f * scale;
    st.PopupRounding     = 7.0f * scale;
    st.ScrollbarRounding = 8.0f * scale;
    st.GrabRounding      = 7.0f * scale;
    st.TabRounding       = 6.0f * scale;
    st.WindowBorderSize  = 1.0f;
    st.WindowBorderHoverPadding = 9.0f * scale;
    st.WindowTitleAlign  = ImVec2(0.5f, 0.5f);
    st.FramePadding      = ImVec2(10 * scale, 6 * scale);
    st.ItemSpacing       = ImVec2(8 * scale, 8 * scale);
    st.ItemInnerSpacing  = ImVec2(6 * scale, 4 * scale);
    st.WindowPadding     = ImVec2(14 * scale, 12 * scale);
    st.ScrollbarSize     = 14 * scale;

    ImVec4* c = st.Colors;
    if (g_theme == THEME_DARK) {
        // warm dark palette, biuret-violet tint throughout
        c[ImGuiCol_WindowBg]         = ImVec4(0.10f, 0.10f, 0.12f, 0.96f);
        c[ImGuiCol_ChildBg]          = ImVec4(0.07f, 0.07f, 0.09f, 1.00f);
        c[ImGuiCol_PopupBg]          = ImVec4(0.13f, 0.12f, 0.16f, 0.98f);
        c[ImGuiCol_Border]           = ImVec4(0.34f, 0.30f, 0.42f, 0.60f);
        c[ImGuiCol_Text]             = ImVec4(0.93f, 0.92f, 0.95f, 1.00f);
        c[ImGuiCol_TextDisabled]     = ImVec4(0.58f, 0.55f, 0.64f, 1.00f);
        c[ImGuiCol_TextSelectedBg]   = ImVec4(0.55f, 0.36f, 0.71f, 0.55f);

        c[ImGuiCol_FrameBg]          = ImVec4(0.18f, 0.16f, 0.22f, 1.00f);
        c[ImGuiCol_FrameBgHovered]   = ImVec4(0.24f, 0.21f, 0.28f, 1.00f);
        c[ImGuiCol_FrameBgActive]    = ImVec4(0.28f, 0.24f, 0.32f, 1.00f);

        c[ImGuiCol_TitleBg]          = ImVec4(0.16f, 0.14f, 0.20f, 1.00f);
        c[ImGuiCol_TitleBgActive]    = ImVec4(0.22f, 0.18f, 0.28f, 1.00f);
        c[ImGuiCol_TitleBgCollapsed] = ImVec4(0.16f, 0.14f, 0.20f, 1.00f);

        c[ImGuiCol_Header]           = ImVec4(0.24f, 0.20f, 0.30f, 1.00f);
        c[ImGuiCol_HeaderHovered]    = ImVec4(0.32f, 0.26f, 0.38f, 1.00f);
        c[ImGuiCol_HeaderActive]     = ImVec4(0.38f, 0.30f, 0.44f, 1.00f);

        c[ImGuiCol_Button]           = ImVec4(0.26f, 0.22f, 0.32f, 1.00f);
        c[ImGuiCol_ButtonHovered]    = ImVec4(0.34f, 0.28f, 0.40f, 1.00f);
        c[ImGuiCol_ButtonActive]     = ImVec4(0.40f, 0.32f, 0.46f, 1.00f);

        c[ImGuiCol_ScrollbarBg]      = ImVec4(0.10f, 0.10f, 0.12f, 1.00f);
        c[ImGuiCol_ScrollbarGrab]    = ImVec4(0.34f, 0.28f, 0.42f, 1.00f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.46f, 0.38f, 0.54f, 1.00f);
        c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.58f, 0.46f, 0.66f, 1.00f);

        c[ImGuiCol_Separator]        = ImVec4(0.36f, 0.30f, 0.44f, 0.80f);
        c[ImGuiCol_TableHeaderBg]    = ImVec4(0.18f, 0.15f, 0.22f, 1.00f);
        c[ImGuiCol_TableBorderStrong]= ImVec4(0.34f, 0.28f, 0.42f, 0.6f);
        c[ImGuiCol_TableBorderLight] = ImVec4(0.26f, 0.22f, 0.32f, 0.6f);
    } else {
        // light palette, biuret-violet accent
        c[ImGuiCol_WindowBg]         = ImVec4(0.94f, 0.93f, 0.95f, 0.97f);
        c[ImGuiCol_ChildBg]          = ImVec4(0.98f, 0.97f, 0.99f, 1.00f);
        c[ImGuiCol_PopupBg]          = ImVec4(0.95f, 0.94f, 0.96f, 0.99f);
        c[ImGuiCol_Border]           = ImVec4(0.55f, 0.50f, 0.65f, 0.60f);
        c[ImGuiCol_Text]             = ImVec4(0.18f, 0.16f, 0.25f, 1.00f);
        c[ImGuiCol_TextDisabled]     = ImVec4(0.45f, 0.43f, 0.52f, 1.00f);
        c[ImGuiCol_TextSelectedBg]   = ImVec4(0.55f, 0.36f, 0.71f, 0.45f);

        c[ImGuiCol_FrameBg]          = ImVec4(0.86f, 0.85f, 0.90f, 1.00f);
        c[ImGuiCol_FrameBgHovered]   = ImVec4(0.81f, 0.80f, 0.87f, 1.00f);
        c[ImGuiCol_FrameBgActive]    = ImVec4(0.78f, 0.76f, 0.85f, 1.00f);

        c[ImGuiCol_TitleBg]          = ImVec4(0.87f, 0.84f, 0.92f, 1.00f);
        c[ImGuiCol_TitleBgActive]    = ImVec4(0.80f, 0.76f, 0.88f, 1.00f);
        c[ImGuiCol_TitleBgCollapsed] = ImVec4(0.87f, 0.84f, 0.92f, 1.00f);

        c[ImGuiCol_Header]           = ImVec4(0.85f, 0.81f, 0.90f, 1.00f);
        c[ImGuiCol_HeaderHovered]    = ImVec4(0.80f, 0.75f, 0.87f, 1.00f);
        c[ImGuiCol_HeaderActive]     = ImVec4(0.76f, 0.70f, 0.84f, 1.00f);

        c[ImGuiCol_Button]           = ImVec4(0.83f, 0.81f, 0.88f, 1.00f);
        c[ImGuiCol_ButtonHovered]    = ImVec4(0.88f, 0.85f, 0.93f, 1.00f);
        c[ImGuiCol_ButtonActive]     = ImVec4(0.76f, 0.73f, 0.84f, 1.00f);

        c[ImGuiCol_ScrollbarBg]      = ImVec4(0.93f, 0.92f, 0.95f, 1.00f);
        c[ImGuiCol_ScrollbarGrab]    = ImVec4(0.68f, 0.66f, 0.75f, 1.00f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.60f, 0.56f, 0.68f, 1.00f);
        c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.50f, 0.46f, 0.60f, 1.00f);

        c[ImGuiCol_Separator]        = ImVec4(0.62f, 0.58f, 0.70f, 0.80f);
        c[ImGuiCol_TableHeaderBg]    = ImVec4(0.84f, 0.81f, 0.90f, 1.00f);
        c[ImGuiCol_TableBorderStrong]= ImVec4(0.60f, 0.56f, 0.70f, 0.6f);
        c[ImGuiCol_TableBorderLight] = ImVec4(0.72f, 0.69f, 0.80f, 0.6f);
    }

    // shared accent (biuret violet)
    c[ImGuiCol_CheckMark]            = kViolet;
    c[ImGuiCol_SliderGrab]           = kViolet;
    c[ImGuiCol_SliderGrabActive]     = kVioletHover;
    c[ImGuiCol_SeparatorHovered]     = kViolet;
    c[ImGuiCol_SeparatorActive]      = kViolet;
    c[ImGuiCol_TableRowBg]           = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c[ImGuiCol_TableRowBgAlt]        = ImVec4(1.0f, 1.0f, 1.0f, 0.03f);
}

// ------------------------------------------------------------------ fonts

static const char* kSystemFonts[] = {
    "/system/fonts/NotoSansCJK-Regular.ttc",
    "/system/fonts/NotoSansSC-Regular.otf",
    "/system/fonts/NotoSansCJKsc-Regular.otf",
    "/system/fonts/MiSans-Regular.ttf",
    "/system/fonts/MiSans-Demibold.ttf",
    "/system/fonts/DroidSansFallback.ttf",
    "/system/fonts/DroidSansFallbackFull.ttf",
    "/system/fonts/OPPOSans-Regular.ttf",
    "/system/fonts/OPPOSansOS2-Regular.ttf",
    "/system/fonts/HarmonyOS_Sans_SC_Regular.ttf",
    "/system/fonts/Roboto-Regular.ttf",
};

static bool file_exists(const char* p) {
    struct stat st;
    return stat(p, &st) == 0;
}

// glyph ranges: ASCII + latin + CJK punctuation/radicals + CJK unified + fullwidth
static const ImWchar kRanges[] = {
    0x0020, 0x00FF,
    0x2000, 0x206F,
    0x2190, 0x21FF,
    0x2500, 0x26FF,
    0x3000, 0x30FF,
    0x3400, 0x4DBF,
    0x4E00, 0x9FFF,
    0xFF00, 0xFFEF,
    0,
};

// Validate that a font file is stb_truetype-compatible (TrueType outlines).
// Some OEM devices ship NotoSansCJK as CFF/OTTO fonts which stb cannot parse
// and ImGui's font loader asserts -> crash. Only accept 0x00010000 (TTF) or
// ttcf collections whose first font is TrueType.
static bool font_file_supported(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    unsigned char hdr[12];
    size_t n = fread(hdr, 1, 12, f);
    fclose(f);
    if (n < 12) return false;
    uint32_t tag = ((uint32_t)hdr[0] << 24) | ((uint32_t)hdr[1] << 16) |
                   ((uint32_t)hdr[2] << 8) | (uint32_t)hdr[3];
    if (tag == 0x00010000) return true; // plain TTF
    if (tag != 0x74746366 /*'ttcf'*/) return false;
    uint32_t off = ((uint32_t)hdr[12] << 24) | ((uint32_t)hdr[13] << 16) |
                   ((uint32_t)hdr[14] << 8) | (uint32_t)hdr[15];
    f = fopen(path, "rb");
    if (!f) return false;
    if (fseek(f, (long)off, SEEK_SET) != 0) { fclose(f); return false; }
    unsigned char h2[4];
    n = fread(h2, 1, 4, f);
    fclose(f);
    if (n < 4) return false;
    uint32_t t2 = ((uint32_t)h2[0] << 24) | ((uint32_t)h2[1] << 16) |
                  ((uint32_t)h2[2] << 8) | (uint32_t)h2[3];
    return t2 == 0x00010000;
}

#include <dirent.h>

// Try to load a system CJK fallback: first the known paths, then scan the
// common font directories for candidates (some OEMs put their CJK font at
// non-standard paths, which left dynamic strings like file names as "?").
static bool try_load_system_font(float px, const ImFontConfig& base) {
    ImGuiIO& io = ImGui::GetIO();
    // 1) known paths
    for (const char* p : kSystemFonts) {
        if (file_exists(p) && font_file_supported(p)) {
            ImFontConfig cfg2 = base;
            cfg2.MergeMode = true;
            cfg2.FontDataOwnedByAtlas = false;
            io.Fonts->AddFontFromFileTTF(p, px, &cfg2, kRanges);
            LOGI("overlay: using system font %s", p);
            return true;
        }
    }
    // 2) scan font dirs for CJK-ish candidates
    static const char* kDirs[] = {
        "/system/fonts", "/system/fonts/vendor", "/product/fonts",
        "/my_product/fonts", "/my_stock/fonts", "/system/fonts/zh",
    };
    static const char* kKws[] = {
        "cjk", "CJK", "NotoSans", "MiSans", "OPPO", "Harmony", "SourceHan",
        "DroidSansFallback", "Vivo", "HONOR", "OnePlus", "Meizu",
    };
    for (const char* dir : kDirs) {
        DIR* d = opendir(dir);
        if (!d) continue;
        struct dirent* e;
        while ((e = readdir(d)) != nullptr) {
            const char* name = e->d_name;
            size_t n = strlen(name);
            if (n < 5) continue;
            const char* ext = name + n - 4;
            if (strcmp(ext, ".ttf") != 0 && strcmp(ext, ".ttc") != 0 &&
                strcmp(ext, ".TTF") != 0 && strcmp(ext, ".TTC") != 0) continue;
            bool match = false;
            for (const char* kw : kKws)
                if (strstr(name, kw)) { match = true; break; }
            if (!match) continue;
            char full[600];
            snprintf(full, sizeof(full), "%s/%s", dir, name);
            if (!font_file_supported(full)) continue;
            ImFontConfig cfg2 = base;
            cfg2.MergeMode = true;
            cfg2.FontDataOwnedByAtlas = false;
            io.Fonts->AddFontFromFileTTF(full, px, &cfg2, kRanges);
            LOGI("overlay: using scanned font %s", full);
            closedir(d);
            return true;
        }
        closedir(d);
    }
    LOGE("overlay: no usable system CJK font found (dynamic text may show '?')");
    return false;
}

static void load_fonts(float px) {
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.OversampleH = 2; cfg.OversampleV = 1;
    // primary: embedded subset (guaranteed to render all UI text)
    io.Fonts->AddFontFromMemoryTTF((void*)g_font_subset_ttf, (int)g_font_subset_ttf_len,
                                   px, &cfg, kRanges);
    // fallback: system CJK font for dynamic text (file names etc.)
    try_load_system_font(px, cfg);
}

// ------------------------------------------------------------------ state

static bool  g_inited = false;
static bool  g_open = false;
static float g_scale = 1.0f;

static std::string g_cwd;
static std::string g_last_level_dir;
static constexpr char kSharedStorage[] = "/storage/emulated/0/";
static char g_default_dir[512] = "";

// Runtime-resolved default dir (game data dir root, derived from
// /proc/self/cmdline) - no hard-coded package name.
static void init_default_dir() {
    if (g_default_dir[0]) return;
    char base[512];
    snprintf(base, sizeof(base), "%s", get_data_dir()); // .../Android/data/<pkg>/files
    size_t n = strlen(base);
    if (n > 6 && strcmp(base + n - 6, "/files") == 0) base[n - 6] = 0;
    snprintf(g_default_dir, sizeof(g_default_dir), "%s/", base);
}

struct FsEntry {
    std::string name;
    bool is_dir = false;
    bool is_level = false;
    bool is_zip = false;
};
static std::vector<FsEntry> g_entries;
static constexpr int kNoSelection = -1;
static constexpr int kParentEntry = -2;
static int g_selected = kNoSelection;
static bool g_reset_list_scroll = true;
static bool g_show_only_levels = true;

// delete confirmation state
static std::string g_del_path;   // full path awaiting confirmation
static bool g_del_is_dir = false;

static int g_status_kind = 0;   // 0 none, 1 info, 2 warn, 3 ok
static char g_status[256] = "";

static void set_status(int kind, const char* zh, const char* en) {
    g_status_kind = kind;
    snprintf(g_status, sizeof(g_status), "%s", S(zh, en));
}

// -------------------------------------------------------------- settings

static void settings_path(char* out, size_t n) {
    init_default_dir();
    snprintf(out, n, "%sfiles/adofai_loader.ini", g_default_dir);
}

static void load_settings() {
    char p[1024];
    settings_path(p, sizeof(p));
    FILE* f = fopen(p, "r");
    if (!f) return;
    char line[PATH_MAX + 128];
    if (fgets(line, sizeof(line), f)) {
        char* nl = strchr(line, '\n'); if (nl) *nl = 0;
        // Legacy settings had the last browsed directory in field 3.
        // New writes put the last played directory after the header. This
        // preserves the path verbatim, including pipes and newlines.
        char* fields[8];
        int nf = 0;
        char* tok = line;
        while (tok && nf < 8) {
            fields[nf++] = tok;
            char* nxt = strchr(tok, '|');
            if (nxt) { *nxt = 0; tok = nxt + 1; }
            else tok = nullptr;
        }
        g_lang = (nf > 0 && strncmp(fields[0], "en", 2) == 0) ? LANG_EN : LANG_ZH;
        g_theme = (nf > 1 && strncmp(fields[1], "light", 5) == 0) ? THEME_LIGHT : THEME_DARK;
        if (nf > 2 && fields[2][0] == '/') g_last_level_dir = fields[2];
        if (nf > 3) g_nofail_setting = (fields[3][0] == '1');
        if (nf > 4) g_diff_setting = atoi(fields[4]);
        if (nf > 5) g_show_only_levels = (fields[5][0] == '1');
        if (g_diff_setting < 0 || g_diff_setting > 2) g_diff_setting = 1;
        char last_dir[PATH_MAX];
        size_t bytes = fread(last_dir, 1, sizeof(last_dir), f);
        if (bytes > 0 && bytes < sizeof(last_dir) && feof(f) && last_dir[0] == '/' &&
            !memchr(last_dir, '\0', bytes)) {
            g_last_level_dir.assign(last_dir, bytes);
        }
    }
    fclose(f);
    // 不败模式每次启动默认关闭（设置仅记忆但不自动应用）
    g_nofail_setting = false;
    game_set_no_fail(false);
    game_set_difficulty(g_diff_setting);
}

static void save_settings() {
    char p[1024];
    settings_path(p, sizeof(p));
    char dir[1024];
    snprintf(dir, sizeof(dir), "%s", p);
    char* slash = strrchr(dir, '/');
    if (slash) { *slash = 0; mkdir(dir, 0777); }
    std::string tmp = std::string(p) + ".tmp";
    FILE* f = fopen(tmp.c_str(), "w");
    if (!f) return;
    bool written = fprintf(f, "%s|%s||%d|%d|%d\n",
                          g_lang == LANG_EN ? "en" : "zh",
                          g_theme == THEME_LIGHT ? "light" : "dark",
                          g_nofail_setting ? 1 : 0, g_diff_setting,
                          g_show_only_levels ? 1 : 0) >= 0 &&
                   fwrite(g_last_level_dir.data(), 1, g_last_level_dir.size(), f) ==
                       g_last_level_dir.size();
    if (fclose(f) != 0) written = false;
    if (!written || rename(tmp.c_str(), p) != 0) unlink(tmp.c_str());
}

// -------------------------------------------------------------- fs browse

static bool ends_with(const char* s, const char* suf) {
    size_t ls = strlen(s), lf = strlen(suf);
    if (lf > ls) return false;
    for (size_t i = 0; i < lf; i++) {
        char a = s[ls - lf + i], b = suf[i];
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return false;
    }
    return true;
}

static std::string directory_path(const std::string& path) {
    if (path.empty() || path.front() != '/') return {};
    char resolved[PATH_MAX];
    std::string result = realpath(path.c_str(), resolved) ? resolved : path;
    if (result.back() != '/') result += '/';
    return result;
}

static std::string parent_directory(const std::string& path) {
    if (path.size() <= 1) return "/";
    return path.substr(0, path.rfind('/', path.size() - 2) + 1);
}

static bool read_directory(const std::string& path, std::vector<FsEntry>& entries) {
    DIR* d = opendir(path.c_str());
    if (!d) return false;
    int read_error = 0;
    while (true) {
        errno = 0;
        const dirent* de = readdir(d);
        if (!de) {
            read_error = errno;
            break;
        }
        if (de->d_name[0] == '.') continue;
        struct stat st;
        if (fstatat(dirfd(d), de->d_name, &st, 0) != 0) continue;
        FsEntry entry;
        entry.name = de->d_name;
        entry.is_dir = S_ISDIR(st.st_mode);
        entry.is_level = !entry.is_dir &&
            (ends_with(de->d_name, ".adofai") || ends_with(de->d_name, ".adofi"));
        entry.is_zip = !entry.is_dir && ends_with(de->d_name, ".zip");
        if (!entry.is_dir && !entry.is_level && !entry.is_zip && g_show_only_levels) continue;
        entries.push_back(std::move(entry));
    }
    closedir(d);
    if (read_error) return false;
    std::sort(entries.begin(), entries.end(), [](const FsEntry& a, const FsEntry& b) {
        if (a.is_dir != b.is_dir) return a.is_dir;
        return a.name < b.name;
    });
    return true;
}

static bool open_directory(std::string path, bool needs_visible_subdirectory = false) {
    std::vector<FsEntry> entries;
    if (path.empty() || !read_directory(path, entries)) return false;
    if (needs_visible_subdirectory &&
        std::none_of(entries.begin(), entries.end(), [](const FsEntry& entry) { return entry.is_dir; }))
        return false;
    if (g_cwd != path) g_reset_list_scroll = true;
    g_cwd = std::move(path);
    g_entries = std::move(entries);
    g_selected = kNoSelection;
    set_status(0, "", "");
    return true;
}

static void set_cwd(const std::string& path) {
    if (!open_directory(directory_path(path))) {
        set_status(2, "无法访问目录", "Cannot access directory");
    }
}

static void scan_dir() {
    set_cwd(g_cwd);
}

static bool can_go_up() {
    return !g_cwd.empty() && g_cwd != "/" && g_cwd != kSharedStorage;
}

static void go_up() {
    if (!can_go_up()) return;
    // Android can return a permission error or an empty listing for a
    // restricted parent, even when the app can read its own subdirectory.
    std::string path = parent_directory(g_cwd);
    while (true) {
        if (open_directory(path, true)) return;
        if (path == "/" || path == kSharedStorage) break;
        path = parent_directory(path);
    }
    set_status(2, "无法访问上级目录", "Cannot access parent directory");
}

static void restore_browser_directory() {
    if ((!g_last_level_dir.empty() && open_directory(directory_path(g_last_level_dir))) ||
        open_directory(directory_path(g_default_dir)) ||
        open_directory(kSharedStorage) || open_directory("/")) {
        g_reset_list_scroll = true;
    } else {
        set_status(2, "无法访问文件目录", "Cannot access storage");
    }
}

// Level picked in the archive's level list, waiting for the confirmation step
// (-1 = list is showing).
static int g_zip_chosen = -1;
static std::string g_zip_source_dir;

// Set when a zip import was started from this overlay session: a single level
// found inside is then loaded without asking. Cleared as soon as the overlay
// closes, so a late-finishing import never changes the level behind the
// player's back (it shows the picker instead).
static bool g_zip_auto_load = false;
// set while a cancel request is in flight (the worker owns the state until it
// notices and cleans up)
static bool g_zip_cancelling = false;

// Load request waiting for the user's confirmation (tapping a level or an
// archive used to start loading immediately - one mis-tap and the current
// level was gone).
static std::string g_pending_path;   // absolute path of the level / archive
static std::string g_pending_name;   // what to show in the dialog
static bool        g_pending_is_zip = false;

// Fix the width before opening a modal so wrapped text has a layout width.
static float dialog_width() {
    const float screen_width = ImGui::GetIO().DisplaySize.x;
    return std::clamp(ImGui::GetWindowWidth() * 0.90f,
                      std::min(300.0f * g_scale, screen_width * 0.76f), screen_width * 0.88f);
}

// Title (and therefore popup ID) of the "really load this level?" dialog.
// Shared by every entry point that can start a load - the file browser and the
// level picker of an imported archive.
static const char* load_confirm_title() { return S("确认加载关卡", "Confirm load"); }

// Hands a level file to the game main thread and closes the overlay so the
// player can play. Shared by the file browser and the zip importer.
static void start_level_load(const std::string& path, const std::string& source_dir) {
    if (path.empty()) return;
    LOGI("overlay: load '%s'", path.c_str());
    set_status(3, "已发送加载指令，正在进入关卡…", "Load issued, entering level...");
    input_queue_load_level(path.c_str());
    g_last_level_dir = source_dir;
    // close overlay so the player can play
    g_open = false;
    input_set_ui_open(false);
    input_queue_resume_overlay_pause();
    save_settings();
}

// Scratch root for imported archives: <game data dir>/files/zipcache/import
// (always writable by the game process, unlike /sdcard on scoped storage).
static std::string zip_work_root() {
    init_default_dir();
    std::string root = g_default_dir;
    root += "files/zipcache/import";
    return root;
}

static void start_zip_import(const std::string& zip_path) {
    if (!zip_import_begin(zip_path.c_str(), zip_work_root().c_str())) {
        set_status(2, "无法开始解压（可能已有任务在进行）", "Cannot start extraction (import already running)");
        return;
    }
    g_zip_source_dir = parent_directory(zip_path);
    g_zip_auto_load = true;
    g_zip_chosen = -1;
    set_status(1, "正在解压压缩包…", "Extracting archive...");
}

static void activate_entry(int i) {
    if (i == kParentEntry) {
        go_up();
        return;
    }
    if (i < 0 || i >= (int)g_entries.size()) return;
    const FsEntry& entry = g_entries[i];
    if (entry.is_dir) {
        set_cwd(g_cwd + entry.name + "/");
    } else if (entry.is_level || entry.is_zip) {
        g_pending_path = g_cwd + entry.name;
        g_pending_name = entry.name;
        g_pending_is_zip = entry.is_zip;
    }
}

// -------------------------------------------------------------- delete

// Recursively delete a file or directory (symlinks are unlinked, never
// followed). Returns true when everything was removed.
static bool delete_path_recursive(const char* path) {
    struct stat st;
    if (lstat(path, &st) != 0) return false;
    if (S_ISDIR(st.st_mode)) {
        DIR* d = opendir(path);
        if (!d) return false;
        struct dirent* de;
        bool ok = true;
        while ((de = readdir(d)) != nullptr) {
            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
            std::string child = path;
            if (!child.empty() && child.back() != '/') child += '/';
            child += de->d_name;
            if (!delete_path_recursive(child.c_str())) ok = false;
        }
        closedir(d);
        if (rmdir(path) != 0) ok = false;
        return ok;
    }
    return unlink(path) == 0;
}

static void request_delete(int i) {
    if (i < 0 || i >= (int)g_entries.size()) return;
    g_del_path = g_cwd + g_entries[i].name;
    g_del_is_dir = g_entries[i].is_dir;
    ImGui::OpenPopup(S("删除确认", "Confirm delete"));
}

// Modal confirmation dialog for the pending delete (drawn after the list).
static void draw_delete_confirm() {
    bool open = true;
    const float dlg_w = dialog_width();
    ImGui::SetNextWindowSizeConstraints(ImVec2(dlg_w, 0.0f), ImVec2(dlg_w, 100000.0f));
    if (!ImGui::BeginPopupModal(S("删除确认", "Confirm delete"), &open,
                                ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::TextWrapped("%s", S("确定要删除以下内容吗？此操作无法撤销。",
                               "Delete the following? This cannot be undone."));
    ImGui::Spacing();
    ImGui::TextWrapped("%s", g_del_path.c_str());
    if (g_del_is_dir) {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.45f, 0.35f, 1.0f));
        ImGui::TextWrapped("%s", S("这是一个目录，里面的全部文件都会被删除！",
                                  "This is a directory: everything inside it will be deleted!"));
        ImGui::PopStyleColor();
    }
    ImGui::Spacing();
    float w = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2.0f;
    if (ImGui::Button(S("取消", "Cancel"), ImVec2(w, 0))) {
        ImGui::CloseCurrentPopup();
        g_del_path.clear();
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, kDel);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kDelHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kDelActive);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    if (ImGui::Button(S("确认删除", "Delete"), ImVec2(w, 0))) {
        bool ok = !g_del_path.empty() && delete_path_recursive(g_del_path.c_str());
        ImGui::CloseCurrentPopup();
        g_del_path.clear();
        scan_dir(); // refresh listing (resets selection); then report result
        if (ok) set_status(3, "已删除所选内容", "Selected item deleted");
        else set_status(2, "删除失败（可能没有权限）", "Delete failed (no permission?)");
    }
    ImGui::PopStyleColor(4);
    ImGui::EndPopup();
}

// Both loose levels and archives require confirmation after a double-tap.
static void draw_load_confirm() {
    const char* title = load_confirm_title();
    if (g_pending_path.empty()) return;
    // Open from this (main window) context: a popup opened inside the level
    // picker would hash its ID against that window and never match here.
    if (!ImGui::IsPopupOpen(title)) ImGui::OpenPopup(title);

    const float dlg_w = dialog_width();
    ImGui::SetNextWindowSizeConstraints(ImVec2(dlg_w, 0.0f), ImVec2(dlg_w, 100000.0f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

    bool        go = false;
    std::string path;
    bool        is_zip = false;

    ImGui::TextWrapped("%s", g_pending_is_zip
        ? S("确定要解压并加载这个谱面包吗？", "Extract this level pack and play it?")
        : S("确定要加载这个关卡吗？", "Load this level?"));
    ImGui::Spacing();
    ImGui::TextWrapped("%s%s", g_pending_is_zip ? S("[压缩包] ", "[ZIP] ") : "",
                       g_pending_name.c_str());
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
    ImGui::TextWrapped("%s", g_pending_path.c_str());
    ImGui::PopStyleColor();
    if (g_pending_is_zip) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", S("压缩包会被解压到游戏数据目录，里面有多个谱面时会再让你选",
                                   "It is extracted into the game data dir; you pick a level if there are several"));
    }
    ImGui::Spacing();

    const float bw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2.0f;
    if (ImGui::Button(S("取消", "Cancel"), ImVec2(bw, 0))) {
        g_pending_path.clear();
        g_pending_name.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, kViolet);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kVioletHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kVioletActive);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    if (ImGui::Button(S("▶ 加载", "> Load"), ImVec2(bw, 0))) {
        path = g_pending_path;
        is_zip = g_pending_is_zip;
        g_pending_path.clear();
        g_pending_name.clear();
        // drop a level picker that is still open behind this dialog
        zip_import_reset();
        go = true;
        ImGui::CloseCurrentPopup();
    }
    ImGui::PopStyleColor(4);
    ImGui::EndPopup();

    // start after EndPopup() so the overlay can close safely
    if (go && !path.empty()) {
        if (is_zip) start_zip_import(path);
        else start_level_load(path, parent_directory(path));
    }
}

// -------------------------------------------------------------- input map

static int  g_primary_finger = -1;
static bool g_mouse_source_set = false;
static bool g_cancelled_touch = false;

static void feed_im_touches() {
    TouchEvent ts[16];
    int n = input_pop_touches(ts, 16);
    ImGuiIO& io = ImGui::GetIO();
    float h = io.DisplaySize.y;
    if (n < 0 || (!g_open && g_primary_finger < 0)) return;
    if (n > 0 && !g_mouse_source_set) {
        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
        g_mouse_source_set = true;
    }
    bool seen_primary = false;
    for (int i = 0; i < n; i++) {
        const TouchEvent& touch = ts[i];
        // Unity touch is bottom-left origin, ImGui is top-left origin.
        if (g_primary_finger < 0 && touch.phase == 0) {
            g_primary_finger = touch.finger;
            g_cancelled_touch = false;
            io.AddMousePosEvent(touch.x, h - touch.y);
            io.AddMouseButtonEvent(0, true);
        }
        if (touch.finger != g_primary_finger) continue;
        seen_primary = true;
        io.AddMousePosEvent(touch.x, h - touch.y);
        if (touch.phase >= 3) {
            g_cancelled_touch = touch.phase == 4;
            io.AddMouseButtonEvent(0, false);
            g_primary_finger = -1;
        }
    }
    if (g_primary_finger >= 0 && !seen_primary) {
        // The release may be missed if the game polls more often than the overlay.
        g_cancelled_touch = true;
        io.AddMouseButtonEvent(0, false);
        g_primary_finger = -1;
    }
}

// -------------------------------------------------------------- settings page

static int g_page = 0; // 0 = file browser, 1 = game, 2 = settings

// Phone-settings-style toggle switch (sliding pill), theme-aware.
// Returns true when the value changed.
static bool ToggleSwitch(const char* label, bool* v, bool allow_click = true) {
    const float W = 40.0f * g_scale;
    const float H = 22.0f * g_scale;
    const float row_h = 34.0f * g_scale;
    ImVec2 p = ImGui::GetCursorScreenPos();
    // align the label with the switch's vertical center
    bool clicked = ImGui::InvisibleButton(label, ImVec2(-1, row_h)) && allow_click;
    bool hovered = ImGui::IsItemHovered();
    p.y += (row_h - H) * 0.5f;
    if (clicked) *v = !*v;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool on = *v;
    float r = H * 0.5f;
    // track: biuret violet when on; neutral grey when off (theme aware)
    ImU32 track;
    if (on) {
        track = IM_COL32(140, 92, 181, 255);
        if (hovered) track = IM_COL32(158, 110, 196, 255);
    } else {
        track = (g_theme == THEME_DARK) ? IM_COL32(90, 88, 98, 220)
                                        : IM_COL32(196, 194, 206, 255);
        if (hovered) track = (g_theme == THEME_DARK) ? IM_COL32(106, 104, 114, 230)
                                                     : IM_COL32(186, 184, 198, 255);
    }
    dl->AddRectFilled(p, ImVec2(p.x + W, p.y + H), track, r);

    // knob
    float kr = r - 3.0f * g_scale;
    float kx = on ? (p.x + W - kr - 3.0f * g_scale) : (p.x + kr + 3.0f * g_scale);
    dl->AddCircleFilled(ImVec2(kx, p.y + r), kr, IM_COL32(255, 255, 255, 255));

    // label vertically centered on the switch
    ImVec2 ts = ImGui::CalcTextSize(label);
    float ly = p.y + (H - ts.y) * 0.5f;
    dl->AddText(ImVec2(p.x + W + 10.0f * g_scale, ly), ImGui::GetColorU32(ImGuiCol_Text), label);
    return clicked;
}

static void draw_game_page() {
    ImGui::Text("%s", S("游戏选项 / Game options", "Game options"));
    ImGui::Spacing();
    if (ToggleSwitch(S("不败模式 (No Fail)", "No Fail"), &g_nofail_setting)) {
        game_set_no_fail(g_nofail_setting);
        save_settings();
    }
    if (ToggleSwitch(S("自制谱面自动播放", "Custom level autoplay"), &g_custom_autoplay)) {
        game_set_custom_autoplay(g_custom_autoplay);
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    const char* title = S("确认返回主界面", "Confirm return to main menu");
    if (ImGui::Button(S("返回主界面", "Back to main menu"), ImVec2(-1, 0))) {
        ImGui::OpenPopup(title);
    }

    const float dlg_w = dialog_width();
    ImGui::SetNextWindowSizeConstraints(ImVec2(dlg_w, 0.0f), ImVec2(dlg_w, 100000.0f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

    ImGui::TextWrapped("%s", S("确定返回主界面？当前关卡将退出。",
                               "Return to the main menu and leave the current level?"));
    ImGui::Spacing();
    const float bw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2.0f;
    if (ImGui::Button(S("取消", "Cancel"), ImVec2(bw, 0)) && !g_cancelled_touch) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, kViolet);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kVioletHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kVioletActive);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    const bool confirmed = ImGui::Button(S("确认返回", "Return"), ImVec2(bw, 0)) &&
                           !g_cancelled_touch;
    ImGui::PopStyleColor(4);
    if (confirmed) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();

    if (confirmed) {
        g_open = false;
        input_set_ui_open(false);
        game_queue_quit_to_mobile_menu();
    }
}

struct ListTouch {
    bool down = false;
    bool dragged = false;
    ImVec2 origin;
    float last_y = 0.0f;

    void update() {
        if (ImGui::IsMouseClicked(0)) {
            down = ImGui::IsWindowHovered() && !ImGui::IsAnyItemActive();
            dragged = false;
            origin = ImGui::GetIO().MousePos;
            last_y = origin.y;
        }
        if (!down) return;

        const ImVec2 pos = ImGui::GetIO().MousePos;
        const float dx = pos.x - origin.x, dy = pos.y - origin.y;
        const float threshold = 7.0f * g_scale;
        if (dx * dx + dy * dy > threshold * threshold) dragged = true;
        if (dragged) ImGui::SetScrollY(ImGui::GetScrollY() + last_y - pos.y);
        last_y = pos.y;
        if (ImGui::IsMouseReleased(0)) down = false;
    }
};

static void draw_settings_controls(bool allow_tap) {
    ImGui::Text("%s", S("语言 / Language", "Language"));
    ImGui::Spacing();
    if (ImGui::Selectable(S("中文", "Chinese"), g_lang == LANG_ZH) && allow_tap) {
        g_lang = LANG_ZH;
        save_settings();
    }
    if (ImGui::Selectable("English", g_lang == LANG_EN) && allow_tap) {
        g_lang = LANG_EN;
        save_settings();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text("%s", S("主题 / Theme", "Theme"));
    ImGui::Spacing();
    if (ImGui::Selectable(S("暗色主题", "Dark theme"), g_theme == THEME_DARK) && allow_tap) {
        g_theme = THEME_DARK;
        apply_theme(g_scale);
        save_settings();
    }
    if (ImGui::Selectable(S("亮色主题", "Light theme"), g_theme == THEME_LIGHT) && allow_tap) {
        g_theme = THEME_LIGHT;
        apply_theme(g_scale);
        save_settings();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text("%s", S("文件选择器 / Browser", "Browser"));
    ImGui::Spacing();
    if (ToggleSwitch(S("仅显示关卡文件", "Only level files"), &g_show_only_levels, allow_tap)) {
        scan_dir();
        save_settings();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    static bool log_setting_failed = false;
    bool logging = log_enabled();
    if (ToggleSwitch(S("启用日志", "Enable logging"), &logging, allow_tap)) {
        log_setting_failed = !log_set_enabled(logging);
    }
    if (log_setting_failed) {
        ImGui::TextWrapped("%s", S("无法保存日志设置", "Could not save the logging setting"));
    }
    if (ImGui::Button(S("清理日志", "Clear log"), ImVec2(-1, 0)) && allow_tap) {
        log_clear();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::TextDisabled("%s v1.1.10.1", S("冰与火之舞 移动版铺面加载器", "ADoFAI Mobile Level Loader"));
    ImGui::TextDisabled("%s", S("设置保存在游戏数据目录 files/adofai_loader.ini",
                               "Settings are saved in the game data dir: files/adofai_loader.ini"));
}

static void draw_settings_page() {
    static ListTouch touch;
    if (ImGui::BeginChild("##settings-scroll", ImVec2(0, 0))) {
        touch.update();
        draw_settings_controls(!touch.dragged && !g_cancelled_touch);
    }
    ImGui::EndChild();
}

// -------------------------------------------------------------- zip import

static const char* zip_error_text(int code) {
    switch (code) {
        case ZIPERR_OPEN:     return S("无法打开压缩包（不是有效的 zip 或文件已损坏）",
                                       "Cannot open the archive (invalid or corrupted zip)");
        case ZIPERR_EXTRACT:  return S("解压失败：压缩包内的数据已损坏",
                                       "Extraction failed: corrupted data inside the archive");
        case ZIPERR_DISK:     return S("无法写入解压目录（空间不足或无权限）",
                                       "Cannot write the extraction directory (no space / permission)");
        case ZIPERR_NO_LEVEL: return S("压缩包内没有 .adofai 谱面文件",
                                       "No .adofai level found in this archive");
        case ZIPERR_TOO_BIG:  return S("压缩包解压后体积超出安全上限（4 GB）",
                                       "The archive expands beyond the 4 GB safety limit");
        default:              return S("导入失败", "Import failed");
    }
}

// Progress / result dialog for the running zip import. Also auto-loads the
// level when a pack contains exactly one .adofai and the user started the
// import from this session (g_zip_auto_load).
static void draw_zip_import() {
    int st = zip_import_state();
    if (st != ZIPIMP_WORKING) g_zip_cancelling = false;
    if (st != ZIPIMP_READY) g_zip_chosen = -1;
    if (st == ZIPIMP_IDLE) return;

    std::vector<std::string> abs_paths, rel_names;
    if (st == ZIPIMP_READY) zip_import_levels(&abs_paths, &rel_names);

    const char* title = S("导入压缩包", "Import archive");

    // Single level, started here: no question needed.
    if (st == ZIPIMP_READY && g_zip_auto_load && abs_paths.size() == 1) {
        LOGI("zip: single level '%s'", rel_names[0].c_str());
        std::string path = abs_paths[0];
        g_zip_auto_load = false;
        zip_import_reset();
        // no BeginPopupModal() this frame -> ImGui closes the dialog itself
        start_level_load(path, g_zip_source_dir);
        return;
    }

    if (!ImGui::IsPopupOpen(title)) ImGui::OpenPopup(title);

    const float dlg_w = dialog_width();
    ImGui::SetNextWindowSizeConstraints(ImVec2(dlg_w, 0.0f), ImVec2(dlg_w, 100000.0f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

    bool        close_popup = false;
    std::string pending_path;

    if (st == ZIPIMP_WORKING) {
        int done = 0, total = 0;
        std::string current;
        zip_import_progress(&done, &total, &current);

        ImGui::Text("%s", S("正在解压谱面包…", "Extracting level pack..."));
        ImGui::Spacing();
        char overlay_text[64];
        if (total > 0) snprintf(overlay_text, sizeof(overlay_text), "%d / %d", done, total);
        else overlay_text[0] = 0;
        const float frac = (total > 0) ? (float)done / (float)total : 0.0f;
        ImGui::ProgressBar(frac, ImVec2(-1, 0), overlay_text);
        if (!current.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
            ImGui::TextWrapped("%s", current.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::Spacing();
        if (g_zip_cancelling) {
            ImGui::TextDisabled("%s", S("正在取消…", "Cancelling..."));
        } else if (ImGui::Button(S("取消", "Cancel"), ImVec2(-1, 0))) {
            g_zip_cancelling = true;
            g_zip_auto_load = false;
            zip_import_cancel();
        }
    } else if (st == ZIPIMP_READY) {
        if (g_zip_chosen >= (int)abs_paths.size()) g_zip_chosen = -1;

        if (g_zip_chosen < 0) {
            // ---- step 1: pick a level -------------------------------------
            if (rel_names.size() > 1) {
                ImGui::TextWrapped("%s", S("压缩包内有多个谱面，请选择要打开的一个：",
                                           "This archive contains more than one level - pick one to open:"));
            } else {
                ImGui::TextWrapped("%s", S("压缩包内找到 1 个谱面：",
                                           "One level found in this archive:"));
            }
            ImGui::Spacing();
            const float list_h = ImGui::GetTextLineHeightWithSpacing() * 7.0f;
            int chosen = -1;
            if (ImGui::BeginChild("##ziplevels", ImVec2(0, list_h), true)) {
                static ListTouch zip_touch;
                zip_touch.update();
                for (int i = 0; i < (int)rel_names.size(); i++) {
                    if (ImGui::Selectable(rel_names[i].c_str(), false) &&
                        !zip_touch.dragged && !g_cancelled_touch) chosen = i;
                }
            }
            ImGui::EndChild();
            ImGui::TextDisabled(S("共 %d 个谱面", "%d level(s) in this archive"),
                                (int)rel_names.size());
            ImGui::Spacing();
            if (chosen >= 0) {
                // Tapping a level used to start it right away; park the choice
                // and let the user confirm on the next step instead.
                LOGI("zip: picked '%s', asking for confirmation", rel_names[chosen].c_str());
                g_zip_chosen = chosen;
            } else if (ImGui::Button(S("取消", "Cancel"), ImVec2(-1, 0))) {
                g_zip_auto_load = false;
                zip_import_reset();
                close_popup = true;
            }
        } else {
            // ---- step 2: confirm the picked level -------------------------
            ImGui::TextWrapped("%s", S("确认加载关卡？", "Load this level?"));
            ImGui::Spacing();
            ImGui::TextWrapped("%s", rel_names[g_zip_chosen].c_str());
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
            ImGui::TextWrapped("%s", abs_paths[g_zip_chosen].c_str());
            ImGui::PopStyleColor();
            ImGui::Spacing();

            const float bw = (ImGui::GetContentRegionAvail().x -
                              ImGui::GetStyle().ItemSpacing.x) / 2.0f;
            if (ImGui::Button(S("取消", "Cancel"), ImVec2(bw, 0))) {
                g_zip_chosen = -1;   // back to the list, nothing is lost
            }
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, kViolet);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kVioletHover);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, kVioletActive);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            if (ImGui::Button(S("▶ 加载关卡", "> Load level"), ImVec2(bw, 0))) {
                pending_path = abs_paths[g_zip_chosen];
                g_zip_chosen = -1;
                g_zip_auto_load = false;
                zip_import_reset();
                close_popup = true;
            }
            ImGui::PopStyleColor(4);
        }
    } else { // ZIPIMP_FAILED
        int code = zip_import_error_code();
        std::string detail;
        zip_import_error_detail(&detail);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.45f, 0.35f, 1.0f));
        ImGui::TextWrapped("%s", zip_error_text(code));
        ImGui::PopStyleColor();
        if (!detail.empty()) {
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
            ImGui::TextWrapped("%s", detail.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::Spacing();
        if (ImGui::Button(S("知道了", "OK"), ImVec2(-1, 0))) {
            g_zip_auto_load = false;
            zip_import_reset();
            close_popup = true;
        }
    }

    if (close_popup) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    if (!pending_path.empty()) start_level_load(pending_path, g_zip_source_dir);
}

static std::string directory_label(float width) {
    const char* prefix = S("当前目录：", "Current directory: ");
    std::string path = g_cwd;
    for (char& c : path) {
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    }
    std::string full = prefix + path;
    if (ImGui::CalcTextSize(full.c_str()).x <= width) return full;

    std::string clipped = std::string(prefix) + "…";
    float remaining = width - ImGui::CalcTextSize(clipped.c_str()).x;
    const char* start = path.c_str();
    const char* tail = start + path.size();
    while (tail > start) {
        const char* prev = tail - 1;
        while (prev > start && (static_cast<unsigned char>(*prev) & 0xc0) == 0x80) --prev;
        remaining -= ImGui::CalcTextSize(prev, tail).x;
        if (remaining < 0.0f) break;
        tail = prev;
    }
    return clipped + tail;
}

static void draw_browser_toolbar() {
    const float menu_width = ImGui::GetFrameHeight() * 1.1f;
    const float path_width = ImGui::GetContentRegionAvail().x - menu_width - 5.0f * g_scale;
    const float menu_x = ImGui::GetCursorPosX() + path_width + 5.0f * g_scale;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(directory_label(path_width).c_str());
    ImGui::SameLine(menu_x, 0.0f);
    if (ImGui::Button("…##locations", ImVec2(menu_width, 0.0f))) ImGui::OpenPopup("##browser-menu");

    bool delete_selected = false;
    if (ImGui::BeginPopup("##browser-menu")) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 240.0f * g_scale);
        ImGui::TextDisabled("%s", g_cwd.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Separator();
        if (ImGui::MenuItem(S("内部存储", "Internal storage"))) set_cwd(kSharedStorage);
        if (ImGui::MenuItem("Download")) set_cwd(std::string(kSharedStorage) + "Download/");
        if (ImGui::MenuItem(S("游戏数据目录", "Game data"))) set_cwd(g_default_dir);
        if (ImGui::MenuItem(S("刷新列表", "Refresh"))) scan_dir();
        if (g_selected >= 0 && g_selected < (int)g_entries.size()) {
            ImGui::Separator();
            delete_selected = ImGui::MenuItem(S("删除所选内容", "Delete selected"));
        }
        ImGui::EndPopup();
    }
    if (delete_selected) request_delete(g_selected);
}

static void draw_file_icon(ImDrawList* draw, ImVec2 p, float size, bool folder, bool zip) {
    const ImU32 bg = ImGui::GetColorU32(folder ? ImGuiCol_HeaderActive : ImGuiCol_FrameBg);
    const ImU32 fg = ImGui::GetColorU32(folder || zip ? ImGuiCol_Text : ImGuiCol_TextDisabled);
    draw->AddRectFilled(p, ImVec2(p.x + size, p.y + size), bg, size * 0.2f);
    const float x = p.x, y = p.y;
    if (folder) {
        draw->AddRectFilled(ImVec2(x + size * 0.21f, y + size * 0.33f),
                            ImVec2(x + size * 0.51f, y + size * 0.47f), fg, size * 0.06f);
        draw->AddRectFilled(ImVec2(x + size * 0.21f, y + size * 0.42f),
                            ImVec2(x + size * 0.79f, y + size * 0.71f), fg, size * 0.06f);
    } else {
        draw->AddRect(ImVec2(x + size * 0.30f, y + size * 0.20f),
                      ImVec2(x + size * 0.70f, y + size * 0.80f), fg, size * 0.05f,
                      1.25f * g_scale);
        if (zip) {
            draw->AddLine(ImVec2(x + size * 0.50f, y + size * 0.22f),
                          ImVec2(x + size * 0.50f, y + size * 0.60f), fg, 2.0f * g_scale);
        }
    }
}

static int draw_browser_list() {
    static ListTouch touch;
    static int last_tap = kNoSelection;
    static double last_tap_time = 0.0;
    static ImVec2 last_tap_pos;
    if (g_reset_list_scroll) {
        ImGui::SetNextWindowScroll(ImVec2(0, 0));
        last_tap = kNoSelection;
        touch = {};
        g_reset_list_scroll = false;
    }

    int tapped = kNoSelection;
    if (ImGui::BeginChild("##flist", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
        touch.update();
        if (touch.dragged || g_cancelled_touch) last_tap = kNoSelection;

        const bool list_has_parent = can_go_up();
        const float row_height = 39.0f * g_scale;
        ImGuiListClipper clipper;
        clipper.Begin((int)g_entries.size() + (list_has_parent ? 1 : 0),
                      row_height + ImGui::GetStyle().ItemSpacing.y);
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                const int i = list_has_parent ? (row == 0 ? kParentEntry : row - 1) : row;
                const FsEntry* entry = i >= 0 ? &g_entries[i] : nullptr;
                const bool folder = !entry || entry->is_dir;
                const char* label = entry ? entry->name.c_str() : "..";
                ImGui::PushID(i);
                if (ImGui::Selectable("##row", g_selected == i, 0, ImVec2(0, row_height)) &&
                    !touch.dragged && !g_cancelled_touch) tapped = i;
                const ImVec2 min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax();
                const float icon = 25.0f * g_scale;
                const float margin = 8.0f * g_scale;
                ImDrawList* draw = ImGui::GetWindowDrawList();
                draw_file_icon(draw, ImVec2(min.x + margin, (min.y + max.y - icon) * 0.5f),
                               icon, folder, entry && entry->is_zip);
                draw->PushClipRect(min, max, true);
                draw->AddText(ImVec2(min.x + icon + 2.0f * margin,
                                     (min.y + max.y - ImGui::GetFontSize()) * 0.5f),
                              ImGui::GetColorU32(ImGuiCol_Text), label);
                draw->PopClipRect();
                ImGui::PopID();
            }
        }
        if (g_entries.empty()) {
            ImGui::TextDisabled("%s", S("没有可显示的文件", "No files to display"));
        }
    }
    ImGui::EndChild();

    if (tapped == kNoSelection) {
        if (ImGui::IsMouseReleased(0)) last_tap = kNoSelection;
        return kNoSelection;
    }
    g_selected = tapped;
    const ImVec2 pos = ImGui::GetIO().MousePos;
    const float dx = pos.x - last_tap_pos.x, dy = pos.y - last_tap_pos.y;
    const float radius = 20.0f * g_scale;
    const double now = ImGui::GetTime();
    if (last_tap == tapped && now - last_tap_time < 0.45 &&
        dx * dx + dy * dy < radius * radius) {
        last_tap = kNoSelection;
        return tapped;
    }
    last_tap = tapped;
    last_tap_time = now;
    last_tap_pos = pos;
    return kNoSelection;
}

static void draw_file_browser() {
    draw_browser_toolbar();
    if (g_status[0]) {
        const ImVec4 color = g_status_kind == 2 ? ImVec4(0.95f, 0.45f, 0.35f, 1.0f)
                                               : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
        ImGui::TextColored(color, "%s", g_status);
    }
    const int activated = draw_browser_list();
    if (activated != kNoSelection) activate_entry(activated);

    // delete confirmation popup (renders on top of the browser when open)
    draw_delete_confirm();
    // zip import progress / level picker (may open the load confirmation)
    draw_zip_import();
    // "really load this level?" confirmation; drawn last so it stacks on top
    // of the level picker when the player picked one there
    draw_load_confirm();
}

static void draw_floating_button(float w, float h) {
    // Use the same bounds for drawing and touch hit testing.
    const auto button = input_layout_button(w, h, 100.0f * g_scale, 40.0f * g_scale);
    const bool hidden = button.edge != ButtonEdge::None;
    const float opacity = hidden ? 0.5f : 1.0f;
    ImVec4 bg = g_theme == THEME_DARK ? ImVec4(0.19f, 0.17f, 0.26f, 0.88f)
                                     : ImVec4(0.91f, 0.89f, 0.97f, 0.92f);
    ImVec4 border(0.55f, 0.36f, 0.71f, 0.60f);
    ImVec4 text = g_theme == THEME_DARK ? ImVec4(0.88f, 0.80f, 1.0f, 1.0f)
                                       : ImVec4(0.48f, 0.32f, 0.73f, 1.0f);
    bg.w *= opacity;
    border.w *= opacity;
    text.w *= opacity;
    const ImVec2 min(button.x, button.y), max(button.x + button.width, button.y + button.height);
    ImDrawList* draw = ImGui::GetForegroundDrawList();
    draw->AddRectFilled(min, max, ImGui::GetColorU32(bg), 7.0f * g_scale);
    draw->AddRect(min, max, ImGui::GetColorU32(border), 7.0f * g_scale);
    const ImU32 ink = ImGui::GetColorU32(text);

    if (!hidden) {
        const char* label = S("加载关卡", "Load Level");
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.5f);
        const ImVec2 ts = ImGui::CalcTextSize(label);
        draw->AddText(ImVec2((min.x + max.x - ts.x) * 0.5f, (min.y + max.y - ts.y) * 0.5f),
                      ink, label);
        ImGui::PopFont();
        return;
    }

    // The clipped tab shows the direction to pull it back onto the screen.
    const ImVec2 center((std::max(0.0f, min.x) + std::min(w, max.x)) * 0.5f,
                        (std::max(0.0f, min.y) + std::min(h, max.y)) * 0.5f);
    ImVec2 direction;
    switch (button.edge) {
        case ButtonEdge::Left:   direction = ImVec2( 1.0f,  0.0f); break;
        case ButtonEdge::Right:  direction = ImVec2(-1.0f,  0.0f); break;
        case ButtonEdge::Top:    direction = ImVec2( 0.0f,  1.0f); break;
        case ButtonEdge::Bottom: direction = ImVec2( 0.0f, -1.0f); break;
        case ButtonEdge::None:   return;
    }
    const float r = 3.5f * g_scale;
    const ImVec2 chevron[] = {
        ImVec2(center.x - r * (direction.x - direction.y), center.y - r * (direction.y + direction.x)),
        ImVec2(center.x + r * direction.x, center.y + r * direction.y),
        ImVec2(center.x - r * (direction.x + direction.y), center.y - r * (direction.y - direction.x)),
    };
    draw->AddPolyline(chevron, 3, ink, 1.25f * g_scale);
}

static void draw_overlay(float w, float h) {
    if (!g_open) {
        g_zip_auto_load = false; // a later-finishing import must ask, not jump
        g_pending_path.clear();  // an unconfirmed load dies with the panel
        g_pending_name.clear();
        draw_floating_button(w, h);
        return;
    }

    // First use starts in the center; ImGui owns subsequent movement and
    // resizing. Width/height limits keep the toolbar and title reachable.
    ImGui::SetNextWindowSize(ImVec2(w * 0.5f, h * 0.80f), ImGuiCond_Once);
    ImGui::SetNextWindowPos(ImVec2(w * 0.5f, h * 0.5f), ImGuiCond_Once, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(
        ImVec2(std::min(w * 0.5f, 235.0f * g_scale), std::min(h * 0.55f, 210.0f * g_scale)),
        ImVec2(w, h));
    bool open_state = g_open;
    const bool visible = ImGui::Begin(S("谱面加载器###loader", "Level Loader###loader"),
                                      &open_state, ImGuiWindowFlags_NoCollapse |
                                      ImGuiWindowFlags_NoSavedSettings);
    if (!open_state) {
        g_open = false;
        input_set_ui_open(false);
        input_queue_resume_overlay_pause();
    }
    if (g_open && visible) {
        const char* labels[] = { S("文件选择", "Files"), S("游戏", "Game"), S("设置", "Settings") };
        const float tab_width = (ImGui::GetContentRegionAvail().x -
                                 2 * ImGui::GetStyle().ItemSpacing.x) / 3.0f;
        for (int page = 0; page < 3; ++page) {
            if (page != 0) ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(
                g_page == page ? ImGuiCol_HeaderActive : ImGuiCol_Button));
            if (ImGui::Button(labels[page], ImVec2(tab_width, 32.0f * g_scale))) g_page = page;
            ImGui::PopStyleColor();
        }

        if (g_page == 0) draw_file_browser();
        else if (g_page == 1) draw_game_page();
        else draw_settings_page();
    }
    ImGui::End();
}

// -------------------------------------------------------------- public

bool overlay_gl_init(int fb_w, int fb_h) {
    IMGUI_CHECKVERSION();
    if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    g_primary_finger = -1;
    g_mouse_source_set = false;
    g_cancelled_touch = false;
    io.IniFilename = nullptr; // no imgui.ini on disk
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    io.ConfigWindowsResizeFromEdges = true;

    const float base = std::min(std::clamp(fb_h / 33.0f, 26.0f, 64.0f),
                                std::max(12.0f, fb_w / 46.0f));
    g_scale = base / 16.0f;

    load_fonts(base);
    init_default_dir();
    load_settings();      // BEFORE apply_theme so the saved theme takes effect
    apply_theme(g_scale);

    if (!ImGui_ImplOpenGL3_Init("#version 300 es")) {
        LOGE("overlay: ImGui_ImplOpenGL3_Init failed");
        return false;
    }
    g_inited = true;
    LOGI("overlay: init ok (scale %.2f, font px %.0f)", g_scale, base);
    return true;
}

void overlay_gl_shutdown() {
    if (!g_inited) return;
    ImGui_ImplOpenGL3_Shutdown();
    if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
    g_inited = false;
    LOGI("overlay: shutdown");
}

void overlay_render_frame(int fb_w, int fb_h) {
    if (!g_inited) return;

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)fb_w, (float)fb_h);
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

    // open via floating button tap (detected on the game thread)
    if (input_button_tapped() && !g_open) {
        g_open = true;
        g_page = 0;
        input_set_ui_open(true);
        input_queue_pause_toggle_for_overlay();
        restore_browser_directory();
    }

    using Clock = std::chrono::steady_clock;
    static auto previous_frame = Clock::now();
    const auto now = Clock::now();
    io.DeltaTime = std::max(0.0001f, std::chrono::duration<float>(now - previous_frame).count());
    previous_frame = now;
    feed_im_touches();
    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    draw_overlay((float)fb_w, (float)fb_h);
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
