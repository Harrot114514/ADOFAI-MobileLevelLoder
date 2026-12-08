# 免改包注入（Root + JsHook NativeLib）

> 适用：Android 已 root（Magisk / KernelSU / APatch）
> 游戏：`com.fizzd.connectedworlds` v3.3.1（Unity 6000.3.10f1, arm64 il2cpp）
> 目标：**不重打包 APK、不改签名**，把 `libadofailoader.so` 注入运行中的游戏进程
> 当前版本：**v1.1.11**

重打包方式依旧可用，两种部署路线共用同一个 `libadofailoader.so`。

---

## 更新日志

### v1.2.1（2026-11-26）—— 存储访问诊断 + 权限结论

#### 新增：启动时存储探针

bootstrap 结束时对几个关键路径各做一次 `opendir`，结果写进 logcat：

```
probe: "/sdcard"                          -> OK, entries=225
probe: "/sdcard/ADOFAILevels"             -> OK, entries=71
probe: "/sdcard/Download"                 -> OK, entries=21
probe: opendir("/sdcard/Android/data")    -> DENIED (errno=13)
probe: "/storage/emulated/0/ADOFAILevels" -> OK, entries=71
```

探针不只 `opendir`，还会数 `readdir` 的条目数——因为 scoped storage 的典型表现是
「目录能打开、条目被过滤」。上面 `ADOFAILevels = 71` 与 root 侧 `ls | wc -l`
的结果完全一致，说明条目一个都没被隐藏。

排查「看不到谱面」时先看这五行，能立刻区分是权限问题还是路径问题。

#### 实测结论：不需要 `MANAGE_EXTERNAL_STORAGE`

本机（Android 16，游戏 `targetSdk=36`，清单里只有 READ/WRITE_EXTERNAL_STORAGE）
实测如下：

| 路径 | 游戏进程直接访问 | 说明 |
|---|---|---|
| `/sdcard` | ✅ OK | 共享存储根，可列目录 |
| `/sdcard/ADOFAILevels` | ✅ OK | 谱面目录，可直接读 |
| `/sdcard/Download` | ✅ OK | 同上 |
| `/sdcard/Android/data` | ❌ DENIED | 其他应用的私有外部目录，scoped storage 拦截 |
| `/`、`/data`、`/system` | ❌ DENIED | 需要 root |

也就是说：**放谱面的目录本来就能读**，不需要任何额外权限；
真正读不到的只有「别的应用的 `Android/data`」和系统目录 —— 这两类用 Root 兜底。

#### 为什么不能靠 appops 硬授

```
appops set com.fizzd.connectedworlds MANAGE_EXTERNAL_STORAGE allow
appops get com.fizzd.connectedworlds MANAGE_EXTERNAL_STORAGE
→ MANAGE_EXTERNAL_STORAGE: default     # 没生效
```

清单里没有声明该权限时，系统不接受这个 app-op，
`Environment.isExternalStorageManager()` 会一直返回 false。
**不改 APK 清单就授不了这个权限**（含 APKS：权限是按包生效的，和分发格式无关）。

#### 版本

- 工具内版本号 **v1.2.1**；
- 产物 sha256 `368f44bdee98877bbfcea23ea109c1553e9a8e56225416c7979b18fdd9173631`
  （9,601,312 字节）。

---

### v1.2.0（2026-11-26）—— 任意目录访问 / Root 兜底

#### 1. 打不开的目录自动走 Root

原来 `scan_dir()` 只有一条路：`opendir()`。游戏进程是 `untrusted_app`，
根目录 `/`、其他应用的数据目录一律打不开，界面上就是「无法打开目录（可能没有权限）」。

现在：

```
opendir(路径)
  ├─ 成功 → 正常列出
  └─ 失败 → root_available() ?
             ├─ 是 → su -c "ls -1pA -- <路径>"，按行解析（目录带结尾 "/"）
             └─ 否 → 提示「无权限；可授予所有文件访问权限或用 Root 浏览」
```

新增界面按钮 **「Root 浏览」**：强制用 root 重列当前目录（会重新发起 su 授权，
适合第一次授权被误拒之后重试）；设置页新增 **「重新检测 Root」**。

#### 2. 读取不到的 `.adofai` / `.zip` 自动复制

用 root 浏览到的文件，游戏自己（`System.IO`）依然读不到，所以选中文件时：

```
path_readable(路径)?
  ├─ 是 → 直接用
  └─ 否 → su 把文件复制到 <游戏数据目录>/files/rootcache/<文件名>
          → 把副本路径交给游戏加载
```

> 只复制被选中的文件，**同目录的歌曲/背景图不会一起复制**（会打一条警告日志），
> 所以从 root-only 目录加载的谱面可能缺少自定义音乐/背景。

#### 3. inline hook 的跳板页分配更稳

`alloc_near_page()` 原来只挑一个「离目标最近的空档」做一次
`MAP_FIXED_NOREPLACE`，在某些启动布局下这个位置会被内核拒绝，导致所有需要跳板的
hook 一起失败（日志里是 `hook: no near page for 0x…`，那一轮
`renderfix: 0 RenderTexture.GetTemporary overload(s) guarded`）。
现在收集窗口内**所有**空档、按距离排序依次尝试，成功会记录
`hook: veneer page from candidate #N`。

