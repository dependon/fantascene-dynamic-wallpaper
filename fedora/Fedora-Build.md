# Fedora 构建 / 打包指南（fantascene-dynamic-wallpaper）

本文记录在 Fedora 上编译、打 RPM 包所需的全部依赖，以及 OBS 包
[`home:liuminghang/fantascene-fedora`](https://build.opensuse.org/package/show/home:liuminghang/fantascene-fedora)
的更新流程。openSUSE 侧见 [`../opensuse/openSUSE-Build.md`](../opensuse/openSUSE-Build.md)。

## 一、依赖包映射（Debian → Fedora）

### 构建依赖（debian/control Build-Depends）

| Debian 包 | Fedora 包 | 说明 |
|---|---|---|
| `build-essential`, `g++` | `gcc-c++` `make` | 编译工具链 |
| `pkg-config` | （qt6-qtbase-devel 依赖自带） | |
| `qt6-base-dev` | `qt6-qtbase-devel` | Qt6 Core/Gui/Widgets/DBus/Concurrent/Sql/Network/OpenGLWidgets + `qmake6` |
| `qt6-multimedia-dev` | `qt6-qtmultimedia-devel` | 含 Multimedia 和 MultimediaWidgets |
| `qt6-charts-dev` | `qt6-qtcharts-devel` | qtHaveModule(charts) → USE_CHARTS |
| `qt6-webengine-dev` | `qt6-qtwebengine-devel` | .pro 的 webenginewidgets 回退分支适用 |
| `qt6-tools-dev-tools` | `qt6-qttools` | `lrelease-qt6` / `/usr/lib64/qt6/bin/lrelease` |
| `libmpv-dev` | `mpv-devel` | PKGCONFIG += mpv |
| `libxcb-ewmh-dev` | `xcb-util-wm-devel` | PKGCONFIG += xcb-ewmh |
| `libwayland-dev` | `wayland-devel` | PKGCONFIG += wayland-client |
| `libglib2.0-dev` | `glib2-devel` | PKGCONFIG += gio-2.0 glib-2.0 gio-unix-2.0 |
| `libmtdev-dev` | 不需要 | 工程未链接 libmtdev，spec 已删除 `mtdev-devel`（旧版 OBS 仓库缺该包会卡构建） |
| `libx11-xcb-dev` | `libX11-devel` | X11/xcb 头文件 |
| `libxext-dev` | `libXext-devel` | PKGCONFIG += xext |
| `libxrender-dev` | `libXrender-devel` | PKGCONFIG += xrender |
| `libxcb-shape0-dev` | `libxcb-devel` | shape 扩展头文件在主 libxcb-devel 内 |
| `liblayershellqtinterface-dev` | `layer-shell-qt-devel` | KDE LayerShellQt 的 Fedora 包（仅 F42+ 及 F41 x86_64 使用，旧版无 Qt6 版） |

### 运行依赖（debian/control Depends）

| Debian 包 | Fedora 处理 | 说明 |
|---|---|---|
| `wget` | `Requires: wget` | |
| `aria2` | `Requires: aria2` | |
| `ffmpeg` | **`Recommends`** | ffmpeg 不在 Fedora 官方仓库（RPM Fusion 才有），不能硬依赖 |
| （Qt6 sqlite 驱动） | `qt6-qtbase`（内置） | Fedora 的 SQLite 插件随 qt6-qtbase 发布 |
| — | `gstreamer1-plugins-good`（Recommends） | Qt Multimedia 编解码兜底 |

### 一键安装（需要 sudo）

```bash
sudo dnf install -y \
  gcc-c++ make rpm-build \
  qt6-qtbase-devel qt6-qtmultimedia-devel qt6-qtcharts-devel \
  qt6-qtwebengine-devel qt6-qttools \
  mpv-devel libxcb-devel xcb-util-wm-devel \
  libX11-devel libXext-devel libXrender-devel \
  glib2-devel wayland-devel \
  layer-shell-qt-devel \
  wget aria2 qt6-qtbase mpv gstreamer1-plugins-good
```

（或直接 `fedora/build_fedora.sh deps`，效果相同。）

## 二、本地编译 / 打包

| 命令 | 作用 |
|---|---|
| `fedora/build_fedora.sh deps` | 安装上面全部依赖 |
| `fedora/build_fedora.sh build` | 仅编译：`qmake6` + `make -j`，产物在 `build/src/release/` |
| `fedora/build_fedora.sh tar` | 生成 OBS 源码包 `fantascene-dynamic-wallpaper-<版本>.tar.gz` |
| `fedora/build_fedora.sh rpm` | tar + `rpmbuild -bb`，RPM 输出到 `rpmbuild/RPMS/` |
| `fedora/build_fedora.sh all` | deps + rpm 一步到位 |

## 三、OBS 包（home:liuminghang/fantascene-fedora）

1. 上传两个文件：`fantascene-dynamic-wallpaper-<版本>.tar.gz`
   （`fedora/obs_fedora.sh` 生成）和 `fedora/fantascene-dynamic-wallpaper.spec`：
   ```bash
   cd ~/Downloads/home:liuminghang/fantascene-fedora   # osc 工作副本
   cp ~/fantascene-dynamic-wallpaper/fantascene-dynamic-wallpaper-<版本>.tar.gz .
   cp ~/fantascene-dynamic-wallpaper/fedora/fantascene-dynamic-wallpaper.spec .
   osc add <tarball 文件绝对路径>
   osc ci <包目录绝对路径> -m "Update to <版本>"
   ```
   注意：osc 对含冒号的路径用相对路径会误报 "not a working copy"，**必须用绝对路径**。
2. spec 的 `Source0` 与 openSUSE 包一致，指向 GitHub release tag tarball；
   OBS 会优先使用包内已上传的同名 tarball，tag 未同步前构建不受影响。
3. 升级版本时同步：`debian/changelog`、本 spec `Version:`、openSUSE spec `Version:`。

## 四、已做的代码改动（与 openSUSE 打包共用）

- `src/fantascene-dynamic-wallpaper.pro`：lrelease 探测链 ——
  `lrelease` → `lrelease6`（openSUSE）→ **`lrelease-qt6`**（Fedora）→
  `/usr/lib/qt6/bin/lrelease`（Debian）→ **`/usr/lib64/qt6/bin/lrelease`**（Fedora）。
- `.pro` 的 `webenginewidgets` 回退分支同样适用于 Fedora。
- `dbus_service` 补进 `INSTALLS` 的修复同样生效。

## 五、OBS 多版本 / 多架构适配（2.1.8）

`home:liuminghang/fantascene-fedora` 已启用 Fedora 37–45 与 Rawhide，x86_64 / aarch64
在各版本均构建通过（仅 Fedora 42 aarch64 受 OBS 远端仓库失效影响，见下）。
spec 中按发行版与架构做了如下条件化：

| 适配点 | 规则 | 原因 |
|---|---|---|
| Qt6 WebEngine | 仅 `fedora >= 38` 且 `x86_64` / `aarch64`（`ppc64le` 自 F43 起） | Fedora 37 整体没有 `qt6-qtwebengine-devel`；s390x/ppc64 也没有。缺失时 `.pro` 走内置 `webwidget` 回退，其余功能不受影响 |
| LayerShellQt | 仅 `fedora >= 42`，以及 `fedora == 41` 且 `x86_64` | Fedora 37–39 只有 Qt5 版 `layer-shell-qt`（5.26/5.27），Qt6 程序链接它缺 `setScreenConfiguration`/`setCloseOnDismissed` 等 API 且 Qt5/Qt6 ABI 混用；F40 / F41 aarch64 的 `layer-shell-qt-devel` 二进制在 OBS 的 EOL 仓库中未缓存且上游镜像已 404，需跳过以免构建永久 blocked。被跳过时 `.pro` 的 header 探测自动关闭 LayerShell 分支 |
| libjack 依赖选择 | F39/F40 显式 `BuildRequires: jack-audio-connection-kit`；其余版本 `pipewire-jack-audio-connection-kit` + `-devel` | `mpv-devel`/`libavdevice-free` 拉入 `libjack.so.0` 时 OBS 在 F37–41 报 `have choice for libjack.so.0 ...: jack-audio-connection-kit pipewire-jack-audio-connection-kit`。F39/F40 的 OBS 仓库未缓存 pipewire 主包（上游 404），jack-audio-connection-kit 已在缓存内；其余版本相反，且还需主包提供 `libjack.so.0` 才能链接（F40 s390x 曾因只装 `-libs/-devel` 链接缺 jack 符号失败） |
| libvpl 依赖选择 | `fedora <= 41` 且仅 `x86_64` 才 `BuildRequires: oneVPL` | F40/F41 x86_64 对 `libvpl.so.2` 出现 `libvpl / oneVPL` 二选一歧义；`oneVPL` 只有 x86_64 包，其他架构写了会 `nothing provides oneVPL` |
| `mtdev-devel` | 已从 spec 删除 | 工程未使用 libmtdev（不在 `.pro` 的 `PKGCONFIG` 中）。F39–F41 的 OBS 仓库未缓存 `mtdev-devel` 且上游 404，保留会导致 F41 x86_64/aarch64 永久 blocked |
| `Source0` | `%{name}-%{version}.tar.gz`（只写文件名） | OBS 用包内上传的同名 tarball；写完整 URL 时 rpm 把 basename 解析成 `<version>.tar.gz`，导致 `%prep` 找不到文件 |
| Rawhide Qt 6.11 | 源码 2.1.8 已补 `#include <QFileInfo>`（`src/desktop/iconprovider.cpp`） | Qt 6.11 头文件清理后 `QFileInfo` 不再被间接包含 |

### OBS 远端仓库限制（与本次 spec 无关）

Fedora 39–42 的 OBS 发行版项目（`Fedora:39`…`Fedora:42`）上游仍指向
`ftp-stud.hs-esslingen.de`，这些 EOL 版本路径已 404（`archives.fedoraproject.org`
仍可访问）。OBS 按需下载（DoD）因此会一直停在 `blocked (downloading N dod packages)`。
本次通过避免未缓存包绕过了 F39/F40/F41 与 F42 x86_64；**F42 aarch64 仍缺未缓存的
`mpv-devel` 及其 7 个依赖，只能等 OBS 管理员修复 `Fedora:42` 仓库地址**（在用户项目里
直接加 `<download>` 归档源会被 OBS 拒绝：403 `change_project_no_permission`，
需要 admin 权限）。修复后无需改包，重新 rebuild 即可。

### 2.1.8 实测结果（OBS `home:liuminghang/fantascene-fedora`，2.1.8-9.1，2026-12-27）

| Fedora | x86_64 | aarch64 | 其它架构 |
|---|---|---|---|
| 37 | ✅ | ✅ | ppc64le ✅ |
| 38 | ✅ | ✅ | ppc64le ✅ / s390x ✅ |
| 39 | ✅ | ✅ | 仓库 broken |
| 40 | ✅ | ✅ | s390x ✅ |
| 41 | ✅ | ✅ | s390x ✅ |
| 42 | ✅ | ⛔ OBS blocked（mpv-devel 未缓存） | — |
| 43 | ✅ | ✅ | — |
| 44 | ✅ | ✅ | — |
| 45 | ✅ | ✅ | — |
| Rawhide | ✅ | ✅ | ppc64le ✅ / s390x ✅ |
