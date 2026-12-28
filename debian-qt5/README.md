# Qt5 / 无 Wayland 打包说明（fantascene-debian.10）

OBS 包：https://build.opensuse.org/package/show/home:liuminghang/fantascene-debian.10

面向 **只有 Qt5 的旧发行版**：`Debian_10`、`Debian_11`、`Raspbian_10`、`Raspbian_11`、
`xUbuntu_20.04`、`xUbuntu_22.04`（OBS 仓库见 `home:liuminghang` 项目 `_meta`）。
与 `fantascene-debian.testing`（Qt6 高版本系统，见 `debian/OBS-Build.md`）是**两个独立的 OBS 包**：
同一份 2.1.8 源码同时支持 Qt6 与 Qt5 编译，Qt5 版本在 `debian-qt5/` 里单独打包。

2026-12-28 实测：6 个仓库 × `x86_64`/`aarch64` 共 **12 个构建全部 succeeded + published**，
产物为 `fantascene-dynamic-wallpaper_2.1.8-1_{amd64,arm64}.deb`。

## 一、Qt5 / Qt6 双版本源码兼容

源码树（2.1.8 之后）可以用 **Qt 6** 或 **Qt 5（最低 5.11，即 Debian 10 / Raspbian 10 自带版本）** 编译：

| 位置 | 说明 |
|---|---|
| `src/fantascene-dynamic-wallpaper.pro` | Qt6 `CONFIG += c++17`；Qt5 `CONFIG += c++1z`（Qt 5.11 的 qmake 没有 `c++17` 关键字）；`QT += openglwidgets` 与 **LayerShellQt 只在 Qt6 分支启用**，Qt5 构建天然无 Wayland layer-shell，走 X11/XWayland |
| `src/qtcompat.h` | `FS_SKIP_EMPTY_PARTS`（`Qt::SkipEmptyParts` / `QString::SkipEmptyParts`）、`FS_SPLIT_COMMAND`（`QProcess::splitCommand` / 本地实现，Qt 5.15 前没有） |
| 鼠标事件 | 布局编辑器用 `#if QT_VERSION >= 6` 走 `position()`，Qt5 走 `pos()`（`customtitlebar.cpp` 原本已有同类保护） |
| 重载信号 | `QComboBox::currentIndexChanged`、`QSpinBox::valueChanged` 用 `QOverload<int>::of(...)` 消歧（Qt6 也接受） |
| Qt 5.11 缺的 API | `QNetworkReply::errorOccurred` / `QAbstractSocket::errorOccurred` / `QButtonGroup::idClicked`（均 5.15 才有）用旧信号+`QOverload` 回退；`QByteArray::compare(..., CaseInsensitive)` 改 `toLower()`；`QRegularExpression::wildcardToRegularExpression`（5.12+）在文件选择器里有本地回退；`QSet(from, to)` 迭代器构造（5.14+）改成循环 `insert` |
| 元类型 | `data.h` 中为 `VideoData`、`QList<VideoData>`、`VideoWidgetType` 加 `Q_DECLARE_METATYPE`（Qt5 信号/队列连接需要，否则参数被丢弃） |
| C++11 聚合 | `Place`、`BarMetrics` 加显式构造函数（测试工程仍按 `c++11` 编译，带默认成员初始化的聚合体在 C++11 下不能花括号初始化） |
| 其他 | `layoutgeometry.cpp` 补 `#include <QStringList>`；`iconview.cpp` 补 `#include "qtcompat.h"` 与 `QSet` 循环插入；`tst_settingsui/application_stub.cpp` 补 `<QSet>`；`tst_multiscreensim` 用 `QVector<QRect>` 代替 `QSet<QRect>`（Qt5 无 `qHash(QRect)`）；`tst_monitorformat.pro` 加 `$$PWD/../../src` 以找到 `qtcompat.h` |

**新增代码注意**：保持 Qt 5.11 可编译——用到 Qt 5.12+/5.15+ 才有的 API 时，在 `src/qtcompat.h`
或调用处加 `#if QT_VERSION >= QT_VERSION_CHECK(...)` 回退；风格与上面一致。

## 二、debian-qt5/ 目录

这是 `fantascene-debian.10` 的打包目录（提交到源码包时重命名为 `debian/`）：