#### 4. 版本

- 工具内版本号 **v1.2.0**；
- 产物 sha256 `2216a31eca359263da4707a070be1e66b229a7332532e9d81199218177c26c57`
  （9,600,592 字节）。

---

### v1.1.11（2026-11-25）—— 免改包注入支持

#### 1. 新增注入入口 `loader/src/main.cpp`

`dlopen()` **不会**触发 `JNI_OnLoad`，所以此前被注入的 so 是"哑"的：
映射进进程、`JNI_OnLoad` 不调用、什么都不发生。

```cpp
static std::atomic<bool> g_started{false};

static void start_bootstrap() {            // 原来 JNI_OnLoad 里的逻辑
    if (g_started.exchange(true)) return;  // 两个入口只跑一次
    pthread_create(&th, &attr, bootstrap_thread, nullptr);
}

__attribute__((constructor)) static void lib_entry_ctor() {
    start_bootstrap();                     // 注入入口：dlopen 即启动
}

JNI_OnLoad(...) { start_bootstrap(); }     // 重打包入口：保持兼容
```

- 构造器被 linker 记进 `.init_array`，so 一映射就会执行；
- 与 `JNI_OnLoad` 共用 `start_bootstrap()`，原子标志保证只起一个线程；
- 两条路线（注入 / 重打包）互不影响。

#### 2. il2cpp 符号解析不再依赖 `dlopen` `loader/src/il2cpp.cpp`

注入场景下游戏以 `extractNativeLibs=false` 运行，`libil2cpp.so` 是**直接从
split APK 映射**的，属于 app 的 classloader 命名空间；而注入进来的 so 活在
默认命名空间里，`dlopen("libil2cpp.so")` **必然失败**。

旧代码在拿不到句柄时直接 `return`，连硬编码 RVA 表都走不到，于是每 20 ms
刷一条 `il2cpp: libil2cpp.so not yet loadable`，永远进不了下一步。

现在改为三级降级：

| 顺序 | 方式 | 说明 |
|---|---|---|
| 1 | `dlopen` + `dlsym` | 重打包路线照旧（最快） |
| 2 | **内存 ELF 解析** | `dl_iterate_phdr` 按 `DT_SONAME` 找到模块 → 直接读 `DT_SYMTAB / DT_STRTAB / DT_GNU_HASH` 取符号 |
| 3 | 硬编码 RVA 表 | 前两级都失败时的最后兜底 |

内存解析不依赖任何路径、不依赖命名空间，符号名直接从 `.dynsym` 里比对，
所以对 `extractNativeLibs`、APK 加固、路径改名都不敏感。

新增日志：

```
il2cpp: ELF table base=0x7xxxxxxx syms=123456     ← 解析成功
il2cpp: dlopen unavailable, using in-memory ELF symbols
il2cpp: API resolved via ELF table
```

#### 3. 版本号

- 工具内版本号（`JNI_OnLoad` 日志 + 设置页）同步至 **v1.1.11**；
- 产物 sha256 `eb72a275a26cbf0f79b45725363dd2cdcfef11546e311eb242c726800af06ee0`
  （9,577,952 字节）。

---

## 原理一览

```
┌───────────────────────────────────────────────────────────────┐
│ ① 注入层：JsHook(NativeLib) 用 ptrace 把 so 送进游戏进程        │
│    并把 so 映射到目标进程内存，调用 JNI_OnLoad / 执行 .init_array │
└──────────────────────────┬────────────────────────────────────┘
                           │  此时进程里多了 libadofailoader.so
┌──────────────────────────▼────────────────────────────────────┐
│ ② 启动层：constructor → bootstrap 线程                         │
│    等 libil2cpp.so 出现 → 解析 il2cpp API（内存 ELF 表）        │
│    → 安装输入 hook + EGL hook + 加载管线 hook                  │
└──────────────────────────┬────────────────────────────────────┘
                           │
┌──────────────────────────▼────────────────────────────────────┐
│ ③ 渲染层：hook libEGL.eglSwapBuffers，在 Unity 提交前画 ImGui   │
│    输入：hook UnityEngine.Input（触摸屏蔽 + 捕获）              │
└───────────────────────────────────────────────────────────────┘
```

关键点只有一句：**注入工具只负责"让代码跑起来"，so 里面的逻辑必须自己
从 `constructor` 启动**——这是 v1.1.11 补上的东西。

---

## 使用方式 A：JsHook NativeLib（推荐，零改包）

### 准备

1. 手机已 root，JsHook 已激活；
2. 下载 [`out/libadofailoader.so`](loader/out/libadofailoader.so) 放到手机任意可读位置。

### 配置

1. **框架管理 → NativeLib → 导入框架** → 选择 `libadofailoader.so`
   （NativeLib 是"注入你自己的 .so"，不需要联网下载任何东西）
