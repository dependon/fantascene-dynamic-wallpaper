# 全功能 AppImage：构建与验证说明（fantascene-dynamic-wallpaper）

> 产物：`appimage/fantascene-2.1.7-19-full-x86_64.AppImage`
> 大小：244,648,440 B（233 MB）
> SHA256：`87a6124d8b32560dd54197515531687031593bd89b35339ff179a93165d65f5e`
> 源码：<https://gitee.com/liuminghang/fantascene-dynamic-wallpaper> 最新 `01c4cc362ca`（2.1.7-19）
> 验证日期：2026-12-24（真实 CentOS 7 GNOME 桌面 + 4 个干净发行版容器）

## 1. 与本地安装版对齐的功能

| 功能 | 状态 | 说明 |
|---|---|---|
| 视频壁纸（mp4/y4m…） | ✅ | 内置 `normal/normal.mp4`（h264 1920x1080）+ mpv 0.42 / FFmpeg 7.1.2 |
| PNG / APNG / GIF 图片壁纸 | ✅ | FFmpeg 已重编开启 `png,apng,gif` 解码、`png,ppm` 编码 |
| 网页壁纸（HTML，QtWebEngine） | ✅ | 官方 Qt 6.8.3 `QtWebEngineCore/Widgets/Quick` + `QtWebEngineProcess` + ICU/PAK 资源 |
| Qt SVG 插件 | ✅ | `imageformats/libqsvg.so`、`iconengines/libqsvgicon.so`、`libQt6Svg.so.6`（界面图标与 SVG 图片读取） |
| 中文界面 | ✅ | 29 个 `.qm`（由最新 TS 编译）+ `zh_CN.UTF-8` locale + 文泉驿微米黑；托盘菜单/主窗口全中文 |
| 图表（QtCharts）、QtQuick/QML、Multimedia | ✅ | 随官方 Qt 6.8.3 全量打包 |
| 缩略图 `ffmpeg` | ✅ | `usr/bin/ffmpeg` shim：经包内 loader 调 mpv 输出 PPM |
| 自包含运行时 | ✅ | 包内 glibc 2.28 loader、Mesa 23.1.4 swrast/GLVND、libudev、NSS 等；C7（glibc 2.17）可用 |

## 2. 包内关键路径

```
AppRun                          统一入口（环境变量、locale/fonts、loader 启动）
usr/bin/fantascene-dynamic-wallpaper
usr/bin/fs-loader               loader 的副本（修正 applicationDirPath，见 §5）
usr/bin/mpv  usr/bin/ffmpeg  usr/bin/qt.conf
usr/bin/translations/*.qm       29 个翻译
usr/lib/ld-linux-x86-64.so.2    glibc 2.28 loader
usr/lib/libQt6*.so*             Qt 6.8.3（WebEngine/Svg/Charts/Quick/Qml/Multimedia…）
usr/lib/libav*.so* / libsw*     FFmpeg 7.1.2（含 PNG 解码，来自 /opt/fsenv）
usr/lib/libGLX_mesa.so.0 libEGL_mesa.so.0 libglapi.so.0 libGLESv1_CM.so.1 libGLESv2.so.2 libudev.so.1
usr/lib/dri/{swrast_dri.so,kms_swrast_dri.so}
usr/lib/locale/zh_CN.utf8  usr/lib/locale/C.utf8  usr/lib/locale/en_US.utf8
usr/libexec/QtWebEngineProcess（wrapper） QtWebEngineProcess.real（PT_INTERP=/tmp/.fsrt/ld.so）
usr/resources/{icudtl.dat,qtwebengine_resources*.pak,qtwebengine_devtools_resources.pak,v8_context_snapshot.bin}
usr/plugins/{platforms,imageformats,iconengines,xcbglintegrations,...}
usr/share/fonts/wqy-microhei.ttc
usr/share/fantascene-dynamic-wallpaper/{normal/normal.mp4,normal/touming.png,...}
```

## 3. 重新构建（4 步，全部可重放；或一键脚本）

> 纯脚本方案目录：`fantascene-c7/appimage打包方案/`（仅 `.sh/.py` 编译、组装、打包、验收脚本，不含 ffmpeg/WebEngine 等二进制组件）。
> **操作手册见同目录 `打包文档.md`**（环境、脚本职责、一键/分步打包、门禁、验收 case 与排障）。
> 虚拟机一键重建：`bash ~/fantascene-build/appimage打包方案/build_all.sh`（拉最新代码 → r8build 编译 → 组装 → 打包 → 真桌面 75 项验收）。

