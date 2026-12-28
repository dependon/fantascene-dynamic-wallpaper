# AI 交接速览（先看这一页）

> 给下一次接手这个项目的 AI / 开发者：先读本页，30 秒知道现状，5 分钟知道去哪改、怎么测、怎么发。
> 最后更新：2026-12-28，对应 `2.1.8`（标签 `2.1.8` 指向 `4dbc0b4`；其后新增 Qt5 兼容与 OBS `fantascene-debian.10` 包）。

## 0. 一分钟状态

- **项目**：Fantascene Dynamic Wallpaper，Linux 桌面动态壁纸（Qt 6 / C++17 / mpv + QOpenGLWidget + QtWebEngine），支持 X11 与 Wayland（LayerShellQt）。同一份源码也可用 **Qt 5（最低 5.11，无 Wayland/LayerShell）** 编译，供 OBS `fantascene-debian.10` 旧发行版打包。
- **仓库位置**：`_local_repo/`（工作区 `D:\LMH\114compuer` 下的 git 仓库，远程 `origin` = Gitee `liuminghang/fantascene-dynamic-wallpaper`，GitHub 为镜像）。
- **当前版本**：`2.1.8`。源码版本号在 `src/application.h`（`APP_VERSION`）与 `src/main.cpp`（`setApplicationVersion`）；Debian 版本在 `debian/changelog`；RPM 版本在 `opensuse/fantascene-dynamic-wallpaper.spec`。升级版本时三处一起改。
- **最新内容**：多屏升级（3+ 屏、4 种屏幕模式、热插拔自动起播、纯 Wayland 启动崩溃修复）+ 2.1.8 发布 + OBS RPM/deb 上传。
- **测试**：Linux 下 40 个 Qt Test 目标、534 个用例 Qt6 全过；同一套测试 Qt5 也能编译运行（offscreen 532/534，2 个与 offscreen 字体/鼠标合成有关，Xvfb xcb 下全过）；翻译 29 种语言各 589 条。
- **发布**：GitHub Actions `master` 推送自动滚动更新 `latest` Release（deb + AppImage，全英文说明）；OBS `openSUSE_Tumbleweed` 已发布 `2.1.8-5.1` RPM（x86_64/aarch64/i586/armv7l/riscv64）；OBS `fantascene-debian.testing` 已发布 `2.1.8-1` deb（Debian 13/Testing/Unstable、Raspbian 13、Ubuntu 24.10/25.04/26.04 的 amd64+arm64 共 14 个全过，见 `debian/OBS-Build.md`）；OBS `fantascene-debian.10` 已发布 `2.1.8-1` deb（Debian 10/11、Raspbian 10/11、Ubuntu 20.04/22.04 的 amd64+arm64 共 12 个全过，Qt5/无 Wayland，见 `debian-qt5/README.md`）。

## 1. 最快上手命令

```bash
# Linux 全量单测（必须输出 ALL UNIT TESTS PASSED 才能提交）
cd _local_repo && ./tests/run_tests.sh

# 翻译完整性检查（29 语言，589 条）
python3 tests/check_translations.py

# 常规编译（Linux）
mkdir -p build && cd build && qmake6 .. && make -j"$(nproc)"
# 产物：build/src/release/fantascene-dynamic-wallpaper

# Debian 包
sh start_deb.sh
# openSUSE 本地 RPM（需 zypper 依赖，见 opensuse/openSUSE-Build.md）
opensuse/build_opensuse.sh rpm
```

- 启用提交钩子（本机目前未启用，`core.hooksPath` 为空）：`git config core.hooksPath .githooks`。
- 提交规范：新增功能/修复必须带测试，并同时注册到 `tests/tests.pro` 与 `tests/run_tests.sh`；详见 `CONTRIBUTING.md` 与 `CLAUDE.md`。

## 2. 代码地图（只看关键路径）

