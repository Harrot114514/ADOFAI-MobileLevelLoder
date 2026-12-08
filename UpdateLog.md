# 更新日志（CHANGELOG）

冰与火之舞 移动版铺面加载器（adofai-mobilelevelloder）
适用游戏：com.fizzd.connectedworlds v3.3.1（Unity 6000.3.10f1, arm64 il2cpp）

---

## v1.5.9（2026-12-07）

### 修复
- **悬浮球大小改完要重启才生效**：尺寸原来是从 input 层的命中矩形反推的，
  只有矩形失效（首次启动）时才会读设置值。现在每帧按设置里的 dp 值校准，
  并把新尺寸写回命中矩形（位置仍沿用拖动记录），**改完立即生效**。

---

## v1.5.8（2026-12-07）

### 界面
- **悬浮球改为按 dp 计算**，默认 **45dp**（与常见模组菜单 `ICON_SIZE = 45` 完全一致；
  本机 480dpi 下 = 135px），四档为 38 / 45 / 53 / 62 dp。

### 修复
- **ini 解析越界**：`fields[8]` 越界（数组只有 8 个），导致「悬浮球大小」读不出来，
  甚至可能读到脏数据。数组扩大到 12，循环上限同步调整。

---

## v1.5.7（2026-12-07）

### 新增
- **悬浮球大小可调**：设置页新增「悬浮球大小」四档（小 78 / 中 92 / 大 110 / 特大 132，
  乘以屏幕密度系数），写入 ini 第 9 字段。
- 悬浮球始终为**固定尺寸**，不随「字体大小」设置变化。

---

## v1.5.6（2026-12-07）

### 界面
- **悬浮按钮固定大小**：改为按屏幕密度计算的 92pt（约小 18%），
  不再随「字体大小」设置缩放；圆心文字也使用固定字号。
- **激活页交互**：去掉「用系统键盘输入」按钮，**点击输入框即自动弹出系统键盘**。
- **修复问号**：去掉 `⌨`、`⌫` 等字体里没有的符号（之前会显示成「?」）。

### 修复
- **切换语言后悬浮按钮不变**：文字用 `S("加载","Load")` / `S("关卡","Level")`，
  但翻译表里缺 "Load"/"Level" 两条，马来语/韩语回退成了英文。已补上。

---

## v1.5.5（2026-12-06）

### 界面
- **悬浮按钮放大**：直径由 64pt 改为 **112pt**，与常见的第三方悬浮球尺寸相当。
- **图标换成文字**：去掉三条横线，圆心改为两行「加载 / 关卡」
  （英文界面显示 Load / Level），字号随「字体大小」设置一起变化。

---

## v1.5.4（2026-12-06）

### 修复
- **Root 模式下列表没有时间**：root 列表只执行 `ls -1pA`（只有名字），此前直接留空。
  现在列完后再跑一条 `stat -c '%Y|%n' <目录>/*` 把修改时间补上；
  若设备上的 toybox 不支持该格式，则保持留空，不影响浏览。

### 界面
- **悬浮按钮重做**：由 200×80 的圆角方块（带文字）改为 **64pt 圆形图标**
  （半透明底 + 紫色描边 + 三条横线菜单图标，用 draw list 绘制，不依赖字体），
  带轻微投影，比原来小很多、不挡视野；拖动/点击的位置记忆逻辑不变。

---

## v1.5.3（2026-12-06）

### 界面调整
- **移除标题栏的关闭叉号**：已有页签行右侧的独立「关闭」按钮，标题栏不再重复显示 ×
  （也避免圆角屏把它裁成半个图标）。

---

## v1.5.2（2026-12-06）

### 界面调整
- **关闭按钮独立**：页签行右侧留出间隔，放一个独立的红色「关闭」按钮，
  不再是页签的一部分，也不依赖会被圆角屏裁掉的标题栏叉号。
- **信息并入设置**：取消独立的第 4 个页签，包名 / Unity 版本 / 游戏版本 /
  Android 版本 / 架构 / 设备统一放在设置页最下方。

---

## v1.5.1（2026-12-06）

### 界面调整
- **文件列表改为两行**：第一行「[类型] 文件名」，第二行灰字显示修改时间，
  不再把时间和名字挤在一行（横屏下更易读）。
- **新增「✕ 关闭」按钮**：放在页签行最右侧，圆角屏把标题栏的关闭叉挡掉时也能正常关闭。

---

## v1.5.0（2026-12-06）

### 新增
- **全屏界面**：主窗口由 94%×86% 改为铺满屏幕。
- **字号设置**：较小 / 小 / 默认 / 大 / 较大 五档（ImGui 1.92+ 的 `FontScaleMain`，
  布局尺寸同步缩放），写入 ini 第 8 字段。
- **文件时间**：文件列表显示每个条目的修改时间（`YYYY-MM-DD HH:MM`）；
  通过 root 列出的目录因无 stat 权限，时间留空。
- **多语言**：新增马来语（Bahasa Melayu）与韩语（한국어），共四种语言；
  以英文串为键查表，未收录的字符串自动回退英文。
- **信息页**：新增第 4 个页签，显示包名、Unity 版本、游戏版本、Android 版本、
  架构、设备型号。Unity 版本通过 il2cpp 在游戏主线程读取并缓存。
- 新文件 `loader/src/sysinfo.{hpp,cpp}`。

### 版本
- 工具内版本号同步至 **v1.5.0**。

---

## v1.2.1（2026-11-26）

### 新增
- 启动时对 `/sdcard`、`/sdcard/ADOFAILevels`、`/sdcard/Download`、
  `/sdcard/Android/data` 做一次 `opendir` 探针，结果打进日志（`probe:` 前缀），
  用于快速区分「没权限」和「路径不对」。