2. **应用 → A Dance of Fire and Ice → 注入配置**，四项按下面设：
   - 选择注入框架：`NativeLib libadofailoader`
   - 选择注入架构：`arm64-v8a`（自动检测也可）
   - **内核模式：关**（NativeLib 不支持，开着会在注入前直接跳过）
   - MCP 模式：关（不需要）
3. 启动游戏

### 用 Root 访问任意目录

游戏进程是普通应用身份，`/`、`/data` 这类目录直接打不开。检测到 `su` 时会自动回退，
也可以在文件页点 **「Root 浏览」** 强制走 root：

1. 第一次使用会弹出 KernelSU / Magisk 的授权框 —— **允许**（建议勾选记住）；
2. 授权后即可浏览根目录，选中 `.adofai` 时会先复制到
   `<游戏数据目录>/files/rootcache/` 再加载；
3. 如果误点了拒绝：设置页 →「重新检测 Root」，再点一次「Root 浏览」。

> 没有 root 的手机：这条路会自动跳过，只显示有权限的目录。

### 验证

```bash
adb shell logcat -s ADoFaiLoader
```

成功的日志顺序：

```
constructor: injected via dlopen - starting bootstrap
JNI_OnLoad: ADoFai Mobile Level Loader v1.1.11
bootstrap: libil2cpp.so @ 0x...
il2cpp: ELF table base=0x... syms=...
render: eglSwapBuffers hooked
overlay: init ok
game: bindings resolved
```

看到 `render: ImGui GLES3 ready` 就说明渲染层就绪，左上角会出现「加载关卡」按钮。

---

## 使用方式 B：重打包（原方式，仍可用）

1. 把 `libadofailoader.so` 放进 APK 的 `lib/arm64-v8a/`；
2. 在 dex 中调用 `System.loadLibrary("adofailoader")`（见 `install方法以及示例/install.txt`）；
3. 重打包、签名、安装。

注入版对这条路线完全兼容（`JNI_OnLoad` 保留、`.init_array` 也会执行，
有原子标志保证只初始化一次）。

---

## 排错

| 现象 | 原因 | 处理 |
|---|---|---|
| 完全没反应，JsHook 的 `daemon.log` 里写 `框架文件缺失` | 框架没导入 / 导入的是别的框架 | 框架管理里重新导入 so |
| `daemon.log` 写 `需要FridaMod来支持内核模式` | 该应用开了「内核模式」 | 关掉内核模式再注入 |
| 日志里 `libil2cpp.so not yet loadable` 无限刷 | 用的是 v1.1.11 之前的 so（没有内存 ELF 解析） | 换新产物 |
| 日志停在 `bootstrap: libil2cpp.so @ ...` 之后没有下文 | 同上，符号没解析出来 | 换新产物；若仍失败把日志提 issue |
| 注入瞬间闪退 | 注入时机太早 / 与游戏版本不匹配 | 先启动游戏、进主菜单后再开 hook 服务；确认游戏是 v3.3.1 |
| 有日志、有 `ImGui GLES3 ready`，但看不到界面 | 游戏走了 Vulkan | 本项目只支持 GLES（hook `eglSwapBuffers`） |
| 菜单出现但点不动 | Unity 输入 hook 未生效 | 确认日志里没有 `missing symbol`；必要时换成 `libTool_fix_input` 思路做 `libinput` hook |

---

## 构建

环境：Linux（aarch64 宿主机可直接编）+ NDK r27d。

> ⚠️ **不要在 `/sdcard` 里编译**：FUSE 不支持软链接，`build.sh` 里
> `link/libgcc.a`、`link/libunwind.a` 会变成 0 字节空文件，链接必失败。
> 把它复制到 ext4 分区（如 `/root/work`）再编。

```bash
cp -a loader /root/work/adofai-loader
cd /root/work/adofai-loader
bash build.sh
# 产物：out/libadofailoader.so
```

脚本用**宿主机 clang 18** 驱动 NDK sysroot（NDK 自带的 clang 是 x86_64 的，
在 arm64 宿主上跑不了），并链 `libc++.a`（静态），所以产物不依赖
`libc++_shared.so`。

---

## 产物校验

```bash
$ readelf -h libadofailoader.so | grep -E "Class|Machine"
  Class:   ELF64
  Machine: AArch64

$ readelf -sW libadofailoader.so | grep JNI_OnLoad
   162: 00000000000405xx   184 FUNC GLOBAL DEFAULT 14 JNI_OnLoad

$ readelf -SW libadofailoader.so | grep init_array
  [18] .init_array INIT_ARRAY ... 000038 00 WA 0 0 8     # 7 项，含本库构造器
```

- 依赖：`libc / libdl / libm / liblog / libandroid / libEGL / libGLESv3 / libz`
  （全部为公共 NDK 库，无 `libc++_shared`）
- 所有 LOAD 段 `align 0x4000`，16 KB 页设备可直接加载

---

## 许可

本项目沿用仓库根目录的 [LICENSE](LICENSE)。仅供个人学习与自有设备使用，
请勿用于联网竞技场景。