| 路径 | 职责 |
|---|---|
| `src/main.cpp` | 入口：日志、单实例 `QLockFile`、媒体 URL 注册、装载翻译、创建 `Application` 与主窗口 |
| `src/application.{h,cpp}` | 全局状态与业务：屏幕/壁纸状态、播放控制、配置持久化、桌面环境探测 `CheckSystem()`（**仅 xcb 下枚举 X11 桌面窗口**） |
| `src/wallpaper.{h,cpp}` | 壁纸窗口：X11 多屏窗口（虚拟桌面 + 局部坐标）、Wayland LayerShell 每屏 surface、媒体/网页渲染器管理、模式应用 `applyMultiScreenPlans()` |
| `src/multiscreen/` | **多屏核心（平台无关，纯逻辑可单测）**：`screentopology`（拓扑监听 + 稳定 ScreenId）、`displayplanner`（规划/解码预算）、`screenconfig`（ScreenProfiles v2 JSON + 迁移）、`playbackfanout`（多屏渲染扇出） |
| `src/runtime/` | 播放控制与策略：`PlaybackController`、`PresenceService`（全屏/电池/锁屏）、`layoutgeometry`、`backupcodec`、`wallpapertypes`（网页壁纸判定） |
| `src/media/` | 渲染后端：`MediaPluginWidget`（MPV/Qt Multimedia）、图片/动图、转场 |
| `src/othertools/` | 桌面控件：时间/网速/CPU/内存/音频可视化、布局编辑器、卡片背景、系统监视 |
| `src/desktop/` | 内置桌面图标视图（部分桌面环境壁纸与图标不可分离时使用） |
| `src/download/`、`src/listview/` | 在线壁纸库、HTTP 下载/上传、星火仓库、列表页 |
| `src/db/`、`src/ini/` | SQLite 历史/歌单、INI 配置 |
| `src/settingwindow.*`、`src/othersetdialog.*` 等 | 设置主窗口与各设置页（弹窗已页内化） |
| `src/translations/*.ts` | 29 语言，589 条/语言；`check_translations.py` 校验 |

### 多屏速记（改多屏前必读）

- 模式：`IdCopyScreen`（复制）、`IdlayoutScreen`（延展布局）、`IdPerScreen`（每屏独立）、`IdManualSet`（手动），定义在 `src/data.h`。
- 数据流：`ScreenTopologyMonitor`（300ms 防抖，热插拔/几何/主屏/DPI）→ `Wallpaper::buildPlannerInput()` → `DisplayPlanner::plan()` → `Wallpaper::applyMultiScreenPlans()` → 创建/更新各屏渲染器并注册进 `ScreenPlaybackFanout`；播放状态统一由 `PlaybackController` 管理。
- 热插拔：播放中新屏会自动 `play()`（受解码预算约束），超预算的非主屏会 `pause()`；主屏最后降级。
- 持久化：`WallPaper/ScreenProfiles`（QSettings 中存 JSON v2，校验 ≤256KB、≤32 屏），兼容旧配置迁移与双写；备份白名单已包含该键。
- D-Bus：`com.deepin.dde.fantascene` 新增 `setScreenFile(QString,QString)`、`listScreens()`；旧接口保留。
- 稳定屏标识：EDID → 厂商/型号/连接器 → 连接器三级回退；`ScreenConfigStore::rebindConfig` 处理换口。
- 已知限制：X11 仍是「一个跨虚拟桌面的顶层窗口 + 每屏子视口」，非每屏独立窗口（L 形空洞问题计划在 M2 处理）；详见「多屏能力升级」报告。

## 3. 测试与环境

- 40 个测试目标：`tests/tests.pro` 与 `tests/run_tests.sh` 注册。重点：
  - `tst_multiscreen`（29 用例）：拓扑、ScreenId、Planner、配置迁移、扇出。
  - `tst_multiscreensim`（9 用例）：3/4 屏端到端仿真（配置→规划→扇出→PlaybackController，含热插拔起播）。
  - `tst_setdesktop`：无 X Display 防护、MIME/路径工具。
  - `tst_backupcodec`、`tst_backupio`、`tst_backuppanel`、`tst_moresetting`、`tst_helpdialog` 等设置/备份/帮助页回归。