### 结论（实测）
- `targetSdk=36` 的游戏进程**本来就能读** `/sdcard` 及谱面目录（实测
  `ADOFAILevels` 读到 71 条，与 root 侧 `ls | wc -l` 完全一致），不需要
  `MANAGE_EXTERNAL_STORAGE`；被拦的只有其他应用的 `Android/data` 和系统目录。
- `appops set ... MANAGE_EXTERNAL_STORAGE allow` 在清单未声明时无效
  （`appops get` 仍为 default）——该权限无法在不改清单的前提下授予。
- 系统目录与其他应用私有目录继续走 v1.2.0 的 Root 兜底。

### 版本
- 工具内版本号同步至 **v1.2.1**。

---

## v1.2.0（2026-11-26）

### 新增：任意目录访问（Root 兜底）
- `scan_dir()` 增加 root 回退：`opendir` 失败时用 `su -c "ls -1pA"` 列出目录，
  根目录 `/`、`/data` 等可正常浏览。
- 文件页新增 **「Root 浏览」** 按钮（强制重新探测 root 并重列当前目录），
  设置页新增 **「重新检测 Root」**。
- 选中游戏自身读不到的 `.adofai` / `.zip` 时，先用 su 复制到
  `<游戏数据目录>/files/rootcache/` 再加载（只复制该文件，同目录素材不复制）。

### 问题修复
- `alloc_near_page()` 只尝试单个空档，某些启动布局下会被内核拒绝，
  导致该轮所有需要跳板的 hook 失败（`hook: no near page`）。
  现改为收集窗口内全部空档、按距离依次尝试。

### 版本
- 工具内版本号同步至 **v1.2.0**；新增 `util.cpp` 中的 su 封装
  （`root_available` / `root_exec` / `root_copy_file` / `path_readable`）。

---

## v1.1.11（2026-11-25）

### 新增：免改包注入支持（Root + JsHook NativeLib）
- 完整说明见 [INJECTION.md](INJECTION.md)。

### 改动
- **`loader/src/main.cpp`**：新增 `__attribute__((constructor))` 注入入口。
  `dlopen()` 不会触发 `JNI_OnLoad`，此前 so 被注入后不会启动任何逻辑。
  现在构造器与 `JNI_OnLoad` 共用同一个 `start_bootstrap()`，用
  `std::atomic<bool>` 保证只启动一次，重打包 / 注入两条路线互不影响。
- **`loader/src/il2cpp.cpp`**：il2cpp API 解析不再依赖 `dlopen`。
  注入场景下游戏以 `extractNativeLibs=false` 从 split APK 映射 `libil2cpp.so`，
  它属于 app 的 classloader 命名空间，注入进来的 so 在默认命名空间里
  `dlopen("libil2cpp.so")` 必然失败——旧代码在拿不到句柄时直接 `return`，
  连硬编码 RVA 兜底都走不到，于是每 20ms 刷一条
  `libil2cpp.so not yet loadable`。
  现改为三级降级：`dlopen`+`dlsym` → **内存 ELF 解析**
  （`dl_iterate_phdr` 按 `DT_SONAME` 定位模块，直接读
  `DT_SYMTAB / DT_STRTAB / DT_GNU_HASH`）→ 硬编码 RVA 表。
- 新增日志：`il2cpp: ELF table base=0x… syms=…`、
  `il2cpp: dlopen unavailable, using in-memory ELF symbols`、
  `il2cpp: API resolved via ELF table`。

### 版本
- 工具内版本号同步至 **v1.1.11**（`JNI_OnLoad` 日志 + 设置页）。
- 产物 `loader/out/libadofailoader.so`，sha256
  `eb72a275a26cbf0f79b45725363dd2cdcfef11546e311eb242c726800af06ee0`。

---

## v1.1.10.1（2026-11-15）

### 问题修复
- **游玩中崩溃：`ArgumentException: RenderTextureDesc height must be greater than zero`**
  （报错栈：`CameraFilterPack_Glow_Glow_Color.OnRenderImage` →
  `RenderTexture.GetTemporary` → `ValidateRenderTextureDesc`）。
  - **原因**：游戏内嵌的第三方后处理包 Camera Filter Pack 的特效脚本按
    「相机目标纹理尺寸」申请临时 RT；某一帧目标纹理为 0×0（转场/过场、
    视口尺寸为 0 的那一帧）时请求 0 高度 RT，Unity 直接抛异常带走进程。
  - **修复**：运行时给 `UnityEngine.RenderTexture.GetTemporary` 的**全部 8 个重载**
    套保护（inline hook + 参数透传），把 0/负数宽高钳到 1×1——那一帧只丢一次光晕。
  - 只在值明确非法（`0` 或 `-1…-256`）时改写，像指针的大值原样透传；
    触发时记录日志（前 8 次）：`renderfix: RenderTexture.GetTemporary(0, 1080) -> (1, 1080)`。
- 新增 `loader/src/renderfix.{hpp,cpp}`；`game.cpp` 在 `game_init()` / `game_load_level()`
  中懒初始化安装（幂等 + 2 秒重试节流）。

### 版本
- 工具内版本号同步至 **v1.1.10.1**。

---

## v1.10.0（2026-11-15）（来自协助开发者）