虚拟机 `lmh@192.168.240.145`，路径 `~/fantascene-build`。

```bash
# 1) r8build 容器内：用官方 Qt 6.8.3 编译 Gitee 最新源码（含 USE_WEBENGINE / USE_CHARTS）
sudo -n ~/fantascene-build/r8/scripts/r8docker exec r8build bash /work/scripts/build_r8_full_app.sh
# 2) （仅当需要改 FFmpeg 解码器时，C7 上）重编 /opt/fsenv FFmpeg 并开启 png/apng/gif
bash ~/scripts/s103_ffmpeg_png.sh
# 3) r8build 容器内：组装 AppDir（Qt/FFmpeg/mpv/插件/翻译/locale/字体/glibc/Mesa/libudev，含闭包与断言）
sudo -n ~/fantascene-build/r8/scripts/r8docker exec r8build bash /work/scripts/assemble_r8full.sh
# 4) C7 宿主机：打 AppImage 并解包自检（.qm=29、zh_CN、字体、WebEngine/Charts、PNG 解码、PT_INTERP、unresolved=0）
bash ~/fantascene-build/scripts/build_appimage_r8full.sh
```

脚本位置：本地 `fantascene-c7/r8_build/`（`build_r8_full_app.sh`、`assemble_r8full.sh`、`build_appimage_r8full.sh`、`patch_interp.py`、`patch_fantascene_appimage.py`），虚拟机 `/work/scripts/`（= `~/fantascene-build/r8/scripts/`）与 `~/fantascene-build/scripts/`。

## 4. 测试方法与用例

### 4.1 一键回归（真实 CentOS 7 GNOME 桌面）

```bash
bash ~/fantascene-build/scripts/verify_full_cases.sh [AppImage路径]
```

- 输出：`~/fantascene-build/logs/verify-full-cases/run.log` + 截图/日志/资源
- 退出码：`0` 全通过；非 0 为失败用例数；结束自动停应用并还原 `config.ini` / `fantascene.db`
- 用例共 **75 项** 当前全部 PASS：

| 组 | 覆盖内容 |
|---|---|
| S01–S27 | 解包；app/fs-loader/loader/qt.conf/ffmpeg/mpv；NEEDED（WebEngineCore/Widgets、Charts、Multimedia、Widgets）；库与插件（SVG/JPEG/GIF、xcb）；`QtWebEngineProcess` wrapper+real 与 PT_INTERP；ICU/PAK；swrast/GLVND Mesa/`libudev`；`29 .qm`+`zh_CN.qm`；`zh_CN.UTF-8`；WQY 字体；内置 `normal/` 资源；mpv `png/apng/gif/rawvideo`；包内 loader 校验 0 未解析依赖 |
| V01–V03 | `svgprobe`（在 r8build 内用 Qt 6.8.3 编译）：`QImageReader` 读 SVG（240x160）+ `QIcon` 加载 SVG 图标 |
| C-default | 空配置 → 内置 `normal.mp4`（h264 1920x1080）全屏、`VO: [libmpv] 1920x1080`、截图 |
| C-video | y4m（rawvideo 320x180）全屏、截图 |
| C-png | `test.png`（1280x720 纯色 255,32,64）→ `Image (png 1280x720)`；截屏中心像素必须等于 `255,32,64` |
| C-html | `test.html`（渐变+中文+动画）→ `WEBENGINE_CHILD_PROCS≥1`（`--webengine-schemes`）、`libQt6WebEngineCore` 已映射、截图 |
| C-ui | 托盘右键菜单截图；左键打开主窗口；窗口标题 `星火壁纸 — fantascene-dynamic-wallpaper`；主窗口截图；日志 `event: "zh_CN"` |
| 通用断言 | 每组：进程存活、WebEngineCore 已映射、无 `Failed to initialize a decoder`、截图非空、`zh_CN` 事件 |

当前记录：`SUMMARY PASS=75 FAIL=0 SKIP=0`、`RESULT=PASS`。

### 4.2 跨发行版冒烟（干净容器，不改目标系统）

