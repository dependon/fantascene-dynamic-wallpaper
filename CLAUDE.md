# CLAUDE.md

Guidance for AI assistants / developers working in this repository.
**Start with [`doc/AI交接速览.md`](doc/AI交接速览.md)** (Chinese one-page handover: current state, commands, architecture, pitfalls). This file is the English quick reference.

## Project Overview

Fantascene Dynamic Wallpaper is a Linux desktop dynamic wallpaper application written in C++ (Qt 6, C++17) that renders videos (mpv), images and web pages as the desktop background. The same tree also compiles with **Qt 5 (5.11+, no LayerShell/Wayland)** for the legacy OBS package `fantascene-debian.10` (see `debian-qt5/README.md`). It supports X11 and Wayland (LayerShellQt), 3+ monitors, per-screen wallpapers, desktop widgets (time / network / CPU / memory / audio visualizer), an online wallpaper library, and 29 UI languages.

- Current version: **2.1.8** (`APP_VERSION` in `src/application.h`, `setApplicationVersion` in `src/main.cpp`, `debian/changelog` top entry, `opensuse/fantascene-dynamic-wallpaper.spec` `Version:`). Keep all four in sync when releasing.
- Remote: `origin` = Gitee `liuminghang/fantascene-dynamic-wallpaper` (GitHub is a mirror).

## Build & Test

```bash
# Linux unit tests (required before commit; must print ALL UNIT TESTS PASSED)
./tests/run_tests.sh

# Translation completeness (29 languages, 589 strings each)
python3 tests/check_translations.py

# Build (Linux)
mkdir -p build && cd build && qmake6 .. && make -j"$(nproc)"
# binary: build/src/release/fantascene-dynamic-wallpaper

# Local install / Debian package
sh start_makeLocal.sh
sh start_deb.sh

# openSUSE RPM (deps: opensuse/openSUSE-Build.md)
opensuse/build_opensuse.sh rpm
```

- Qt >= 6.5 is required for the Qt6 build (Qt 6.8+ for `fantascene-debian.testing`). Key modules: widgets, dbus, concurrent, sql, network, multimedia(+widgets), openglwidgets, charts (optional), webenginewidgets (optional, falls back to a stub `webWidget`), mpv (`PKGCONFIG += mpv`), xcb-ewmh, wayland-client, LayerShellQt (optional, `/usr/include/LayerShellQt/Window`).
- **Qt5 legacy build** (`fantascene-debian.10`, Debian 10/11, Ubuntu 20.04/22.04, Raspbian 10/11): `qmake` (Qt5) instead of `qmake6`; builds with `qt5-qmake qtbase5-dev qtmultimedia5-dev qttools5-dev-tools qtwebengine5-dev`; LayerShell/Wayland is Qt6-only, Qt5 runs on X11/XWayland. Keep new code compilable with Qt 5.11: use guards in `src/qtcompat.h` (`FS_SKIP_EMPTY_PARTS`, `FS_SPLIT_COMMAND`) and `#if QT_VERSION >= QT_VERSION_CHECK(...)` for newer APIs.
- On Windows only a subset of Qt tests can run; full suite and packaging run on the Linux test VM (`debain_testing`, see handover doc).
- **Commit rules**: every feature/fix needs Qt Test coverage, registered in both `tests/tests.pro` and `tests/run_tests.sh`. Enable the hook once per clone: `git config core.hooksPath .githooks`. Details in `CONTRIBUTING.md`.

## Architecture

- **Entry**: `src/main.cpp` — logging to `~/.cache/fantascene/log/`, single-instance `QLockFile`, D-Bus service, translation loading, `Application` + settings window (1024x700, resizable/maximizable).
- **Application** (`src/application.{h,cpp}`): global state, screen/wallpaper management, config persistence, desktop-environment detection in `CheckSystem()` (X11 window enumeration runs **only when the Qt platform is `xcb`**).
- **Wallpaper** (`src/wallpaper.{h,cpp}`): top-level wallpaper window spanning the virtual desktop (X11) or one LayerShell surface per output (Wayland); local-coordinate viewports per screen; manages media/web renderers and applies screen plans in `applyMultiScreenPlans()`.
- **Multi-screen core** (`src/multiscreen/`, platform-independent, unit-tested):
  - `screentopology` — topology monitor with 300 ms debounce, stable `ScreenId` (EDID → vendor/model/connector → connector), rebinding;
  - `displayplanner` — pure `DisplayPlanner::plan()` for Copy / Extend / PerScreen / Manual, local rects, decoder budget (non-primary screens downgraded first);
  - `screenconfig` — `ScreenProfiles` v2 JSON in QSettings key `WallPaper/ScreenProfiles` (≤256 KB, ≤32 screens), legacy migration, backup validation;
  - `playbackfanout` — `ScreenPlaybackFanout : PlaybackRenderer` aggregating all screen renderers under one `PlaybackController`.
