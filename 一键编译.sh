#!/usr/bin/env bash
# =============================================================================
#  一键编译 libadofailoader.so
#
#  用法：
#     bash 一键编译.sh                          # 自动找 NDK、自动选工具链
#     bash 一键编译.sh --ndk /path/android-ndk-r27d
#     bash 一键编译.sh --strip                    # 额外 strip（体积略小，哈希会变）
#     bash 一键编译.sh --out /tmp                # 指定产物输出目录
#
#  支持环境：
#     · 电脑：Linux / macOS (x86_64)   → 用 NDK 自带 clang++
#     · 手机：aarch64 Linux 容器       → 用系统 clang++ + NDK sysroot
#     · 工程放在 /sdcard 也能编（会自动拷到可写目录再编）
#
#  需要：Android NDK r27d（解压即可，无需 Android Studio）
# =============================================================================
set -euo pipefail

RED=$'\033[31m'; GRN=$'\033[32m'; YEL=$'\033[33m'; DIM=$'\033[2m'; RST=$'\033[0m'
say()  { printf '%s\n' "$*"; }
step() { printf '\n%s==> %s%s\n' "$GRN" "$*" "$RST"; }
warn() { printf '%s[warn] %s%s\n' "$YEL" "$*" "$RST" >&2; }
die()  { printf '%s[error] %s%s\n' "$RED" "$*" "$RST" >&2; exit 1; }

PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
API=25
TARGET="aarch64-linux-android${API}"
OUT_NAME="libadofailoader.so"
NDK_ARG=""; DO_STRIP=0; OUT_ARG="" # 默认不 strip，保持与仓库预编译产物一致

while [ $# -gt 0 ]; do
    case "$1" in
        --ndk)      NDK_ARG="${2:-}"; shift 2 ;;
        --out)      OUT_ARG="${2:-}"; shift 2 ;;
        --strip)    DO_STRIP=1; shift ;;
        --no-strip) DO_STRIP=0; shift ;;
        -h|--help)  sed -n '2,20p' "$0"; exit 0 ;;
        *)          die "未知参数: $1（用 --help 看用法）" ;;
    esac
done


# ----------------------------------------------------------------- 环境自检
# MT管理器 / 普通终端模拟器跑在 Android 系统里：没有 bash、没有 clang，
# NDK 自带的编译器又是 x86_64 的（arm64 手机跑不了），因此编不了。
if [ -f /system/build.prop ] && ! command -v clang++ >/dev/null 2>&1; then
    say ""
    say "你现在是在 Android 系统终端里（MT管理器 / Termux 等）。"
    say "这里没有 clang，NDK 里的编译器又是 x86_64 的，手机上跑不起来。"
    say ""
    say "请在下面两种环境里编译："
    say "  1) DSH 容器终端（Ubuntu + clang 18 + NDK sysroot）："
    say "     cd \"$PROJ\" && bash 一键编译.sh --ndk /workspace/ndk/android-ndk-r27d"
    say "  2) 电脑 (Linux/macOS)，用 NDK 自带的 clang++："
    say "     bash 一键编译.sh --ndk /path/to/android-ndk-r27d"
    exit 1
fi

