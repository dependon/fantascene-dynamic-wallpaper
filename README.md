# Fantascene-dynamic-wallpaper

**Animated wallpaper manager for X11 and Wayland on Linux** — video, web and image wallpapers, multi-monitor support, desktop widgets, playback policies, picture enhancements and an online wallpaper library, lightweight and ready to use.

- Official website: [https://www.fantacy.online/](https://www.fantacy.online/)
- Download latest build: [GitHub Releases `latest`](https://github.com/dependon/fantascene-dynamic-wallpaper/releases/tag/latest)
- Other languages: [English](README.md) · [中文项目介绍](README_zh.md)
- Update log: [English](md/UpdateLog.md) · [中文日志](md/UpdateLog_zh.md)

## Features

### Wallpapers & rendering

- **Video wallpapers** powered by mpv (≥ 29), **web wallpapers** rendered with Qt WebEngine, and plain **image wallpapers**.
- **Native Wayland**: LayerShellQt creates one background-layer surface per output, supporting monitor hot-plugging and separate primary/secondary wallpapers (see [Wayland.md](./md/Wayland.md)); your compositor must support `zwlr_layer_shell_v1`. On X11 the existing desktop-window implementation is used.
- **Multi-monitor modes**: Copy (mirror), Extend (span across the virtual desktop), PerScreen (independent wallpaper per monitor with stable EDID/connector/geometry rebinding across hot-plug and port swaps), and Manual (custom region); supports 3+ monitors, negative coordinate layouts, a configurable concurrent video decoder budget, and D-Bus `setScreenFile` / `listScreens`.
- **Image slideshow (material library)**: choose an image folder and switch images automatically with a configurable interval, order and transition; supports JPG / PNG / GIF / WebP / APNG / BMP / SVG. Turning it off restores the current wallpaper.
- **Picture effects & fill modes**: brightness, contrast, saturation, gamma, sharpen, blur and darken, plus cover / fit / stretch / tile fill modes; changes apply immediately, with a live preview and one-click reset.
- **Per-wallpaper controls**: volume, transparency, custom window geometry and aspect ratio, plus one-click screenshot from the tray.

### Playback policy & power saving

- **Fullscreen auto-pause**: pause the dynamic wallpaper while a selected app is fullscreen (Tencent Meeting, Zoom, Feishu, Teams, OBS, Steam) and resume automatically after leaving fullscreen.
- **Battery saver**: drop to 30 fps (recommended) or 15 fps on battery, and restore immediately when plugged in.
- **Low-battery pause**: stop playback when the battery drops below the configured threshold.
- **Lock screen & suspend**: pause and suspend timing while locked or suspended, then resume on return; if playback cannot resume within the timeout, a static first frame is shown automatically.

### Desktop widgets

Configured in **Other Display Tools**, optional widgets can be overlaid on the desktop:

| Widget | What it shows |
|---|---|
| Clock | Real-time clock, with format, font, size, color and transparency |
| CPU | Live CPU usage |
| Memory | Live memory usage |
| Network | Upstream / downstream speed with automatic KB/s · MB/s units and separate colors for each direction |
| Audio visualizer | A dynamic audio wave that follows the system audio output |

**Audio visualizer**

- 4 styles: spectrum bars, mirror bars, rhythmic wave, ring rhythm.
- 5 palettes: Neon, Rainbow, Ice Blue, Warm Orange, Custom.
- 16–96 frequency bands, with adjustable sensitivity and smoothing presets.
- Bar / stroke width adapts automatically to the band count and widget size (the ring style looks best in a square size).
- Captures only the system audio output (`parec` / `pw-cat` loopback monitoring) — no microphone input and nothing written to disk.
- Falls back to a thin line when silent or when no audio service is detected; stops its refresh timer while idle — 30 fps when active, reduced frame rate when silent, near-zero usage at rest.

**Desktop layout editor**

- Adjust the position of all desktop widgets per screen; the canvas supports grid snapping and edge snapping when dragged near an edge.
- 9-grid anchors, safe-area guides, undo / redo, reset to default; keyboard nudges (arrow keys 1 px, Shift 10 px), Esc to cancel, Enter to confirm.

**Component-level card backgrounds**

- Every widget has its own card background switch and background color, all off by default.
- When the switch is off or the color is fully transparent, no card is drawn; light backgrounds automatically switch to dark text.

### Wallpaper library, downloads & uploads

- **Online wallpaper library**: searchable, with metadata fetched over **HTTP/JSON** by default (`http://server.fantacy.online:26669`, overridable with the `FANTASCENE_HTTP_BASE` environment variable; the old TCP protocol is kept as a build switch).
- **Download manager**: queued downloads with progress, cancel, stall detection (45 s without data) and a 15-minute timeout; supports built-in or external download tools and provides a list of third-party download channels.
- **Upload submission**: on the online wallpaper page, submit a local video (MP4 / MKV / MOV, up to 300 MB, auto-sharded above 32 MB) or a direct video URL, with title, description, category and author; submissions enter the moderation queue and only appear in the wallpaper list after approval.
- **Wallpaper history & playlists**, **Spark Hub** entry, and quick screenshot from the tray menu.

### Settings, backup & multi-language

- Single-window settings with embedded pages: wallpapers (local, history, online, downloads), other display tools, Wallpaper Engine plugin, advanced settings and help.
- **More settings**: dark / light theme, language, desktop display (show desktop icons, window layer, desktop transparency, event penetration, wallpaper transparency), video frame rate / decoder / VO, default wallpaper path per screen, current workspace / current desktop mode, restore normal wallpaper, start on login.
- **Backup & restore**: export all settings to a readable `.fanta.json` (read back and verified right after export); import with preview and diff, merge (whitelisted keys only) or replace, automatic backup before import, and one-click undo.
- **29 UI languages** (listed below); translation files are complete and verified in CI.

### Tests & CI

- Qt Test unit tests (run offscreen via `tests/run_tests.sh`) and a translation integrity check (`tests/check_translations.py`); the repository ships a pre-commit hook.
- GitHub Actions runs tests and builds inside Debian 13 (trixie) containers, producing **amd64 / arm64 `.deb`** and **x86_64 / aarch64 `.AppImage`**; every push to `master` updates the rolling `latest` Release, and `v*` tags publish formal releases.

## Download & install

### GitHub Releases (rolling latest build)

Development builds are automatically updated on GitHub Releases after every push to `master` (tag `latest`, shown as a regular Release); formal releases keep using `v*` tags.

- Download page: https://github.com/dependon/fantascene-dynamic-wallpaper/releases/tag/latest
- Assets:
  - `fantascene-dynamic-wallpaper_amd64.deb` (Debian package, x86_64)
  - `fantascene-dynamic-wallpaper_arm64.deb` (Debian package, ARM64)
  - `fantascene-dynamic-wallpaper_x86_64.AppImage` (portable AppImage, x86_64)
  - `fantascene-dynamic-wallpaper_aarch64.AppImage` (portable AppImage, ARM64)
  - `SHA256SUMS`, `BUILD-INFO.txt` (version, commit, build time, run link and compatibility info)
- Compatibility:
  - `.deb` (amd64 / arm64): built on Debian 13 (trixie) / Qt 6.8.2; works on Debian 13+, GXDE OS 25, Ubuntu 25.04+. Ubuntu 24.04 ships Qt 6.4.2 and cannot satisfy `libqt6core6t64 >= 6.8.2`, so the deb cannot be installed there; use the AppImage instead.
  - `.AppImage` (x86_64 / aarch64): bundles Qt and runtime libraries, no dependency on the system Qt; the highest GLIBC symbol in the bundle is 2.39, so it requires glibc >= 2.39 and works on Ubuntu 24.04+, Debian 13+, GXDE OS 25.

```bash
# Install the deb
sudo apt install ./fantascene-dynamic-wallpaper_amd64.deb

# Run the AppImage
chmod +x fantascene-dynamic-wallpaper_x86_64.AppImage
./fantascene-dynamic-wallpaper_x86_64.AppImage

# Verify files
sha256sum -c SHA256SUMS
```

Release titles, notes and metadata are written in English for readers from different countries.

### Open Build Service & distro packages

Packages for Debian testing, Ubuntu 18+, Fedora, openSUSE and other distributions are provided by OBS (prefer the distro-native package when available):

[https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper](https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper)

- **Arch Linux / Manjaro**: `yay -S fantascene-dynamic-wallpaper-git` or `yay -S fantascene-dynamic-wallpaper`
- **Fedora / openSUSE / CentOS Stream**: use the OBS packages above

### Legacy builds

- Legacy AppImage (1.9.8, packaged on Ubuntu 16.04, compatible with most versions but ships an old mpv with a higher chance of crashing when switching web wallpapers): https://sourceforge.net/projects/fantascene-dynamic-wallpaper/files/1.9.8/ — prefer the deb or the current GitHub Releases build when available.
- Windows simple demo: https://sourceforge.net/projects/fantascene-dynamic-wallpaper/files/1.9.1/

## Runtime requirements

- Qt 6 is required for native Wayland / LayerShell builds; Qt 5 is still usable for X11 builds.
- Native Wayland multi-monitor support requires LayerShellQt and Qt Wayland.
- mpv ≥ 29.0.
- The audio visualizer requires `pulseaudio-utils` (`parec`) or `pipewire-bin` (`pw-cat`); the deb already lists both in `Recommends`.

## Build from source

### Debian / Deepin / Others

```bash
git clone https://gitee.com/liuminghang/fantascene-dynamic-wallpaper
cd fantascene-dynamic-wallpaper
sh qt6-build.sh
```

### Building the deb package

```bash
git clone https://gitee.com/liuminghang/fantascene-dynamic-wallpaper
cd fantascene-dynamic-wallpaper
sh start_deb.sh
```

### Unit tests & commit hook

```bash
./tests/run_tests.sh
python3 tests/check_translations.py

# Enable the pre-commit hook to run the full test suite automatically
git config core.hooksPath .githooks
```

New features must include corresponding unit tests, and bug fixes must include regression tests; see [CONTRIBUTING.md](./CONTRIBUTING.md) and the [build, test & release guide](./doc/构建测试与发布流程.md).

## Supported languages

29 UI languages, currently machine translated and kept in sync (every `.ts` file carries 589 messages):

English, 中文, 繁體中文（中国台湾）, 繁體中文（中国香港）, Español, Polski, 日本語, Deutsch, 한국어, Italiano, Français, Русский, Português, Português (Brasil), Suomi, Tiếng Việt, Türkçe, ภาษาไทย, Magyar, Svenska, Slovenčina, Română, Bahasa Melayu, Nederlands, Eesti keel, Български, Čeština, Dansk sprog, Ελληνική γλώσσα.

If possible, please submit updates to `.ts` files to help us improve the translations.

## Wiki

https://github.com/dependon/fantascene-dynamic-wallpaper/wiki

## FAQ: dual icons on some Ubuntu desktops

Solution: turn off desktop display in **More Settings**.

The dual-icon issue happens because the app draws a desktop layer at the very bottom: on most systems icons and wallpaper are separate, and the app only acts as the wallpaper; on some Ubuntu desktops (MATE / Unity style) icons and wallpaper are a single window and cannot be split, so the simple desktop emulated by the app ends up underneath the icon layer. Turn off desktop display in **More Settings** and the native icon layer displays normally.

## Principle

MPV windows and WebView-managed windows are set to desktop properties (bottom layer). When wallpaper and icons are separate, the app does not need to provide a desktop itself; when they are merged into one surface, a desktop layer is needed, otherwise it cannot be implemented (which is why native desktops cannot be fully replaced unless an official interface is provided).

## Origins

The inspiration came from the deepin desktop `dde-desktop`. After modifying its source code, we could make the wallpaper transparent via D-Bus, which became the first version of dynamic wallpaper. Later, because recompiling `dde-desktop` for every change was too painful, we wrote our own general-purpose desktop implementation.

## Thanks

Thanks [shenmo](https://gitee.com/spark-store-project) for the great support. [Welcome to Spark Store, a community app store built for Linux distribution](https://www.spark-app.store)

Thanks [taotieren](https://github.com/taotieren) for help with Arch.

Thanks [gesangtome](https://github.com/gesangtome) for fixing project bugs.

Thanks [Akiba illusion](https://github.com/AkibaIllusionLinux) for the great support.

Thanks [raspin0](https://github.com/raspin0) for the Polish translation.

Thanks [Alvaro samudio](https://github.com/alvarosamudio) for the Spanish translation.

Thanks [M0rtzz](https://github.com/M0rtzz) for the `pkg2mp4.md` guide.

Thanks [lisuke](https://github.com/lisuke) for bug fixes.

Thanks [gfdgd_xi](https://github.com/gfdgd-xi) for LoongArch build support. Welcome to [GXDE OS](https://www.gxde.top/).

Thanks [SoHugePenguin](https://github.com/SoHugePenguin) for the dark-style QSS and program experience improvements.

## Contribute

Contributions are always welcome. Please open a merge request or issue when necessary; run the full test suite before submitting.

## Simplest example

Compiles with older mpv and Qt versions, with a simple code structure (suitable for embedded devices): https://github.com/dependon/simple-wallpaper

## A possible way to unpack `scene.pkg` into `.mp4`

[Steps](md/pkg2mp4.md)

## QQ group

Group number: 917552088 (for quick feedback and sharing bugs / feature requests; please note why you are joining so that spam accounts stay out)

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

[![biMxKK.gif](https://s4.ax1x.com/2022/02/24/biMxKK.gif)](https://imgtu.com/i/biMxKK)

---

## Server protocol: TCP / HTTP switch

Metadata queries for the online wallpaper list now use **HTTP/JSON** by default, so IPv4 machines can reach it over standard web ports (nginx reverse proxy on 443) without relying on public IPv6 direct connections.

### Build switch

In `src/fantascene-dynamic-wallpaper.pro`:

```pro
DEFINES += FANTASCENE_USE_HTTP   # HTTP enabled by default
```

- **HTTP enabled (default)**: `onlineclient` uses `src/download/httpclient.cpp`, translating the original pipe commands into HTTP requests.
- **TCP fallback**: comment out the line above to switch back to `src/download/tcpclient.cpp` (the original `server.fantacy.online:26667` behavior).

Both modes are fully transparent to the upper layers — `sendData()` still receives the same pipe command strings, and data still comes back through the `sigShowData` / `sigSearchTotalCount` signals, so UI code needs no changes.

### HTTP endpoint configuration

Requests go to `http://server.fantacy.online:26669` by default. Override it with an environment variable (for example when behind an HTTPS reverse proxy):

```bash
export FANTASCENE_HTTP_BASE=https://your-domain
```

### Why HTTP

The old TCP protocol separates fields with `|` and splits packets with `TTTSTART` / `TTTOVER`, but the `downloadPath` field of some videos itself contains `|`, which misaligns client parsing. JSON is immune to that problem, and standard HTTP over 80/443 is not blocked by strict network environments. The video file download channel (26668 / nginx) is unaffected and still uses the original path.

### Upload submission (HTTP mode only)

On the **Online Wallpapers** page, click **Upload** to open the submission dialog, which supports two modes:

- **Upload video file**: choose a local video; the server computes md5 and automatically generates width, height and preview images, and the video itself is uploaded to the server for staging.
- **Submit video URL**: the video is already on a CDN or elsewhere; only the direct URL is registered.

Fill in title / description / category / author and click **Submit for review**. The content enters the server-side moderation queue and **is not listed immediately** — it only appears in the wallpaper list after an administrator approves it in the review backend.

Implementation files: `src/download/uploadclient.h/.cpp` (calls `/api/upload`, multipart file + JSON URL) and `src/download/uploaddialog.h/.cpp` (submission dialog UI). The entry button is guarded by the `FANTASCENE_USE_HTTP` macro — the old TCP server has no upload API, so it is not shown in TCP mode.

The upload endpoint is fixed to `server.fantacy.online:26669` (same port as the metadata HTTP service). Submission has no authentication; review is done in the server-side web backend at `/admin` (password required).

## Testing and commit rules

- New features must include corresponding unit tests; bug fixes must include regression tests.
- Run the full test suite before every commit and make sure everything passes:

```bash
./tests/run_tests.sh
```

- The repository ships `.githooks/pre-commit`; enable it with:

```bash
git config core.hooksPath .githooks
```

Once enabled, every `git commit` automatically runs the tests and blocks the commit on any failure. See [CONTRIBUTING.md](./CONTRIBUTING.md) for details.