- **Runtime**: `src/runtime/` holds `PlaybackController`, `PresenceService` (fullscreen/battery/lock policy), `layoutgeometry`, `backupcodec`, `wallpapertypes` (`isWebWallpaper` shared by backends).
- **Media**: `src/media/` (`MediaPluginWidget` wraps MPV or Qt Multimedia; image/transition widgets).
- **Desktop widgets**: `src/othertools/` (time, network, CPU, memory, audio visualizer, layout editor, per-widget card backgrounds).
- **Desktop icons**: `src/desktop/` (built-in icon view for environments where wallpaper and icons cannot be separated).
- **Online/download**: `src/download/` (HTTP client/download/upload), `src/listview/` (online library, Spark repository, lists).
- **Persistence**: `src/ini/` (INI settings) and `src/db/` (SQLite playlist/history).
- **Settings UI**: `src/settingwindow.*` and per-page widgets (`othersetdialog`, etc.); all former dialogs are in-page now.
- **Translations**: `src/translations/fantascene-dynamic-wallpaper_<lang>.ts`, 29 languages, 589 strings each; `.pro` detects `lrelease` / `lrelease6` / `/usr/lib/qt6/bin/lrelease`.

### Screen modes (`src/data.h`)

`IdCopyScreen` (clone), `IdlayoutScreen` (extend across screens), `IdPerScreen` (independent wallpaper per screen), `IdManualSet` (manual). D-Bus service `com.deepin.dde.fantascene` exposes legacy controls plus `setScreenFile(QString,QString)` and `listScreens()`.

### Desktop environment compatibility

`Application::CheckSystem()` distinguishes DDE 23, GXDE, UKUI, LingMo and applies workarounds (X11 desktop window handling, etc.).

## Release / Packaging

- **GitHub Actions** (`.github/workflows/ci.yml`): pushes to `master` touching `src/**`, `tests/**`, `debian/**`, `build-appimage.sh` run tests + amd64/arm64 deb + AppImage, then move tag `latest` and refresh the rolling `latest` Release (English notes). Only `v*` tags attach versioned assets to a release; `2.1.8`-style tags are source markers.
- **Debian**: `debian/` (debhelper, `VERSION` from changelog). Compatible: Debian 13+, GXDE OS 25, Ubuntu 25.04+ (needs Qt ≥ 6.8.2).
- **AppImage**: `build-appimage.sh`, `doc/appimage打包方案/`; requires glibc ≥ 2.39 (Ubuntu 24.04+, Debian 13+).
- **OBS RPM**: https://build.opensuse.org/package/show/home:liuminghang/fantascene-dynamic-wallpaper — upload `fantascene-dynamic-wallpaper-<ver>.tar.gz` (from `git archive --prefix=fantascene-dynamic-wallpaper-<ver>/ <tag>`), `opensuse/fantascene-dynamic-wallpaper.spec`, and the package `.changes`; use `osc` or the OBS REST API (see handover doc §4; Windows curl needs `--ssl-no-revoke`). **Never store the OBS password in the repo.**
  - Always convert uploaded text files to LF (`sed -i 's/\r$//'`); CRLF breaks `%prep` with `$'\r': command not found`.
  - `qt6-webengine*-devel` BuildRequires are skipped on `i586`/`%arm` (32-bit ports lack WebEngine; code falls back to non-WebEngine `webWidget`).
  - 2.1.8 verified on Tumbleweed: x86_64, aarch64, i586, armv7l, riscv64 published; armv6l / loongarch64 / aarch64_ilp32 blocked by OBS repo/infrastructure issues.

## Development Notes / Pitfalls

- X11 window enumeration must be guarded: pure Wayland (no XWayland) has empty `DISPLAY`; `setdesktop.cpp` helpers tolerate a null `Display*`.
- QSettings INI seeding: JSON strings must be written as a single quoted value with inner quotes/backslashes escaped.
- Fullscreen pause logic has a 400 ms debounce — inject a virtual clock in tests.
- `lupdate` on deepin is Qt5: use `/usr/lib/qt6/bin/lupdate`.
- New test `.pro` files need the right `INCLUDEPATH` (e.g. `$$PWD/../../src/multiscreen`, `$$PWD/../../src/runtime`).
- Docs convention: design notes go in `doc/<topic>/` with images under `images/`; update `doc/代码架构说明.md` when architecture/tests change; handover summary lives in `doc/AI交接速览.md`.
- Open items: multi-screen M2/M3 (per-screen X11 windows to remove L-shaped holes, per-screen rotation stagger, audio-active-screen/fullscreen pause scope toggles) and real-hardware multi-monitor verification (EDID, fractional scaling, KWin/GNOME/deepin). See workspace `多屏能力升级_优化计划.md` / `多屏能力升级_实施报告.md` (outside git).
