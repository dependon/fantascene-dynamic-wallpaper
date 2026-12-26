# Fantascene-dynamic-wallpaper

**Animated wallpaper manager for X11 and Wayland on Linux** — video, web and image wallpapers, multi-monitor setups, desktop widgets, playback policies, render effects and an online wallpaper library, all in one lightweight app.

- Official website: [https://www.fantacy.online](https://www.fantacy.online)
- Download latest build: [GitHub Releases `latest`](https://github.com/dependon/fantascene-dynamic-wallpaper/releases/tag/latest)
- Other languages: [English](README.md) · [中文](README_zh.md)
- Update log: [English](md/UpdateLog.md) · [中文](md/UpdateLog_zh.md)

## Features

### Wallpapers & rendering

- **Video wallpapers** powered by mpv (≥ 29) and **web wallpapers** rendered with Qt WebEngine, plus plain **image wallpapers**.
- **Native Wayland**: LayerShellQt creates one background-layer surface per output, supporting monitor hot-plugging and separate primary/secondary wallpapers (see [Wayland.md](./md/Wayland.md)). Your compositor must support `zwlr_layer_shell_v1`. On X11 the desktop-window implementation is used.
- **Image slideshow (material library)**: pick a folder of images and switch them on a timer with configurable interval, playback order and transition; supports JPG / PNG / GIF / WebP / APNG / BMP / SVG. Turning it off restores your current wallpaper.
- **Picture effects & filling**: brightness, contrast, saturation, gamma, sharpen, blur and darken, plus cover / fit / stretch / tile fill modes. Changes apply immediately with a live preview and one-click reset.
- **Per-wallpaper controls**: volume, transparency, custom window geometry and aspect ratio, plus a tray screenshot action.

### Playback policy & power saving

- **Fullscreen auto-pause**: pause the dynamic wallpaper while selected apps are fullscreen (Tencent Meeting, Zoom, Feishu, Teams, OBS, Steam) and resume automatically when you leave.
- **Battery saver**: cap the frame rate to 30 fps (recommended) or 15 fps while on battery and restore instantly when plugged in.
- **Low-battery pause**: stop playback below a configurable battery threshold.
- **Lock screen & suspend**: pause while locked or suspended and resume on return; if playback cannot resume within the timeout, a static first frame is shown automatically.

### Desktop widgets

Optional overlay widgets on the desktop, configured in **Other Display Tools**:

| Widget | What it shows |
|---|---|
| Clock | Real-time time display with format, font, size, color and transparency |
| CPU | Live CPU usage |
| Memory | Live memory usage |
| Network | Upstream / downstream speed with automatic KB/s · MB/s units and separate colors |
| Audio visualizer | Reaction to the system audio output |

**Audio visualizer**

- 4 styles: spectrum bars, mirror bars, rhythmic wave and ring rhythm.
- 5 palettes: Neon, Rainbow, Ice Blue, Warm Orange and Custom.
- 16–96 frequency bands, adjustable sensitivity and smoothing presets.
- Bar and stroke widths scale automatically with the band count and widget size (the ring style looks best in a square size).
- Captures system audio output loopback only (`parec` / `pw-cat`): no microphone input and nothing is written to disk.
- Falls back to a thin line when silent or when no audio service is available, and stops its animation timer while idle — active 30 fps, idle reduced updates, near-zero CPU at rest.

**Layout editor**

- Arrange all widgets on the desktop per screen with a grid-snapping canvas and edge snapping.
- 9-grid anchors, safe-area guide, undo / redo, reset to default, keyboard nudges (arrow keys 1 px, Shift+arrow 10 px; Esc to cancel, Enter to confirm).

**Component-level card backgrounds**

- Every widget has its own card background switch and background color, all off by default.
- A disabled switch or fully transparent color draws no card; light backgrounds automatically switch text to dark.

### Wallpaper library, downloads & uploads

- **Online wallpaper library** with search; metadata is fetched over **HTTP/JSON** (default `http://server.fantacy.online:26669`, override with `FANTASCENE_HTTP_BASE`; the legacy TCP protocol remains available as a build switch).
- **Download manager**: queued downloads with progress, cancel, stall detection (45 s without data) and 15-minute timeout, built-in or external download tools, and a list of third-party download channels.
- **Upload & submission**: from the online wallpaper page, submit either a local video (MP4 / MKV / MOV, up to 300 MB, auto-sharded above 32 MB) or a direct video URL, with title, description, category and author. Submissions enter a moderation queue and appear after approval.
- **Wallpaper history & playlists**, **Spark Hub** integration and quick screenshot from the tray menu.

### Settings, backup & localization

- Single-window settings with embedded pages: wallpapers (local, history, online, downloads), other display tools, Wallpaper Engine plugin, advanced settings and help.
- **More settings**: dark / white theme, language, desktop display options (show desktop icons, layer placement, desktop transparency, event penetration, wallpaper transparency), video FPS / decoder / VO, per-screen default URL, current workspace / desktop modes, restore normal wallpaper and start at login.
- **Backup & restore**: export all settings as a readable `.fanta.json` (read back and verified after export), import with preview and diff, merge (whitelisted keys only) or replace, automatic backup before import, and one-click undo.
- **29 UI languages** (listed below). Translation files are complete and checked in CI.

### Tests & CI

- Qt Test unit suites run offscreen (`tests/run_tests.sh`) plus a translation integrity check (`tests/check_translations.py`); a pre-commit hook is included.
- GitHub Actions builds and tests inside Debian 13 (trixie) containers, then packages **amd64 / arm64 `.deb`** and **x86_64 / aarch64 `.AppImage`**. Every push to `master` refreshes the rolling `latest` release; `v*` tags publish versioned releases.

## Download & install

### GitHub Releases (rolling latest build)

Development builds are rebuilt automatically on every `master` push and published as a regular GitHub release with the `latest` tag; formal releases keep `v*` tags.

- Download page: https://github.com/dependon/fantascene-dynamic-wallpaper/releases/tag/latest
- Assets:
  - `fantascene-dynamic-wallpaper_amd64.deb` (Debian package, x86_64)
  - `fantascene-dynamic-wallpaper_arm64.deb` (Debian package, ARM64)
  - `fantascene-dynamic-wallpaper_x86_64.AppImage` (portable AppImage, x86_64)
  - `fantascene-dynamic-wallpaper_aarch64.AppImage` (portable AppImage, ARM64)
  - `SHA256SUMS`, `BUILD-INFO.txt` (version, commit, build time, run link, compatibility info)

| Format | Compatibility |
|---|---|
| `.deb` (amd64 / arm64) | Built on Debian 13 (trixie) with Qt 6.8.2; works on Debian 13+, GXDE OS 25 and Ubuntu 25.04+. **Not compatible with Ubuntu 24.04** (ships Qt 6.4.2, which does not satisfy `libqt6core6t64 >= 6.8.2`) — use the AppImage there. |
| `.AppImage` (x86_64 / aarch64) | Bundles Qt and runtime libraries, no system Qt needed. Highest GLIBC symbol in the bundle is 2.39, so it requires glibc ≥ 2.39 and works on Ubuntu 24.04+, Debian 13+, GXDE OS 25. |

```bash
# Debian package
sudo apt install ./fantascene-dynamic-wallpaper_amd64.deb

# AppImage
chmod +x fantascene-dynamic-wallpaper_x86_64.AppImage
./fantascene-dynamic-wallpaper_x86_64.AppImage

# Verify checksums
sha256sum -c SHA256SUMS
```

Release notes and metadata are written in English for an international audience.

### Open Build Service & distro packages

Packages for Debian testing, Ubuntu 18+, Fedora, openSUSE and others are available from OBS (recommended for distribution-native installs):

[https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper](https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper)

- **Arch Linux / Manjaro**: `yay -S fantascene-dynamic-wallpaper-git` or `yay -S fantascene-dynamic-wallpaper`
- **Fedora / openSUSE**: use the OBS packages above

### Legacy builds

- Legacy AppImage (1.9.8, packed on Ubuntu 16.04, older mpv with higher crash risk when switching web wallpapers): https://sourceforge.net/projects/fantascene-dynamic-wallpaper/files/1.9.8/ — prefer the `.deb` or the current GitHub Releases build when available.
- Windows demo: https://sourceforge.net/projects/fantascene-dynamic-wallpaper/files/1.9.1/

## Runtime requirements

- Qt 6 for native Wayland / LayerShell builds; Qt 5 is still supported for X11 builds.
- LayerShellQt and Qt Wayland for native Wayland multi-monitor support.
- mpv ≥ 29.0.
- For the audio visualizer, install `pulseaudio-utils` (`parec`) or `pipewire-bin` (`pw-cat`); both are listed in the `.deb` `Recommends`.

## Build from source

### Debian / Ubuntu / Deepin

```bash
git clone https://gitee.com/liuminghang/fantascene-dynamic-wallpaper
cd fantascene-dynamic-wallpaper
sh qt6-build.sh
```

### Build a .deb package

```bash
git clone https://gitee.com/liuminghang/fantascene-dynamic-wallpaper
cd fantascene-dynamic-wallpaper
sh start_deb.sh
```

### Tests & pre-commit hook

```bash
./tests/run_tests.sh
python3 tests/check_translations.py

# enable automatic test run before every commit
git config core.hooksPath .githooks
```

New features must come with unit tests and bug fixes with regression tests; see [CONTRIBUTING.md](./CONTRIBUTING.md) and the [build, test & release guide](./doc/构建测试与发布流程.md).

## Supported languages

29 UI languages, machine translated and kept in sync (every `.ts` file carries the same 585 messages):

English, 中文, 繁體中文（中国台湾）, 繁體中文（中国香港）, Español, Polski, 日本語, Deutsch, 한국어, Italiano, Français, Русский, Português, Português (Brasil), Suomi, Tiếng Việt, Türkçe, ภาษาไทย, Magyar, Svenska, Slovenčina, Română, Bahasa Melayu, Nederlands, Eesti keel, Български, Čeština, Dansk sprog, Ελληνική γλώσσα.

If possible, please submit updates for `.ts` files to help us improve the translations.

## Wiki

https://github.com/dependon/fantascene-dynamic-wallpaper/wiki

## FAQ: dual icons on some Ubuntu desktops

Solution: turn off desktop display in **More Settings**.

The double icon appears because the app draws a desktop layer at the bottom. On most desktops the icons and wallpaper are separate layers and our app only provides the wallpaper. On some Ubuntu layouts (MATE / Unity style) icons and wallpaper are a single layer; the app can emulate a simple desktop, but that layer ends up under the icon layer. Turn off desktop display in **More Settings** and native icons stay on top.

## How it works

MPV windows and WebEngine-managed windows are set to desktop properties (bottom layer). When wallpaper and icons are separated, the app does not need to draw its own desktop; when they are merged into one surface, a desktop layer is required. This is also why native desktops without a public interface cannot be fully replaced.

## Credits

The inspiration comes from the deepin desktop `dde-desktop`. After modifying its source we could make the wallpaper transparent over D-Bus, which became our first version of dynamic wallpaper. Later, because recompiling `dde-desktop` for every change was painful, we wrote a general-purpose desktop implementation instead.

## Thanks

Thanks [shenmo](https://gitee.com/spark-store-project) for great support. [Welcome to Spark Store, a community app store built for Linux distribution](https://www.spark-app.store)

Thanks [taotieren](https://github.com/taotieren) for help on Arch.

Thanks [gesangtome](https://github.com/gesangtome) for fixing some project bugs.

Thanks [Akiba illusion](https://github.com/AkibaIllusionLinux) for great support.

Thanks [raspin0](https://github.com/raspin0) for the Polish translation.

Thanks [Alvaro samudio](https://github.com/alvarosamudio) for the Spanish translation.

Thanks [M0rtzz](https://github.com/M0rtzz) for the `pkg2mp4.md` guide.

Thanks [lisuke](https://github.com/lisuke) for bug fixes.

Thanks [gfdgd_xi](https://github.com/lisuke) for solving LoongArch build issues. Welcome to [GXDE OS](https://www.gxde.top/).

Thanks [SoHugePenguin](https://github.com/SoHugePenguin) for the dark style QSS and UX improvements.

## Contribute

Contributions are always welcome — please open a pull request or issue if needed. Run the full test suite before submitting.

## Extremely simple example

A minimal reference implementation with a simple code structure: https://github.com/dependon/simple-wallpaper

## License

```
COPYRIGHT (C) 2020-2024 LIUMINGHANG <liuminghang0821@gmail.com>
```

THE PROJECT IS RELEASED UNDER THE:

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://raw.github.com/dependon/fantascene-dynamic-wallpaper/master/LICENSE)

## Screenshots

#### Manjaro Xfce4
<img src="https://s4.ax1x.com/2022/02/24/biMa9I.gif" alt="show" />

#### Manjaro KDE
<img src="https://s4.ax1x.com/2022/02/24/biMN4A.gif" alt="show" />

#### Cutefish
<img src="https://s4.ax1x.com/2022/02/24/biKHpt.gif" alt="show" />

#### Ubuntu
<img src="https://s4.ax1x.com/2022/02/24/biuJKO.gif" alt="show" />