- **本机（Windows）**：Qt 6.8.3 + MinGW 在 `C:\Qt\6.8.3\mingw_64`，只能跑部分目标（无 X11/系统依赖）；测试构建目录在 `tests/tst_*/build`。
- **Linux 测试机**：VMware 虚拟机 `debain_testing`（`192.168.31.239`，用户 `lmh`，Debian forky/sid，Qt 6.11.2）；另有两台历史机 `114`（`192.168.240.140`）与 `deepin`（`192.168.240.141`，常离线）。凭据见历史对话/本机环境，不要写进仓库。
- LayerShell 实渲验证脚本与截图在**工作区** `layershell_verify/`（不在 git 中）：sway headless `WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=3` + `WAYLAND_DEBUG=1` + `grim` 截图。

## 4. 发布 / 打包速查

### GitHub CI（`.github/workflows/ci.yml`）
- push `master`（且改动落在 `src/** tests/** debian/** build-appimage.sh` 等路径）→ 单测 / 双架构 deb / 双架构 AppImage → 成功后把 `latest` 标签移到当前提交并滚动更新 `latest` Release。
- 推 `v*` 标签才会把版本化资产附加到正式 Release；**`2.1.8` 这类不带 `v` 的标签不会触发 Release 附件**，只作为源码标记（历史标签 2.1.x 同样无 `v`）。
- 兼容基线：deb 需 Debian 13+/GXDE 25/Ubuntu 25.04+（Qt ≥ 6.8.2）；AppImage 需 glibc ≥ 2.39（Ubuntu 24.04+/Debian 13+）。

### OBS（RPM）
- 包：https://build.opensuse.org/package/show/home:liuminghang/fantascene-dynamic-wallpaper ，账号 `liuminghang`（**密码问用户，绝不写入仓库/文档**）。
- 上传只需要三个文件：`fantascene-dynamic-wallpaper-2.1.8.tar.gz`（`git archive --prefix=fantascene-dynamic-wallpaper-2.1.8/ 2.1.8`）、`opensuse/fantascene-dynamic-wallpaper.spec`、`.changes`（在包内 `.changes` 顶部追加新条目）。
- 无 `osc` 时可直接走 HTTP API（Windows curl 需要 `--ssl-no-revoke`，否则 schannel 吊销检查报错）：

```bash
# 上传（-u 用户:密码）
curl -sS --ssl-no-revoke -u "$USER:$PASS" -X PUT --data-binary @文件 \
  "https://api.opensuse.org/source/home:liuminghang/fantascene-dynamic-wallpaper/<文件名>?comment=..."
# 触发全架构重建
curl -sS --ssl-no-revoke -u "$USER:$PASS" -X POST -d "" \
  "https://api.opensuse.org/build/home:liuminghang?cmd=rebuild&package=fantascene-dynamic-wallpaper&repository=openSUSE_Tumbleweed"
# 查结果 / 日志 / 已发布 RPM
curl -sS --ssl-no-revoke -u "$USER:$PASS" \
  "https://api.opensuse.org/build/home:liuminghang/_result?package=fantascene-dynamic-wallpaper&repository=openSUSE_Tumbleweed"
curl -sS --ssl-no-revoke -u "$USER:$PASS" \
  "https://api.opensuse.org/build/home:liuminghang/openSUSE_Tumbleweed/x86_64/fantascene-dynamic-wallpaper/_log"
curl -sS --ssl-no-revoke -u "$USER:$PASS" \
  "https://api.opensuse.org/published/home:liuminghang/openSUSE_Tumbleweed/x86_64/"
```