| 文件 | 说明 |
|---|---|
| `control` | Qt5 构建依赖：`qt5-qmake`、`qtbase5-dev`、`qtmultimedia5-dev`、`qttools5-dev-tools`、`qtwebengine5-dev`、`libmpv-dev`、`libwayland-dev`、`libavcodec58/libavformat58/libavfilter7`（固定 OBS 求解歧义）等；不再依赖 `qt6-*`、不再依赖未使用的 `qt*-charts*` |
| `rules` | `export QT_SELECT = qt5`，`dh_auto_configure -- DEFINES+="VERSION=$(DEB_VERSION_UPSTREAM)"`，`INSTALL_ROOT` 指向 `debian/fantascene-dynamic-wallpaper` |
| `compat` | `10`（Debian 10 自带 debhelper 12.1 可满足） |
| `changelog` | `2.1.8-1` 条目 + 历史记录；顶部发行版写 `UNRELEASED`（Ubuntu lintian 不再报 `bad-distribution-in-changes-file`） |
| `make_source_pkg.sh` | 生成 OBS 用三件套的脚本（见下） |
| `copyright`/`watch`/`*.1`/`*.manpages`/`source`/`upstream` | 与 Qt6 的 `debian/` 相同 |

## 三、生成源码包

```bash
# 在 _local_repo 下（先 commit，orig.tar.gz 来自 HEAD）
debian-qt5/make_source_pkg.sh ../_obs_deb10_upload 1
```

会生成：

- `fantascene-dynamic-wallpaper_2.1.8.orig.tar.gz`：`git archive HEAD`，顶层前缀 `fantascene-dynamic-wallpaper-2.1.8/`，排除 `debian/`、`debian-qt5/`
- `fantascene-dynamic-wallpaper_2.1.8-1.debian.tar.gz`：`debian-qt5/` 重命名为 `debian/`，强制 LF
- `fantascene-dynamic-wallpaper_2.1.8-1.dsc`：`Version: 2.1.8-1`，`Build-Depends` 从 `debian-qt5/control` 解析（OBS 用 dsc 的 Build-Depends 装依赖），含 md5/sha1/sha256/大小

脚本的版本号取自 `src/application.h` 的 `APP_VERSION`；`debian-qt5/changelog` 顶部版本需同步。
Windows Git Bash 下 `mktemp` 会返回带盘符和空格的路径，脚本里已改为 `$OUT/.debian-tmp`。

## 四、上传 OBS

首次切换版本时 `fantascene-debian.10` 里残留了 1.9.7～2.1.4 的 28 个旧文件（且唯一 `1.9.8.dsc` 内容其实是 2.1.4），
会导致 OBS 选错 dsc；已清理，只保留 2.1.8-1 三件套。以后若又有多余文件，同样先删：

```bash
# 列出并删除包内全部旧文件
for f in $(curl -sS --ssl-no-revoke -u "liuminghang:密码" \
    "https://api.opensuse.org/source/home:liuminghang/fantascene-debian.10" \
    | grep -oE '<entry name="[^"]+"' | sed 's/<entry name="//;s/"//'); do
  curl -sS --ssl-no-revoke -u "liuminghang:密码" -X DELETE \
    "https://api.opensuse.org/source/home:liuminghang/fantascene-debian.10/$f"
done

# 上传三件套
for f in fantascene-dynamic-wallpaper_2.1.8-1.dsc \
         fantascene-dynamic-wallpaper_2.1.8-1.debian.tar.gz \
         fantascene-dynamic-wallpaper_2.1.8.orig.tar.gz; do
  curl -sS --ssl-no-revoke -u "liuminghang:密码" -X PUT --data-binary "@$f" \
    -H "Content-Type: application/octet-stream" \
    "https://api.opensuse.org/source/home:liuminghang/fantascene-debian.10/$f?comment=2.1.8%20Qt5"
done
```

查状态/日志/发布产物：

```bash
curl -sS --ssl-no-revoke -u "liuminghang:密码" \
  "https://api.opensuse.org/build/home:liuminghang/_result?package=fantascene-debian.10"
curl -sS --ssl-no-revoke -u "liuminghang:密码" \
  "https://api.opensuse.org/build/home:liuminghang/Debian_10/x86_64/fantascene-debian.10/_log"
curl -sS --ssl-no-revoke -u "liuminghang:密码" \
  "https://api.opensuse.org/published/home:liuminghang/Debian_10/amd64/" | grep -o 'fantascene[^"<]*\.deb'
```