# ----------------------------------------------------------------- NDK
find_ndk() {
    local c
    for c in "$NDK_ARG" "${NDK_ROOT:-}" "${ANDROID_NDK_ROOT:-}" "${ANDROID_NDK_HOME:-}" \
             "$HOME/android-ndk-r27d" "/workspace/ndk/android-ndk-r27d" "$PROJ/android-ndk-r27d"; do
        if [ -n "$c" ] && [ -d "$c/toolchains/llvm/prebuilt" ]; then printf '%s' "$c"; return 0; fi
    done
    for c in "$HOME"/Android/Sdk/ndk/* "$HOME"/Library/Android/sdk/ndk/* /opt/android-ndk*; do
        if [ -d "$c/toolchains/llvm/prebuilt" ]; then printf '%s' "$c"; return 0; fi
    done
    return 1
}

step "定位 Android NDK"
NDK="$(find_ndk)" || die "找不到 NDK。
  用 --ndk /path/to/android-ndk-r27d 指定，或设置 NDK_ROOT。
  DSH 容器里通常是： /workspace/ndk/android-ndk-r27d"
say "NDK: $NDK"

case "$(uname -s)" in
    Darwin) HOST_TAG=darwin-x86_64 ;;
    *)      HOST_TAG=linux-x86_64 ;;
esac
NDK_BIN="$NDK/toolchains/llvm/prebuilt/$HOST_TAG/bin"
SYSROOT="$NDK/toolchains/llvm/prebuilt/$HOST_TAG/sysroot"
SYSLIB="$SYSROOT/usr/lib/aarch64-linux-android/$API"
CLANG_BASE="$NDK/toolchains/llvm/prebuilt/$HOST_TAG/lib/clang"   # 注意：不要用 bin/../lib，bash 不会展开 ''..' 后面的通配符
[ -d "$SYSROOT" ] || die "NDK sysroot 不存在: $SYSROOT"

# ----------------------------------------------------------------- 选择编译器
step "选择编译器"
HOST_ARCH="$(uname -m)"
NDK_CXX="$NDK_BIN/aarch64-linux-android${API}-clang++"
if [ -x "$NDK_CXX" ] && [ "$HOST_ARCH" = "x86_64" ]; then
    CXX="$NDK_CXX"
    say "模式 : NDK 自带 clang++（x86_64 主机）"
else
    command -v clang++ >/dev/null 2>&1 || die "需要 clang++：apt install clang（或改用电脑编译）"
    CXX="$(command -v clang++)"
    say "模式 : 系统 clang++ + NDK sysroot（aarch64 主机）"
fi
say "编译器: $CXX"
"$CXX" --version | head -1 | sed "s/^/${DIM}         /;s/$/${RST}/"

# ----------------------------------------------------------------- 构建目录
step "准备构建目录"
BUILD="$PROJ"
case "$PROJ" in
    /sdcard*|/storage/*)
        BUILD="${TMPDIR:-/tmp}/adofai-build-$$"
        warn "工程在 /sdcard（FUSE 不支持符号链接），自动拷到 $BUILD 再编"
        mkdir -p "$BUILD/loader"
        cp -a "$PROJ/imgui-master" "$BUILD/"
        cp -a "$PROJ/loader/src"   "$BUILD/loader/"
        trap 'rm -rf "$BUILD"' EXIT
        ;;
esac
SRC="$BUILD/loader/src"
IMGUI="$BUILD/imgui-master"
OUT="$BUILD/loader/out"
mkdir -p "$OUT"
[ -f "$SRC/main.cpp" ] || die "源码缺失: $SRC/main.cpp"
say "源码: $SRC"

# aarch64 主机用系统 clang 时，clang 驱动会去找 libgcc/libunwind，给两个替身
LINK_SHIM=()
if [ "$CXX" != "$NDK_CXX" ]; then
    SHIM="$BUILD/.link-shim"; mkdir -p "$SHIM"
    BUILTINS=$(ls "$CLANG_BASE"/*/lib/linux/libclang_rt.builtins-aarch64-android.a 2>/dev/null | head -1 || true)
    UNWIND=$(ls   "$CLANG_BASE"/*/lib/linux/aarch64/libunwind.a 2>/dev/null | head -1 || true)
    [ -n "$BUILTINS" ] || warn "找不到 libclang_rt.builtins（链接可能失败）"
    [ -n "$BUILTINS" ] && ln -sf "$BUILTINS" "$SHIM/libgcc.a"
    [ -n "$UNWIND" ]   && ln -sf "$UNWIND"   "$SHIM/libunwind.a"
    LINK_SHIM=(-L"$SHIM")
fi

# ----------------------------------------------------------------- 编译
step "编译（19 个目标文件，手机上约 2~3 分钟）"
COMMON=(-target "$TARGET" -std=c++17 -O2 -fPIC -fvisibility=hidden -fno-rtti
        -fno-strict-aliasing -ffunction-sections -fdata-sections
        -DANDROID -DIMGUI_IMPL_OPENGL_ES3
        -ffile-prefix-map="$BUILD"=. -fmacro-prefix-map="$BUILD"=.   # 去掉临时路径，构建可复现
        -I"$SRC" -I"$SRC/font" -I"$IMGUI" -I"$IMGUI/backends"
        --sysroot="$SYSROOT")

OBJS=()
for s in main util hooks il2cpp game input render overlay shims zipfile zipimport renderfix license text_input sysinfo; do
    printf '  %-14s' "$s.cpp"
    "$CXX" "${COMMON[@]}" -c -o "$OUT/$s.o" "$SRC/$s.cpp"
    printf 'ok\n'
    OBJS+=("$OUT/$s.o")
done
printf '  %-14s' "hooks_asm.S"
"$CXX" "${COMMON[@]}" -c -o "$OUT/asm.o" "$SRC/hooks_asm.S"; printf 'ok\n'
OBJS+=("$OUT/asm.o")

for s in imgui imgui_draw imgui_tables imgui_widgets; do
    printf '  %-14s' "$s.cpp"
    "$CXX" "${COMMON[@]}" -c -o "$OUT/$s.o" "$IMGUI/$s.cpp"; printf 'ok\n'
    OBJS+=("$OUT/$s.o")
done
printf '  %-14s' "imgui_gl3.cpp"
"$CXX" "${COMMON[@]}" -c -o "$OUT/imgui_gl3.o" "$IMGUI/backends/imgui_impl_opengl3.cpp"; printf 'ok\n'
OBJS+=("$OUT/imgui_gl3.o")

# ----------------------------------------------------------------- 链接
step "链接 $OUT_NAME"
cat > "$OUT/version.script" <<'EOF'
{
  global: JNI_OnLoad;
  local: *;
};
EOF

CXXABI=""
for c in "$CLANG_BASE"/*/lib/aarch64-unknown-linux-musl/libc++abi.a \
         "$SYSROOT/usr/lib/aarch64-linux-android/libc++abi.a" \
         "$SYSLIB/libc++abi.a"; do
    if [ -f "$c" ]; then CXXABI="$c"; break; fi
done
[ -n "$CXXABI" ] || die "找不到 libc++abi.a（NDK 不完整？）"

"$CXX" "${COMMON[@]}" -shared -o "$OUT/$OUT_NAME" \
    -nostdlib++ -fuse-ld=lld "${LINK_SHIM[@]}" \
    -Wl,--exclude-libs,ALL \
    -Wl,--version-script="$OUT/version.script" \
    -Wl,--soname="$OUT_NAME" \
    -Wl,-z,max-page-size=16384 \
    -Wl,--build-id=sha1 \
    -Wl,--gc-sections \
    "${OBJS[@]}" \
    "$SYSLIB/libc++.a" "$CXXABI" \
    "$SYSLIB/libc.so" "$SYSLIB/libdl.so" "$SYSLIB/libm.so" "$SYSLIB/liblog.so" \
    "$SYSLIB/libandroid.so" "$SYSLIB/libEGL.so" "$SYSLIB/libGLESv3.so" "$SYSLIB/libz.so"

STRIP_TOOL=""
for t in "$NDK_BIN/llvm-strip" "$(command -v llvm-strip || true)" "$(command -v strip || true)"; do
    if [ -n "$t" ] && [ -x "$t" ]; then STRIP_TOOL="$t"; break; fi
done
if [ "$DO_STRIP" = "1" ]; then
    if [ -n "$STRIP_TOOL" ]; then
        "$STRIP_TOOL" --strip-unneeded "$OUT/$OUT_NAME" && say "已 strip（$STRIP_TOOL）"
    else
        warn "没找到 strip 工具，保留符号表（体积大一些，不影响运行）"
    fi
fi

# ----------------------------------------------------------------- 校验
step "校验产物"
RE=""
for t in "$NDK_BIN/llvm-readelf" "$(command -v llvm-readelf || true)" "$(command -v readelf || true)"; do
    if [ -n "$t" ] && [ -x "$t" ]; then RE="$t"; break; fi
done
if [ -n "$RE" ]; then
    "$RE" -h "$OUT/$OUT_NAME" | grep -E "Class:|Machine:" | sed 's/^/  /'
    NEEDED=$("$RE" -d "$OUT/$OUT_NAME" | grep -c NEEDED || true)
    say "  NEEDED: ${NEEDED:-0} 个系统库"
    SYMS=$("$RE" -sW "$OUT/$OUT_NAME")
    case "$SYMS" in
        *JNI_OnLoad*) say "  JNI_OnLoad: 已导出" ;;
        *)            warn "JNI_OnLoad 未导出！JsHook 注入后会找不到入口" ;;
    esac
    SECT=$("$RE" -SW "$OUT/$OUT_NAME")
    case "$SECT" in
        *.init_array*) say "  .init_array: 存在（构造函数入口）" ;;
        *)             warn ".init_array 缺失：注入后不会自动启动" ;;
    esac
else
    warn "没找到 readelf，跳过校验"
fi

# ----------------------------------------------------------------- 输出
DEST="${OUT_ARG:-$PROJ/loader/out}"
mkdir -p "$DEST"
[ "$OUT/$OUT_NAME" -ef "$DEST/$OUT_NAME" ] || cp -f "$OUT/$OUT_NAME" "$DEST/$OUT_NAME"

SZ=$(stat -c%s "$DEST/$OUT_NAME" 2>/dev/null || stat -f%z "$DEST/$OUT_NAME")
if command -v sha256sum >/dev/null 2>&1; then
    SHA=$(sha256sum "$DEST/$OUT_NAME" | cut -d' ' -f1)
else
    SHA=$(shasum -a 256 "$DEST/$OUT_NAME" | cut -d' ' -f1)
fi

step "完成 ✅"
say "  产物: $DEST/$OUT_NAME"
say "  大小: $SZ 字节"
say "  sha256: $SHA"
say ""
say "  下一步："
say "    · JsHook 注入：框架管理 → NativeLib → 导入框架 → 选这个 .so"
say "    · 重打包：放进 APK 的 lib/arm64-v8a/，并在 dex 里 System.loadLibrary(\"adofailoader\")"