- 2.1.8 OBS 现状：x86_64 / aarch64 / i586 / armv7l / riscv64 均 `succeeded` + `published`（`2.1.8-5.1`）；riscv64 在 OBS 上约 22 分钟。
- 无法构建的架构（均非 spec 问题）：`armv6l`（缺 `mpv-devel`，且仓库 Qt 6.11/6.12 混用）、`loongarch64`（OBS 预装阶段 `nothing provides rpm`）、`aarch64_ilp32`（unknown，未调度）。
- spec 注意：`qt6-webenginecore-devel` / `qt6-webenginewidgets-devel` 只对非 `i586/%arm` 启用（32 位端口没有 WebEngine，程序走 `webWidget` 无 WebEngine 回退）。
- 其他仓库（Ubuntu/Debian/Fedora/15.x/Slowroll 等）102 个结果 published；broken 集中在次要架构（如 Ubuntu riscv64/loongarch64、Fedora ppc64/riscv64）。

### OBS（deb，`fantascene-debian.10`，Qt5 / 无 Wayland / 旧发行版）
- 包：https://build.opensuse.org/package/show/home:liuminghang/fantascene-debian.10 ，打包目录 `debian-qt5/`，详见 **`debian-qt5/README.md`**。
- 生成三件套：`debian-qt5/make_source_pkg.sh <输出目录> 1`（orig 取 `git archive HEAD`，debian tar 由 `debian-qt5/` 重命名为 `debian/`，dsc 的 Build-Depends 从 `debian-qt5/control` 解析）。
- 包内只保留 2.1.8-1 三件套（旧 1.9.7~2.1.4 的 28 个文件已清理）；上传后 6 仓库 × x86_64/aarch64 = 12 个构建全部 `succeeded` + `published`。
- Qt5 兼容要点见 `debian-qt5/README.md` 第一节：`.pro` 的 c++1z/c++17 与 Qt6-only LayerShell 分支、`src/qtcompat.h`（SkipEmptyParts、splitCommand）、`Q_DECLARE_METATYPE`、Qt 5.11 缺失 API 的版本保护。
- 本地验证机仍是 114（GXDE OS 25，Qt 5.15.15 + Qt 6.8.2）：Qt5 构建需 `qtmultimedia5-dev`、`qtwebengine5-dev`；Qt5 应用强制 xcb，冒烟测试用 Xvfb。最低目标是 Debian 10 的 Qt 5.11——新增代码别直接用 5.12+/5.15+ API。

### OBS（deb，`fantascene-debian.testing`）
- 包：https://build.opensuse.org/package/show/home:liuminghang/fantascene-debian.testing ，完整说明与踩坑见 **`debian/OBS-Build.md`**。
- 只需上传 3 个文件：`fantascene-dynamic-wallpaper_2.1.8.orig.tar.gz`（`git archive --prefix=fantascene-dynamic-wallpaper-2.1.8/ 2.1.8 -- . ':(exclude)debian'`）、`..._2.1.8-1.debian.tar.gz`（`tar -czf ... debian`，必须 LF）、`..._2.1.8-1.dsc`（Version: 2.1.8-1 + 重新计算的 md5/sha1/sha256/大小）。上传后删除旧 dsc/旧 tarball，只留 2.1.8。
- 关键坑：dsc 文件名必须带 `-1` 且与 changelog 版本一致（旧 `_2.1.2.dsc` 导致 Ubuntu 构建按 2.1.2 找 `.changes` 而失败）；`debian/source/format` 不能是 CRLF；Ubuntu lintian 报 `bad-distribution-in-changes-file unstable`，故 changelog 顶部用 `UNRELEASED`；dsc 的 `Build-Depends` 要固定 OBS 求解歧义（`libcurl4-openssl-dev` 等，jpeg/sdl2/jack 沿用旧 pin）；项目 `_config` 已加 `Prefer: libselinux-dev` 与非 extra FFmpeg 库（Ubuntu 24.10 EOL 上游失效，不能依赖 `ffmpeg`、`libav*-extra` 等未缓存包）。
- 发布路径按 Debian 命名：`/published/home:liuminghang/<仓库>/amd64/` 与 `arm64/`（不是 x86_64/aarch64）。

## 5. 踩过的坑（别再踩）