```bash
TAG=debian12  IMAGE=debian:12      CLICK_TRAY=1 bash ~/fantascene-build/appimage/verify_full_distro.sh
TAG=ubuntu2204 IMAGE=ubuntu:22.04  CLICK_TRAY=1 bash ~/fantascene-build/appimage/verify_full_distro.sh
TAG=rocky8    IMAGE=rockylinux:8   CLICK_TRAY=1 bash ~/fantascene-build/appimage/verify_full_distro.sh
TAG=c7clean   IMAGE=centos:7       CLICK_TRAY=1 bash ~/fantascene-build/appimage/verify_full_distro.sh
```

每个发行版执行：
- A：`--mpv --version` 与 `--mpv --vd=help`（png/apng/gif/rawvideo/h264 全 YES）
- B：`--mpv` 解码真实 y4m（`VO: [null] 640x360`，rc=0）
- C：`APPIMAGE_EXTRACT_AND_RUN=1` 在真实 GNOME `:0` 上以 HTML 壁纸启动 60s：
  - 全屏桌面窗口 `2358x1278`、`_NET_WM_PID` 属于容器、命令行 `fs-loader → usr/bin/fantascene-dynamic-wallpaper`
  - `MAPS_WEBENGINE=6`、`WEBENGINE_CHILDREN=3`、`/tmp/.fsrt/ld.so` 存在
  - `CLICK_TRAY=1` 后主窗口标题 `星火壁纸 — fantascene-dynamic-wallpaper`
  - `C_RC=124`（存活到超时）；截图 `shots/distro-full-<TAG>.png`

实测结果（2026-12-22，同一 AppImage 244,632,056 B）：

| 发行版 | glibc | A | B | 全屏窗口 | WebEngine 子进程 | 中文主窗口 | 截图 |
|---|---|---|---|---|---|---|---|
| Debian 12 (bookworm) | 2.36 | rc=0 | rc=0 | ✅ | 3 | ✅ 星火壁纸 | `shots/distro-full-debian12.png` |
| Ubuntu 22.04.5 | 2.35 | rc=0 | rc=0 | ✅ | 3 | ✅ 星火壁纸 | `shots/distro-full-ubuntu2204.png` |
| Rocky Linux 8.9 | 2.28 | rc=0 | rc=0 | ✅ | 3 | ✅ 星火壁纸 | `shots/distro-full-rocky8.png` |
| CentOS 7 (clean) | 2.17 | rc=0 | rc=0 | ✅ | 3 | ✅ 星火壁纸 | `shots/distro-full-c7clean.png` |

截图里 Debian 12 最小系统（无 fontconfig 配置、无中文字体、无系统 Mesa）也能完整显示中文主窗口和网页壁纸，证明字体/locale/GL/WebEngine 全部来自包内。

### 4.3 其它脚本

- `verify_full_r8.sh`：早期详细逐项日志版（与 4.1 重叠，保留用于深入查日志）。
- `appimage/verify_v7_distro.sh` 等：仅针对旧 v7（69 MB 无 WebEngine），不要用于 full 版。
- `verify_full_cases.sh` 的用例断言在源码里逐条可读，新增能力时按组追加即可。

## 5. 踩过的坑与修复（避免回归）