该包的 `_meta` 已启用且只启用上述 6 个仓库（`Debian_12/9.0/Testing/Unstable` 为 disable），无需改动；
项目 `_config` 的 `Prefer: libavcodec61 ...` 只影响新版本库，旧发行版靠 dsc 里显式 pin `libavcodec58` 等解决 ffmpeg 选择。

## 五、2.1.8-1 验证结果（2026-12-28）

| 仓库 | amd64 | arm64 | Qt 版本 |
|---|---|---|---|
| Debian_10 | ✅ 2.1.8-1 | ✅ 2.1.8-1 | 5.11.3 |
| Debian_11 | ✅ 2.1.8-1 | ✅ 2.1.8-1 | 5.15.2 |
| Raspbian_10 | ✅ 2.1.8-1 | ✅ 2.1.8-1 | 5.11.3 |
| Raspbian_11 | ✅ 2.1.8-1 | ✅ 2.1.8-1 | 5.15.2 |
| xUbuntu_20.04 | ✅ 2.1.8-1 | ✅ 2.1.8-1 | 5.12.8 |
| xUbuntu_22.04 | ✅ 2.1.8-1 | ✅ 2.1.8-1 | 5.15.3 |

迭代中在 Debian_10 / Ubuntu 20.04 暴露并修掉的 Qt 5.11/5.12 编译问题：
`QProcess::splitCommand` 缺失（5.15+）、`QSet(from,to)` 迭代器构造缺失（5.14+）、
`QByteArray::compare(..., CaseInsensitive)` 缺失（5.12+）、`QRegularExpression::wildcardToRegularExpression` 缺失（5.12+）。

## 六、本地实验环境（114 机器）

实验机 `114`：GXDE OS 25（Debian 13 基底），同时装有 `qmake`（Qt 5.15.15）与 `qmake6`（Qt 6.8.2）。
Qt5 构建需要额外安装 `qtmultimedia5-dev`、`qtwebengine5-dev`（已有 `qtbase5-dev`/`qttools5-dev-tools`/`libmpv-dev` 等）。

```bash
# Qt5 构建（注意用 qmake 而非 qmake6；Qt5 分支不启用 LayerShellQt）
mkdir -p build-qt5 && cd build-qt5 && /usr/bin/qmake ../fantascene-dynamic-wallpaper.pro && make -j"$(nproc)"
# Qt6 构建
mkdir -p build && cd build && /usr/bin/qmake6 ../fantascene-dynamic-wallpaper.pro && make -j"$(nproc)"

# 单测（Qt6 与 Qt5 均可跑；QMAKE 指定 qmake）
QMAKE=/usr/bin/qmake6 sh tests/run_tests.sh   # 40 suites / 534 cases 全过
QMAKE=/usr/bin/qmake  sh tests/run_tests.sh   # 40 suites；offscreen 下 532/534，tst_layouteditor 的
                                              # 拖拽与 tst_othersetdialog 的数字框宽度对 offscreen
                                              # 平台字体会差 1px/鼠标合成差异，换 Xvfb(xcb) 后全过
```

Qt5 版本冒烟：`Xvfb :77 & DISPLAY=:77 ./fantascene-dynamic-wallpaper`（Qt5 强制 `QT_QPA_PLATFORM=xcb`，
`QT_QPA_PLATFORM=offscreen` 会被 `main.cpp` 覆盖，所以要用 Xvfb）。

## 七、已知边界

- Qt5 版本**无 Wayland layer-shell**：`src/fantascene-dynamic-wallpaper.pro` 只在 Qt6 分支检测
  `/usr/include/LayerShellQt/Window`；Qt5 在 Wayland 桌面会话下通过 XWayland 以 X11 窗口方式运行（`main.cpp` 对无 LayerShell 构建强制 xcb）。
- `qtwebengine5-dev` 仅在 `i386 amd64 arm64` 声明（其它架构走 `webWidget` 回退）。
- 未适配的旧系统：Ubuntu 18.04、Debian 9（Qt 5.9 / 5.11 差异未验证；如要加需再跑一轮 OBS 迭代）。