1. **CRLF**：在本机用编辑器改文件会写成 CRLF。提交时 git 会归一化，但**上传 OBS 前必须 `sed -i 's/\r$//'`**，否则 `%prep` 报 `$'\r': command not found`。
2. **纯 Wayland 崩溃**：`Application::CheckSystem()` 只在 `QGuiApplication::platformName() == "xcb"` 时枚举桌面窗口；`setdesktop.cpp` 对空 `Display*` 已加防护（回归 `tst_setdesktop::noXDisplayIsSafe`）。
3. **QSettings INI 播种**：`ScreenProfiles` 是 JSON 字符串，直接写入 INI 会被逗号列表拆分；测试/脚本播种要整值加引号并转义内部引号和反斜杠。
4. **lupdate**：deepin 上 `/usr/bin/lupdate` 是 Qt5，应使用 `/usr/lib/qt6/bin/lupdate`；`lrelease` 用 `lrelease` / `lrelease6`（`.pro` 已做探测）。
5. **全屏防抖**：全屏暂停逻辑有 400ms 防抖，单测必须注入虚拟时钟推进，不要靠真实 `qWait` 猜时间。
6. **解码预算**：降级排序是「非主屏优先」，改排序时注意主屏最后降级。
7. **qmake 测试**：新增 `.pro` 要同步 `tests/tests.pro` 和 `run_tests.sh`，并检查 `INCLUDEPATH`（如 `$$PWD/../../src/multiscreen`、`$$PWD/../../src/runtime`）。
8. **Windows 下 `file://` URL**：测试用 `QUrl::fromLocalFile(tmp.path())`，不要手拼 `file://C:/...`。
9. **CI 容器无 SVG 图标插件**：`tst_helpdialog` 通过比较资源字节验证品牌图标，不依赖 `QIcon(...).pixmap()`。
10. **`latest` 标签**：CI 会强制移动；不要用普通提交覆盖，也不要在本地随意改它。
11. **Qt5 兼容（最低 Qt 5.11）**：`src/qtcompat.h` 是 Qt5/Qt6 兼容层；Qt 5.12+/5.15+ 才有的 API（`QProcess::splitCommand`、`QByteArray::compare`、`QRegularExpression::wildcardToRegularExpression`、`QSet` 迭代器构造、`errorOccurred`、`idClicked`、`Qt::SkipEmptyParts`）都要加版本判断。Qt5 下 `main.cpp` 强制 xcb，无 LayerShell；Qt5 冒烟测试要用 Xvfb，不能靠 `QT_QPA_PLATFORM=offscreen`。

## 6. 待做 / 未验证

- 多屏 M2/M3 剩余项（见 `../多屏能力升级_优化计划.md` 与 `../多屏能力升级_实施报告.md`）：
  - X11 每屏独立窗口，消除非矩形屏幕布局的 L 形空洞；
  - 按屏布局/轮播错峰；
  - 「仅发声屏播放 / 全屏暂停范围」等可选播放策略开关。
- 真机多屏验收：真实物理热插拔、EDID、分数缩放、KWin/GNOME/deepin 合成器下的行为；sway headless 只验证了协议与基本实渲，网页壁纸与桌面图标 Overlay 未在 sway 下实测。
- 2.1.8 的 Tumbleweed `armv6l/loongarch64/aarch64_ilp32` 受 OBS 仓库/基础设施限制，暂无法通过。

## 7. 文档在哪

- 仓库 `doc/`：本页、`代码架构说明.md`、`设置功能单元测试覆盖矩阵.md`、`构建测试与发布流程.md`、`桌面四控件重设计/`、`appimage打包方案/`。
- 工作区根目录（**未入库**，设计/实施过程存档）：`多屏能力升级_优化计划.md`、`多屏能力升级_实施报告.md`、`音频可视化控件_*`、`卡片背景_*`、`阶段一/二/三_*`、`P0性能与工程优化_实施报告.md`、`CI双架构deb打包_实施报告.md` 等；截图与验证产物在 `layershell_verify/`、`qt功能测试截图/` 等。
- 根目录 `CLAUDE.md` 是英文速查（下一次 AI 工具会自动读取），与本页保持一致。