| 现象 | 根因 | 修复（已固化在打包脚本/AppRun） |
|---|---|---|
| 界面英文、只有源码内中文 | `ld.so --library-path … app` 启动时 `/proc/self/exe`=loader，Qt `applicationDirPath()` 落到 `usr/lib`，找不到 `translations/*.qm` | 把 loader 复制为 `usr/bin/fs-loader`，AppRun `exec usr/bin/fs-loader … app`；`strace` 可见打开 `usr/bin/translations/…_zh_CN.qm` |
| 网页壁纸无效 | C7 自建 Qt 6.8.5 无 WebEngine，`USE_WEBENGINE` 未定义 | 改在 r8build 用官方 Qt 6.8.3 全量二进制编译 Gitee 最新源码；打包 WebEngine 库/插件/资源/helper |
| PNG 壁纸失败 | 自建 FFmpeg 未开 zlib/png | 重编 FFmpeg 7.1.2 开启 `png,apng,gif`（编码 `png,ppm`），删掉 Qt 自带 `libav*` 避免 ABI 冲突 |
| 默认 `normal.mp4` 找不到 | 代码绝对路径 `/usr/share/...` 与 AppImage 挂载路径不符；资源缺 `normal/` 子目录 | 补丁源码改为 `applicationDirPath()/../share/...`；组装时镜像 `normal/normal.mp4`、`normal/touming.png` |
| 缩略图报 `ffmpeg` 不存在 | AppImage 无 ffmpeg | `usr/bin/ffmpeg` shim 调 mpv 输出 PPM；AppRun 将 `usr/bin` 放 PATH |
| 最小发行版 `Could not initialize GLX` | 只带了 GLVND 分发库（libGL/libGLX/libEGL），缺 Mesa vendor 驱动 | 打包 Rocky 8 `libGLX_mesa.so.0`、`libEGL_mesa.so.0`、`libglapi.so.0`、`libGLESv1_CM.so.1`、`libGLESv2.so.2` + `swrast_dri.so` |
| 最小发行版 WebEngine 启动后进程以 127 退出、strace 见 `SIGTRAP` | Chromium 通过 `dlopen("libudev.so.1")` 加载 udev；loader `--library-path` 覆盖 `LD_LIBRARY_PATH` 且 `--inhibit-cache` 禁用缓存，最小系统无 libudev → `int3` | 包内加入 `usr/lib/libudev.so.1` |
| 托盘图标中文窗口打不开/字体方块 | 目标机无中文字体或 fontconfig 配置 | 包内 WQY 字体 + AppRun 生成独立 `FONTCONFIG_FILE`（含 WQY 目录，`ignore_missing` 引入系统配置）+ `LOCPATH` 自带 `zh_CN.UTF-8` |
| `libQt6Quick3DSpatialAudio.so` 未解析依赖 | Qt 包内该库依赖缺失的 Quick3D | 组装时删除未使用的该库，`UNRESOLVED_FILES=0` |

## 6. 已知边界

- **SVG 作为壁纸**：上游把除 HTML 外的文件交给 mpv 播放，FFmpeg 没有 SVG 解码器，mpv 日志 `Failed to initialize a decoder for codec 'svg'`。这是本地安装版同样行为；SVG 仅作为 Qt 图标/SVG 图片读取（已由 `svgprobe` 与界面图标验证）。把 SVG 栅格化后再设为壁纸即可正常显示（或转 PNG）。
- **显示协议**：默认 `QT_QPA_PLATFORM=xcb`，纯 X11；Wayland 会话经 XWayland 运行。没有打包 xcb 以外的平台插件（Wayland 插件文件在包内，但未做 Wayland 原生验证）。
- **架构/glibc**：x86_64 glibc 发行版（已验证 glibc 2.17/2.28/2.35/2.36）；musl（Alpine）未验证。
- **`/tmp` 需可执行**：`APPIMAGE_EXTRACT_AND_RUN=1` 解压到 `/tmp/appimage_extracted_*`（约 654 MB，退出清理）；有 FUSE 时直接挂载亦可。`/tmp` 挂 `noexec` 的机器需要设置 `TMPDIR` 到可执行目录。
- **默认中文**：`LANG` 为空/C/POSIX 时 AppRun 默认 `zh_CN.UTF-8`；显式 `LANG=en_US.UTF-8` 会显示英文界面。
- **首启单实例锁**：若已有实例在运行，新实例直接退出；脚本测试前清 `~/.cache/fantascene/single`。
- **已知无害日志**：`QOpenGLContext::makeCurrent() called with non-opengl surface`、`QRhiGles2`、`GpuControl.CreateCommandBuffer`（软件 GL 环境）；HTML/SVG 无缩略图会报 `ffmpeg failed to generate thumbnail`，不影响壁纸显示。
- **包内 glibc**：为兼容 C7 使用 glibc 2.28；依赖更新 glibc 符号（如 2.34+）的宿主专有库不会被加载（AppImage 自带完整 Qt/媒体栈，不依赖宿主 Qt）。

## 7. 本地产物清单

- `appimage/fantascene-2.1.7-19-full-x86_64.AppImage`（最终交付）
- `r8_build/`：`build_r8_full_app.sh`、`assemble_r8full.sh`、`build_appimage_r8full.sh`、`patch_interp.py`、`patch_fantascene_appimage.py`
- `verify_full_cases.sh`（一键回归，75 项）、`verify_full_r8.sh`（详细日志版）、`appimage/verify_full_distro.sh`（跨发行版）
- 截图：`shots/final-desktop-{default,video,png,html}.png`、`shots/final-ui-{main-window,tray-menu}.png`、`shots/distro-full-{debian12,ubuntu2204,rocky8,c7clean}.png`
