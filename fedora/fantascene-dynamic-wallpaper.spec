#
# spec file for package fantascene-dynamic-wallpaper (Fedora)
#
# Fedora/RHEL Qt6 包名, 依赖映射见 fedora/Fedora-Build.md
# 注意: ffmpeg 在 Fedora 官方仓库不可用(RPM Fusion), 因此为 Recommends
#

Name:           fantascene-dynamic-wallpaper
Version:        2.1.8
Release:        1%{?dist}
Summary:        Dynamic wallpaper application for Linux desktops
License:        GPL-3.0-only
URL:            https://github.com/dependon/fantascene-dynamic-wallpaper
# 取自 GitHub tag 归档 https://github.com/dependon/fantascene-dynamic-wallpaper/archive/refs/tags/%{version}.tar.gz
# OBS 使用上传到包内的同名本地 tarball, 因此 Source0 必须只写文件名
Source0:        %{name}-%{version}.tar.gz

# qmake 不使用 RPM 的编译标志, 无调试信息, 生成 debugsource 包会失败
%define debug_package %{nil}

BuildRequires:  gcc-c++
BuildRequires:  make
# Qt 6 modules: core/gui/widgets/dbus/concurrent/sql/network/openglwidgets
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtmultimedia-devel
BuildRequires:  qt6-qtcharts-devel
# Qt6 WebEngine 只随 Fedora 主架构发布: x86_64/aarch64 (F38 起), ppc64le (F43 起).
# Fedora 37 整体没有 qt6-qtwebengine-devel, s390x/ppc64 也没有;
# 缺少 WebEngine 时 .pro 自动走内置 webwidget 回退, 其余功能不受影响.
%if 0%{?fedora} >= 38
%ifarch x86_64 aarch64
BuildRequires:  qt6-qtwebengine-devel
%endif
%ifarch ppc64le
%if 0%{?fedora} >= 43
BuildRequires:  qt6-qtwebengine-devel
%endif
%endif
%endif
# lrelease-qt6 在 qt6-linguist 子包
BuildRequires:  qt6-linguist
# PKGCONFIG deps from src/fantascene-dynamic-wallpaper.pro:
#   xcb-ewmh mpv wayland-client x11 xext xrender gio-2.0 glib-2.0 gio-unix-2.0
BuildRequires:  mpv-devel
BuildRequires:  libxcb-devel
BuildRequires:  xcb-util-wm-devel
BuildRequires:  libX11-devel
BuildRequires:  libXext-devel
BuildRequires:  libXrender-devel
BuildRequires:  glib2-devel
BuildRequires:  wayland-devel
# mtdev-devel intentionally omitted: the project does not link libmtdev
# (not part of PKGCONFIG in src/fantascene-dynamic-wallpaper.pro), and on
# Fedora 39-41 OBS cannot fetch it from the (now dead) upstream mirror.
# mpv-devel / libavdevice-free pull in libjack.so.0 and libvpl.so.2, which
# have several providers on older Fedora (jack-audio-connection-kit vs
# pipewire-jack-audio-connection-kit, libvpl vs oneVPL).  Pin one provider
# so OBS does not stop with "have choice for ...".
# Fedora 39/40: pipewire-jack-audio-connection-kit binary is not cached in
# OBS's EOL repos, use the jack-audio-connection-kit provider instead.
%if 0%{?fedora} == 39 || 0%{?fedora} == 40
BuildRequires:  jack-audio-connection-kit
%else
BuildRequires:  pipewire-jack-audio-connection-kit
BuildRequires:  pipewire-jack-audio-connection-kit-devel
%endif
# oneVPL/libvpl 只有 x86_64 版本, 别的架构不会触发该 choice
%if 0%{?fedora} && 0%{?fedora} <= 41
%ifarch x86_64
BuildRequires:  oneVPL
%endif
%endif
# LayerShellQt (optional at build time, detected via header check).
# Fedora < 40 only ships the Qt5 based layer-shell-qt (5.26-5.27); the project
# is Qt6 only, so do not pull it there, otherwise the header check enables an
# incompatible Qt5 library and old versions lack the Qt6 era APIs.
# On Fedora 41 aarch64 the layer-shell-qt-devel binary is not cached in OBS's
# EOL repo either, so only use it on F41 x86_64 and F42+.
%if 0%{?fedora} >= 42
BuildRequires:  layer-shell-qt-devel
%else
%if 0%{?fedora} == 41
%ifarch x86_64
BuildRequires:  layer-shell-qt-devel
%endif
%endif
%endif

Requires:       wget
Requires:       aria2
# Qt SQL uses the SQLite driver for the local playlist/history database
# (shipped in qt6-qtbase on Fedora)
Requires:       qt6-qtbase%{?_isa}
# ffmpeg only in RPM Fusion, video conversion helper uses it if present
Recommends:     ffmpeg
Recommends:     mpv
Recommends:     gstreamer1-plugins-good

%description
Fantascene Dynamic Wallpaper is a Qt-based dynamic wallpaper application.
It renders videos, web pages and images as the desktop background with
multi-monitor support, playlist management and online wallpaper download,
using mpv for video playback and LayerShellQt/Wayland or X11 for
integration with the desktop.

%prep
%autosetup -p1 -n %{name}-%{version}

%build
export LC_ALL=C.UTF-8
mkdir -p build
pushd build
qmake6 "DEFINES+=VERSION=%{version}" ..
popd
%make_build -C build

%install
export LC_ALL=C.UTF-8
%make_install INSTALL_ROOT=%{buildroot} -C build

%files
%license LICENSE LICENSE.desktop-file-memos LICENSE.mpv LICENSE.qt5platform-pluins
%doc README.md README_zh.md
%{_bindir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/applications/%{name}-xcb.desktop
%{_datadir}/icons/%{name}.png
%{_datadir}/dbus-1/services/com.deepin.dde.fantascene.service
%dir %{_datadir}/%{name}
%{_datadir}/%{name}/translations
%{_datadir}/%{name}/normal

%changelog
* Sun Dec 27 2026 liuminghang <liuminghang0821@gmail.com> - 2.1.8-1
- Update to 2.1.8: 3+ screen multi-screen support, PerScreen mode,
  hotplug auto-play, pure-Wayland startup crash fix, Rawhide Qt 6.11
  build fix (missing QFileInfo include)
- Make qt6-qtwebengine-devel conditional on Fedora >= 38 and arches that
  ship it (x86_64/aarch64, ppc64le from F43)
- Pin pipewire-jack-audio-connection-kit (F37/38, F41+) and
  jack-audio-connection-kit (F39/F40), plus oneVPL (F38-F41 x86_64),
  to resolve OBS dependency choices and avoid fetching binaries that
  OBS can no longer download for EOL Fedora repos
- Drop unused mtdev-devel BuildRequires (libmtdev is not linked)
- Only use LayerShellQt on Fedora >= 42 and F41 x86_64 (F37-39 only
  ship the Qt5-based package, F41 aarch64 binary is unavailable in OBS)