### 新增：ZIP 谱面包导入（解压即玩）
- 文件选择页可直接选中 `.zip` 谱面包，工具在后台线程解压到
  `files/zipcache/import/`，自动挑出包内 `.adofai` 并加载
  （音乐/背景图按谱面所在目录解析）。
  - 包内只有 1 个谱面：解压完成后直接加载；
  - 包内有多个谱面：弹出选择列表（触摸拖动滚动），由玩家点选；
  - 解压带**进度条 + 取消**（显示已完成/总数与当前文件，取消后清理半成品目录）；
  - 失败提示明确：非有效 zip / CRC 校验失败 / 目录不可写 / 包内无谱面 /
    解压体积超 4 GiB 上限；
  - 解压期间关闭加载器，完成后不会擅自切关；重开时再弹窗让玩家选择。
- **实现**：
  - `zipfile.{hpp,cpp}`：基于 bionic zlib 的最小只读 ZIP 解析器
    （中央目录、stored/deflate、CRC-32、64KB 流式分块；拒绝 ZIP64/加密条目；
    数据偏移以本地文件头为准，兼容 data descriptor）。
  - `zipimport.{hpp,cpp}`：解压状态机 + 工作线程（进度/取消/错误码），
    **路径净化**（`\`→`/`、去前导 `/`、丢弃 `.`、拒绝 `..` zip-slip 与盘符/控制字符）、
    跳过 `__MACOSX/` `._*` `Thumbs.db` `desktop.ini`、非 UTF-8 文件名告警、
    总量 4 GiB 预算。
  - `overlay.cpp`：`[压缩包]` 条目与「▶ 解压并加载」按钮、进度/选择弹窗；
    触摸拖动滚动抽成 `child_touch_scroll()` 复用；加载动作统一 `start_level_load()`。
  - 构建脚本加入 `zipfile.cpp`、`zipimport.cpp` 与 `libz.so` 链接。

### 新增：文件删除功能
- 文件选择页选中条目后出现红色「删除」按钮（与「进入目录 / 加载关卡」并排）。
  - 删除前弹**确认对话框**（显示完整路径；目录额外红色警告）；
  - 支持递归删除**目录**（整包移除「谱面+歌曲+背景图」）；
    符号链接只删链接本身；
  - 成功/失败均有双语提示，完成后自动刷新列表。

### 问题修复
- **删除确认对话框「竖排文字」**：ImGui `AlwaysAutoResize` + `TextWrapped`
  的循环布局陷阱（窗口按内容算宽、换行又按窗口宽度）→ 首帧宽度过窄后无法恢复。
  修复：加 `SetNextWindowSizeConstraints()` 约束最小宽度。
- **谱面选择加二次确认**：压缩包内有多个谱面时，点 `.adofai` 不再直接进关卡，
  而是切到确认页（显示谱面名 + 解压后完整路径，「取消」/「▶ 加载关卡」）。
  实现为同一对话框内两步切换（列表页/确认页），避免 ImGui popup 嵌套关闭外层列表。

### 测试
- 新增 `tests/zip_test.sh`（配合 `test4_zip.cpp` / `test5_zipimport.cpp`）：
  覆盖 deflate/stored/多谱面排序/`__MACOSX` 跳过/zip-slip 拦截/绝对路径/
  无谱面/损坏包 CRC 失败共 21 项断言；解压歌曲与原文件逐字节一致。
- 原有 hook 引擎与输入管线测试（t1 / t3）全部通过。

### 版本
- 工具内版本号同步至 **v1.10.0**（JNI_OnLoad 日志 + 设置页）。

---

## v1.1.9（2026-10-18）

### 问题修复
- **打完关卡 / 退出时跳 scnCLS 报错（彻底解决）**：
  通过 PC 端反编译代码定位：`scrController.QuitToMainMenu()` 的自定义关卡分支
  写死 `GCS.sceneToLoad = "scnCLS"`（PC 选关场景，移动端 build 里不存在）；
  `Portal.CustomLevelsScene` 与 `LoadAndPlayLevel` 的加载失败兜底同样写死。
  Unity 在 SceneManager.LoadScene 内部抛 ArgumentException → 弹错误框/黑屏。
  修复：hook `SceneManager` 的 5 个按名加载重载
  （LoadScene(string) / (string,mode) / (string,params) /
  LoadSceneAsync(string) / (string,params)），目标名等于 scnCLS
  （大小写不敏感）时改道 **`ADOBase.GoToLevelSelect()`** ——
  游戏自己的回主菜单（内部 `DOTween.KillAll(); LoadScene(GCNS.sceneLevelSelect)`，
  安卓上 GCNS.sceneLevelSelect 已被 ADOStartup 改写为 `scnMobileMenu`），
  用游戏自己的场景名，不需要我们构造 managed string，最稳。
  日志：`game: scnCLS intercepted -> ADOBase.GoToLevelSelect()`。

### 版本
- 工具内版本号同步至 **v1.1.9**（JNI_OnLoad 日志 + 设置页）。

---

## v1.1.8（2026-10-03）

### 问题修复
- **部分用户第二次进游戏悬浮按钮消失**（日志一切正常）：
  ① GL 上下文隔离逻辑只捕获"首个上下文"，若游戏在第二次启动时重建了
  EGL 上下文（部分设备的启动流程如此），后续所有帧被放行跳过 →
  悬浮按钮永远不绘制。修复：上下文被跳过超过 120 帧（约 2 秒）后
  **自动重捕获新上下文**（日志打印 `main GL context re-captured`）。
  ② 按钮矩形兜底：若矩形完全跑到屏幕外（坐标异常/环境变化），
  自动重置为默认位置。
- **部分设备仍有中文/日语显示 ?**（动态文本，如文件名）：
  ① 内嵌字体升级为**全 CJK 字符集**（41248 字：CJK 统一表意
  0x4E00-0x9FFF + 扩展 A + 假名 + 韩文音节 + 全角符号，8.13MB）——
  中文（含生僻/繁体）、日语、韩文全部内嵌渲染，不再依赖系统字体；
  ② 保留系统字体目录扫描作为超出全集范围的符号兜底。
- **换包名后无本地日志**：日志目录的 mkdir 不递归，重命名包名的
  /Android/data/<pkg> 父目录不存在导致创建失败。修复：**逐级创建目录**。

### 版本
- 工具内版本号同步至 **v1.1.8**（JNI_OnLoad 日志 + 设置页）。

---

## EMA v0.1.1（2026-08-24）（测试性已废弃项目）

### 问题修复
- **单独启动崩溃**：overlay_gl_init 遗漏 `ImGui_ImplOpenGL3_Init()`，
  NewFrame 断言崩溃 → 已补上。
- **双装崩溃**：加载器与 EMA 同时 hook UnityEngine.Input（同址双重 hook
  导致 mousePosition 递归，152 帧）→ 加载器被 EMA 托管时**跳过输入 hook**，
  由 EMA 转发触摸。

### 整合（工具箱托管加载器）
- 加载器：移除悬浮球（改由工具箱打开）；导出 loader_open_ui /
  loader_ui_open / loader_feed_im_touch 三个接口；被托管时跳过输入 hook。
- EMA：第三方工具页点「移动端铺面加载器」→ 关闭 EMA 窗口并打开加载器
  UI（一次只开一个界面）；触摸转发给加载器；加载器关闭后自动回到 EMA
  窗口；任一界面打开时屏蔽游戏输入。
- EMA 悬浮球：改为圆形悬浮球（88×88×scale，双缩脲紫），
  **预留 SVG logo 绘制空位**（overlay.cpp 中标注位置，后续粘贴 logo 代码），
  靠边自动隐藏。

---

## EMA v0.1.0（2026-08-24，ExtraMobileadofai 工具箱）（测试性已废弃项目）

### 概览
- 名称：ExtraMobileadofai (EMA)——工具内仅显示英文名。
- 安装方式与铺面加载器一致（dex 植入 loadLibrary，库名 **extramobileadofai**）。
- 四页界面：功能 / 第三方工具 / 设置 / 关于。

### 功能页（胶囊开关）
- 返回主页面（按钮，干净退出到移动端主页）
- 启用工具端异步（实验性）→ RDC.useAsyncInput
- 启用判定选择 → DetermineDifficultyUIMode 强制 ShowAll
- 启用不败模式 → GCS.useNoFail + scrController.noFail
- 启用PC端判定 → get_isMobile 覆盖为 false
- 启用原生帧率显示 → GCS.showFPS
- 启用调试模式 → RDC.debug
- 启用开发者模式 → get_isDev 覆盖（不建议对玩家开放）
- 启用无UI模式 → RDC.noHud
- 启用旧版本自动播放 → RDC.useOldAuto
- 启用愚人节反转 → GCS.FOOL_SWIRL
- 启用愚人节模式 → IsAprilFools 覆盖
- 启用新春模式 → IsCNY 覆盖
- 启用万圣节模式 → IsHalloweenWeek 覆盖

### 第三方工具页
- 移动端铺面加载器（按钮 → dlopen libadofailoader.so）
- 模组加载器（预留，禁用状态）

### 设置页
- 语言（中文/English，修改后同步到铺面加载器的 ini）
- 主题（暗色/亮色，双缩脲紫）
- 清理日志（与加载器共用同一日志文件 files/log/adofailoader.log）

### 关于页
- 项目名 ExtraMobileadofai (EMA) + 双语介绍
- 版本 v0.1.0
- 哔哩哔哩按钮（https://b23.tv/MkrcK9r）
- GitHub 按钮（https://github.com/Harrot114514/ADOFAI-ExtraMobileadofai）

---

## v1.1.7（2026-08-22）

### 修改
- **页面重组**：设置页的游戏相关部分（不败模式、返回主页面）整合到独立
  「▣ 游戏」页；页签变为三个：文件选择 / 游戏 / 设置。
- **返回主页面按钮**：去掉醒目红色，改用主题默认按钮样式（非危险操作）。
- **日志清理**：设置页新增「清理日志」按钮，删除
  files/log/adofailoader.log（下一条日志自动重建）。

### 问题修复
- **清理日志后游戏卡死**：log_clear 持锁期间调用 LOGI（log_line 再次锁同一
  mutex）导致死锁 → 改为先释放锁再写日志。
- **部分中文显示 ??**：两处修复：① 字体魔数校验的 TTC 偏移读取错误
  （读了 numFonts 字段，正确偏移在 hdr[12..15]）→ 误拒正常字体 → 已修正；
  ② **重新生成内嵌字体子集**——v1.1.5+ 新增的 UI 字符串（游戏/清理日志/
  返回主页面等）此前未进子集，设备无可用系统字体时显示 ?；
  同时扩充系统字体候选路径（OnePlus/ColorOS 的 OPPOSans、HarmonyOS、
  DroidSansFallbackFull 等）。
- **游戏数据目录不再硬编码**：包名从 /proc/self/cmdline 动态获取
  （进程名 = 包名），默认目录/日志路径/设置文件路径全部运行时解析；
  游戏换包名后工具无需改动即可工作。

### 版本
- 工具内版本号同步至 **v1.1.7**（JNI_OnLoad 日志 + 设置页）。

---

## v1.1.6（2026-08-22）

### 问题修复
- **部分设备启动崩溃（stbtt 字体解析断言）**：测试反馈 OnePlus/Android 16
  设备上 `stbtt_InitFont(): failed to parse FontData` 崩溃（imgui_draw.cpp:4729
  断言 → SIGABRT）。根因：部分 OEM 设备的系统字体
  NotoSansCJK-Regular.ttc 为 CFF/OTTO 轮廓格式，stb_truetype 无法解析。
  修复：加载系统字体前**校验字体文件魔数**——仅接受 TTF(0x00010000) 或
  TTC(ttcf) 内首个字体为 TrueType 的文件，不支持的直接跳过
  （内嵌字体子集兜底，UI 不受影响，仅文件名中文可能回退为 ?）。

### 版本
- 工具内版本号同步至 **v1.1.6**（JNI_OnLoad 日志 + 设置页）。

---

## v1.1.5（2026-08-22）

### 问题修复
- **暂停菜单退出崩溃**：游戏 PC 遗留退出路径把 `&局部字符串`（栈指针）传给
  引擎字符串函数导致崩溃（字符串比较/场景名污染同族问题）。最终方案：
  **放弃修补游戏退出路径**，改为工具内自建「返回主页面」按钮（设置页，
  红色按钮）——走我们自己的干净退出：清空 customLevelPaths/internalLevelName
  后直接 `SceneManager.LoadScene("scnMobileMenu")`，完全绕开游戏的 bug 路径。
  同时移除之前尝试的 scnCLS 重定向 hook 与字符串比较 hook。
- **开关微调**：缩小至 36×18×scale，标签与开关垂直居中对齐。
- **不败模式启动默认关闭**：设置记忆但不再自动应用，每次启动强制 false。

### 更改
- **移除工具内难度选择器**：难度已 ShowAll（右下角指示器全显示），
  工具里的难度选择失去意义（底层 GCS.difficulty 接口保留备用）。

### 版本
- 工具内版本号同步至 **v1.1.5**（JNI_OnLoad 日志 + 设置页）。

---

## v1.1.4（2026-08-22）

### 问题修复
- **开关大小修改**：手机设置风格开关缩小（42×22×scale，原 56×30）。

### 新增
- **显示自定义关卡难度指示器**：hook `DetermineDifficultyUIMode(highestBPM)`，
  自定义关卡挂起时强制返回 **ShowAll** → 游戏右下角出现难度指示器
  （移动版默认跳过的 PC 行为）。
- **暂停菜单设置按钮修复**：hook `SceneManager.LoadScene(string)` 与
  `LoadScene(string, LoadSceneMode)`——任何尝试加载 `scnCLS`（PC 选关场景，
  移动版不含）的调用自动改道 `scnMobileMenu`（移动端主页），
  修复点击设置按钮报错并卡黑屏加载的问题。

---

## v1.1.3（2026-08-22）

### 修改
- **手机设置风格开关**：自绘滑动胶囊开关控件（ToggleSwitch），替换原来的
  Selectable 开关：
  - 开启：双缩脲紫轨道（#8C5CB5）+ 白色滑块；关闭：深色主题=深灰 /
    亮色主题=浅灰轨道；悬停时轨道提亮
  - 应用于「不败模式 (No Fail)」与「仅显示关卡文件」两个开关
  - 尺寸随屏幕缩放（56×30×scale），触摸友好；状态持久化与游戏侧应用逻辑不变
- **libTool 共存**：明确搁置。GL 上下文隔离已实现并保留（只在 Unity 主上下文
  渲染，检测到 libTool 输出 coexistence 日志），但实测双装仍会闪退，
  现版本不再追求共存（待后续提供崩溃日志再排查）。

---

## v1.1.2（2026-08-22）

### 问题修复
- **官方关卡歌曲**：移除 ReloadSongCo 内三个无条件补丁（强制自定义分支/异常出口/回边）——
  它们会把官方关卡的内置歌曲路径也改坏。自定义关卡改由条件性
  get_isInternalLevel hook 处理，官方关卡路径完全不动。
- **谷歌校验**：配合 RemoveVerification.md（PairIP 许可证 SDK 两处 smali 修改）。
- **APKVISION 站打包版**：其注入的 libAPKVISION.so（反篡改库）与本工具不兼容，
  安装时删除该 lib（install.txt 已注明）。
- **尝试与原 libTool 共存闪退**：eglSwapBuffers hook 增加 **GL 上下文隔离**—— 但是失败
  只在 Unity 主上下文渲染，libTool 的 SurfaceView 上下文直接放行；
  检测到 libTool 时日志标记 coexistence mode。
- **adofai 过滤框选修复**：从文件页移到「▣ 设置」页，改为 Selectable 开关样式。

### 新增
- **悬浮球贴边隐藏**：拖动靠近屏幕左/右边缘松手 → 自动像悬浮球一样隐藏
  （露出 1/4），点击露出部分可再拖出（宿主机测试已覆盖）。
- **难度选择**：GCS.difficulty（宽 Lenient / 普通 Normal / 严 Strict），
  设置页选择，主线程应用，持久化。（注：右下角不会显示）
- **不败模式开关**：GCS.useNoFail + scrController.noFail 同步写入（游戏中
  bool），设置页开关，持久化。
- **文件日志**：日志输出到 files/log/adofailoader.log（追加），
  与 logcat 双写；分级 [I]/[W]/[E]（LOGI/LOGW/LOGE）。
- **UI 开关**：设置页新增「游戏选项」与「文件选择器」分组
  （不败模式、难度、仅显示关卡文件）。

---

## v1.0 正式版（2026-08-21）

### 功能
- 悬浮按钮「加载关卡」：点击打开加载器、按住拖动位置；游戏中打开自动暂停、关闭自动恢复
- 文件选择器：默认目录为游戏数据目录；路径跳转（上一级 / 游戏数据目录 / /sdcard / 根目录）；
  触摸滑动 + 滚动条 + ▲▼ 按钮；「仅显示关卡文件」过滤
- 关卡加载：完整加载 .adofai 铺面（轨道 + 音乐 + 背景图）
- 设置页：语言（中文 / English）、主题（暗色 / 亮色，双缩脲紫强调色），持久化到 files/adofai_loader.ini
- 窗口可拖动、字体按屏幕自动缩放

### 相对测试版的清理
- 移除全部诊断日志与纯诊断钩子（异常探针、字典探针、限频计数器等）
- 保留功能性修复与安全保险丝（字符串长度钳制、路径替换、GC 锚点）
- 版本号从 v2.x 重置为 v1.0

---

## 版本历史（逐版本试错记录）

### v1.0（开发初版）
hook 引擎（短补丁 + 就近页）、EGL 钩子 + ImGui GLES3 注入、文件选择器、
关卡加载管线（GCS 静态字段 + LoadCustomLevel）、悬浮按钮、暂停/恢复、主题框架。
- 首测即崩：dlopen 找不到 `__assert_fail`（musl libc++abi.a 引用的 glibc 符号，bionic 无）
  → shims.cpp 本地定义；库更名 libTool.so → **libadofailoader.so**

### v1.1
- il2cpp 导出符号全部"缺失"：System.loadLibrary 以 RTLD_LOCAL 加载 libil2cpp，
  dlsym(RTLD_DEFAULT) 不可见 → dlopen(RTLD_NOLOAD) 句柄解析 + RTLD_DEFAULT + RVA 表三级兜底
- bootstrap 过早调用 il2cpp（thread_attach）崩溃 → 全部 il2cpp 调用改为**懒初始化**
  （主线程首次输入轮询时执行）

### v1.2
- hook 目标地址错误（`0xffffffffe...` 假地址）→ 根因：find_module_base 64 位基址截断进
  32 位 int；修复：uint64_t 全程传递 → 按钮终于可点
- 悬浮按钮支持拖动（12px 阈值区分点击/拖动）、屏幕边缘钳制
- 去掉「♪」符号；主色改柔和暖沙色

### v1.3
- 打开文件选择器即崩：il2cpp 的 Vector3（12 字节 HFA）走 **s0/s1/s2 浮点寄存器返回**，
  不是 sret → hook 改为返回 Vec3 结构体（clang ABI 与 il2cpp 逐位一致）

### v1.4
- value_box 崩溃（GC 写屏障垃圾指针）→ LoadCustomLevel 改为**函数指针直调**
  （签名反汇编验证：this, string, string, bool-in-w3）
- 字体加大（fb_h/36）；主窗口可拖动；新增亮色主题；强调色改**双缩脲紫**

### v1.5
- 自定义路径走进"内置关卡"分支 → Split 崩溃：get_isInternalLevel()==(internalLevelName!=null)，
  游戏管线内部反复回写该字段 → hook 三个加载入口强制清空 + 路径兜底
- 新增设置页（语言 + 主题）

### v1.6
- 存档系统 null 崩溃（GDMiniJSON 序列化 null）→ internalLevelName = 关卡路径（非 null）
- 配套 hook `get_isInternalLevel`：customLevelPaths 非空时强制返回 false（中和所有内置分支）
- ArgumentNullException("key")：WorldData.dict[null]（PC 遗留）→ 见 v2.0

### v1.7
- 限频调用者日志（每秒 1 条 + 调用地址），用于定位循环

### v1.8
- 歌曲协程死循环（误判见 v2.13）→ 当时方案：currentSongKey 补齐（len=32）
  + ReloadSongCo 回边补丁 + MoveNext 节流阀

### v1.9
- 字典共享泛型探针（get_Item/Add null-key 检测），定位到 get_isDLCLevel 抛异常

### v2.0
- hook get_isDLCLevel / get_isBossLevel / get_isCLSBossLevel：
  自定义关卡挂起时直接返回 false（自定义关卡非 DLC/Boss，语义正确）

### v2.1
- 循环回边补丁（0x252d41c `b 0x252cf14` → 出口）+ MoveNext 节流阀

### v2.2
- MoveNext 入口速率诊断 → 发现"MoveNext 从未被调用但函数中段在跑"的矛盾

### v2.3
- 状态机外科手术补丁：入口分派→return、get_isInternalLevel 调用点→恒 false、
  异常抛出点→干净返回

### v2.4
- 异常出口补丁 + currentSongKey 手动写入加 GC 锚点

### v2.5
- 诊断探针三件套：raise 助手、string_new_size、GC 分配器
  → 抓到 `GC alloc(0xffffffffced818ae) -> NULL`（垃圾尺寸）

### v2.6
- 字符串长度保险丝：>1MB 钳制 → **误伤**（游戏启动时合法的 105 万字符大字符串被钳坏）

### v2.7
- 保险丝修正：只钳制负长度（真正的垃圾长度是负数）

### v2.8
- 跳过 ReloadSong/ReloadCustomSounds（静音加载过渡版）

### v2.9
- Concat4 探针 → caller 定位到 TextureManager.LoadTexture

### v2.10
- Concat 日志带模块基址（跨会话可换算 caller RVA）

### v2.11
- LoadTexture/LoadNewSprite 路径校验守卫（坏路径跳过）

### v2.12
- **发现 il2cpp codegen bug**：Concat4 收到**栈地址**（&局部字符串变量而非字符串本身）
  → 栈形参数修复（先替换为空串）

### v2.13
- **音乐恢复**：拆除 v2.1-2.8 的过激补丁（x8560"循环"实为 Play 逐地板正常循环；
  "OOM"实为 codegen bug 传栈指针所致）→ 音乐正常

### v2.14
- 栈形参数改为**解引用**取出真字符串（堆范围 + 长度校验，失败换空串）

### v2.15
- 修复覆盖全部 Concat 重载（2/3/4 参数版）

### v2.16
- LoadTexture 加载路径内容日志 + UpdateBackgroundSprites 调用日志

### v2.17
- LoadTexture 返回值/状态日志 → `result=0x0 status=6`（MissingFile）

### v2.18
- Split(char) 同族栈参数 bug 修复

### v2.19
- RDFile.Exists/ReadAllBytes 路径替换窗口（LoadTexture 执行期间换回正确路径）

### v2.20
- 替换触发日志 → 发现 Exists 钩子**从未被调用**（流程根本没走到文件读取）

### v2.21
- NOP "Exists 失败"分支 → 无效（流程仍不经过）

### v2.22
- raise 探针无条件日志 → 无异常抛出（排除异常路径）

### v2.23
- 跳过"精灵定义查找"分支（0x229f0a8 → 文件路径）
  → 背景能加载但地板精灵注册表被跳过 → OverflowException 铺面失败 → **回滚**

### v2.24
- 新方案：LoadTexture/LoadNewSprite 执行期间**临时置空** internalLevelName
  （仅对 '/' 开头的真实文件路径），返回后恢复——游戏走 PC 自定义关卡的纯文件路径

### v2.25
- 窗口验证日志 → `verify=0x72942c1b38`（**置空根本没生效**！）

### v2.26 ✅
- **发现 GC 写屏障 NULL 语义坑**：il2cpp_field_static_set_value 对 NULL 的处理错误，
  把 &局部变量（而非 null）写进字段（也解释了 v1.5 时代"清了却没用"的旧谜团）
- 修复：NULL 写入无屏障需求 → **原生直写静态槽**
  （Il2CppClass.static_fields@0xB8 + 字段偏移 0x80），恢复时原生写回 + GC 锚点
- **结果**：`LoadTexture result=0x... status=0` → 铺面 + 音乐 + 背景全部正常 ✅

### v1.0 正式版
- 清理全部诊断代码；版本重置；文档整理（install.txt / README.md / 更新日志.md）

---
## 轮次

### 第 1 轮：dlopen 符号缺失 → 秒崩
- **现象**：注入即崩，`UnsatisfiedLinkError: cannot locate symbol "__assert_fail"`
- **根因**：静态链接的 musl 版 libc++abi.a 引用 glibc 专有符号 `__assert_fail`，bionic libc 无此符号
- **修复**：shims.cpp 本地定义 `__assert_fail`（日志 + abort）
- **附带**：库更名 libTool.so → **libadofailoader.so**（dex 植入 "adofailoader"）

### 第 2 轮：il2cpp 导出符号全部"缺失"
- **现象**：`il2cpp: missing symbol il2cpp_domain_get ...` 全部失败
- **根因**：Unity 用 System.loadLibrary（RTLD_LOCAL）加载 libil2cpp，符号不在全局作用域，
  bionic 的 dlsym(RTLD_DEFAULT) 找不到
- **修复**：dlopen(RTLD_NOLOAD) 取库句柄 → dlsym(句柄)；兜底 1：RTLD_DEFAULT；
  兜底 2：硬编码导出表 RVA + 基址

### 第 3 轮：bootstrap 过早调用 il2cpp → 空指针崩溃
- **现象**：`API resolved` 后立即 SIGSEGV（fault addr 0x135，il2cpp Thread::Attach 内部）
- **根因**：il2cpp 运行时尚未初始化就调 thread_attach / domain 查询
- **修复**：引导线程只做 dlsym + 装 hook；所有 il2cpp 调用改为**懒初始化**
  （主线程首次输入轮询时执行——托管代码能跑 = 运行时必然就绪）

### 第 4 轮：hook 目标地址错误 → 按钮点不动
- **现象**：`hook: no near page for 0xffffffffe8c7ad44`（假地址）
- **根因**：find_module_base 把 64 位基址截断存入 32 位 int，符号扩展出假地址
  （该设备 libil2cpp 基址第 31 位恰为 1）
- **修复**：全程 uint64_t 传递

### 第 5 轮：get_mousePosition 返回约定错误 → 开窗即崩
- **现象**：打开文件选择器 2 秒内崩溃（hk_get_mousePosition_c+60，fault 0x8）
- **根因**：il2cpp 的 Vector3（12 字节 HFA）按 AAPCS64 走 **s0/s1/s2 浮点寄存器返回**，
  不是 sret（x8）——GetTouch（68 字节）才走 sret
- **修复**：hook 改为返回 Vec3 结构体，clang 编译产物与 il2cpp 约定逐位一致

### 第 6 轮：il2cpp_value_box 崩溃
- **现象**：game_load_level+276（value_box 调用点）→ GC 写屏障垃圾指针
- **根因**：此 ROM 的 il2cpp 装箱路径不可靠
- **修复**：LoadCustomLevel 改为**函数指针直调**（签名自反汇编验证：this, string, string, bool-in-w3）

### 第 7 轮：关卡路径走进"内置关卡"分支 → Split 崩溃
- **现象**：加载后 2 秒崩于 string.Split（长度 8626 的假字符串扫描越界）
- **根因**：`get_isInternalLevel() == (GCS.internalLevelName != null)`；
  游戏加载管线内部反复回写该字段 → 自定义路径进入 PC 内置分支
- **修复**：hook 三个加载入口（LoadAndPlayLevel / scnGame.LoadLevel / LevelData.LoadLevel）
  强制清空 + 路径兜底替换

### 第 8 轮：ArgumentNullException("key")
- **现象**：`WorldData.dict[scrController.currentWorldString]`，移动端该字段为 null
- **根因**：get_isDLCLevel / get_isBossLevel / get_isCLSBossLevel 的 PC 遗留字典查询
- **修复**：hook 三个 getter，自定义关卡挂起时直接返回 false（语义正确：自定义关卡非 DLC/Boss）

### 第 9 轮："x8560 循环"谜团（含误判与纠正）
- **现象**：get_isInternalLevel 每秒被调 8560 次，随后 OOM 式崩溃
- **误判**：曾认为是 ReloadSongCo 协程死循环（加了循环回边补丁、MoveNext 节流阀、
  状态机"外科手术"补丁、甚至跳过整个歌曲加载）
- **真相**：① x8560 = `scnGame.Play` 逐地板应用事件的**正常循环**（850 地板 × ~10 次）；
  ② "OOM" = 垃圾尺寸其实是 **il2cpp codegen bug**（见第 11 轮）传栈指针导致的
- **纠正**：v2.13 拆除了所有过激补丁，恢复歌曲加载（音乐正常）

### 第 10 轮：存档系统 null 值崩溃
- **现象**：PlayerPrefsJson.Save → GDMiniJSON 序列化 null → GC 屏障崩溃
- **根因**：internalLevelName = null 被游戏存进存档
- **修复**：internalLevelName = 关卡路径（非 null），配套 get_isInternalLevel 强制 false
  中和所有内置分支

### 第 11 轮：il2cpp codegen bug——"栈指针当字符串传参"
- **现象**：Concat4 收到栈地址（0x7292... 与传入路径相同的栈指针）→ 读长度垃圾 → 崩溃
- **根因**：TextureManager.LoadTexture 内部 `Concat(&局部字符串变量, ...)`——
  传了"字符串变量的地址"而非字符串本身（此 il2cpp 构建的代码生成缺陷）
- **修复**：hook Concat 2/3/4 参数版 + Split，栈形参数**解引用**取出真字符串
  （堆范围校验 + 长度合法性校验，失败则替换为空串）

### 第 12 轮：背景图 MissingFile 之谜
- **现象**：LoadTexture 收到正确路径，返回 status=6（MissingFile），且从不调用文件读取
- **根因**：LoadTexture 内部有 PC 专用"精灵定义反序列化"路径：
  `Concat(静态串, internalLevelName.Split('-')[0], ...)` → JSON 反序列化 → 查找失败即返回
- **试错**：① 路径替换窗口（Exists/ReadAllBytes 替换成正确路径）→ 无效（流程根本没走到）；
  ② NOP "Exists 失败"分支 → 无效；③ **跳过查找分支** → 背景能加载但地板精灵注册表被跳
  → OverflowException 铺面加载失败（**此路不通，回滚**）

### 第 13 轮：GC 写屏障的 NULL 语义坑（最终钥匙）
- **现象**：临时置空 internalLevelName 后回读 verify≠null，字段里是栈地址
- **根因**：`il2cpp_field_static_set_value` 的写屏障对 NULL 处理错误——
  把 **&局部变量**（而非 null）写进字段（也解释了第 7 轮"清了却没用"的旧谜团）
- **修复**：NULL 写入不需要 GC 屏障 → **原生直写静态槽**
  （Il2CppClass.static_fields@0xB8 + 字段偏移 0x80），恢复时原生写回 + GC 锚点

### 第 14 轮：背景图加载成功 ✅
- **方案**：LoadTexture/LoadNewSprite 执行期间**临时置空** internalLevelName
  （仅对 '/' 开头的真实文件路径；地板等内部资源路径不受影响），
  返回后恢复——游戏走 PC 自定义关卡的纯文件路径
- **结果**：`LoadTexture result=0x... status=0`，铺面 + 音乐 + 背景全部正常

---

## 附带 UI 迭代记录
- 字体：fb_h/60 → fb_h/42 → fb_h/36（最终 1080p 约 30px，可随屏缩放）
- 悬浮按钮：点击打开 → 增加拖拽（12px 阈值区分点击/拖动）、屏幕边缘钳制
- 文件列表：拖动滚动 → 恢复滚动条 + 无阈值即时拖动 + ▲▼ 按钮
- 主题：暖沙色 → **双缩脲紫**（暗色全面紫色化）；新增亮色主题；修复主题持久化时机
- 新增设置页（文件/设置双页签）：语言 + 主题
- 主窗口支持标题栏拖动

## 关键知识沉淀（试错中最有价值的发现）

1. **bionic 无 `__assert_fail`**：musl 静态库交叉链接 Android 的经典坑
2. **RTLD_LOCAL 符号隔离**：System.loadLibrary 的库必须用句柄 dlsym
3. **il2cpp 小结构体返回约定**：HFA（≤16 字节同质浮点聚合）走 s0-s3，大结构体走 sret(x8)
4. **il2cpp 运行时初始化时序**：托管代码能执行 = 运行时就绪（懒初始化的安全性依据）
5. **il2cpp 泛型共享**：字典等共享代码被 Il2CppDumper 误标注（如"WeightedEase"）
6. **GC 写屏障 NULL 语义**：field_static_set_value(NULL) 会写入 &局部变量——置空必须原生直写
7. **codegen bug（栈指针传参）**：Concat/Split 收到栈地址——检测方法：参数值落在
   SP±8MB 内 + 解引用后堆范围校验
8. **误判教训**：性能型刷屏未必是死循环（逐地板循环）；垃圾值未必是 OOM（可能是栈指针）
9. **PC 遗留代码三处**：内置关卡分支、WorldData 字典空键、LoadTexture 精灵定义反序列化

## 遗留说明
- 背景图依赖关卡目录内同名文件（.adofai 与歌曲/图片必须同目录）
- 全部 RVA 基于游戏 v3.3.1；游戏更新需重新核对地址
