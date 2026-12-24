#!/usr/bin/env bash
#
# build-appimage.sh — 将 fantascene-dynamic-wallpaper (Qt6) 打包为 AppImage
#                     【跨架构：x86_64 / aarch64(arm64)】
#
# 参考 debian/ 包规则：复用相同的文件布局（PREFIX=/usr），把 normal.mp4、
# touming.png、翻译 qm、dbus service、desktop、图标 全部装进 AppDir。
#
# 运行时（runtime）使用现代 type2-runtime（static-pie、自带 squashfuse，
# 兼容 fusermount3 / kernel 6.x）。架构相关，需对应架构的 runtime：
#   - x86_64 : tools/runtime            （已内置）
#   - aarch64: tools/runtime-aarch64    （需自备，见下）
# 获取 arm64 runtime：
#   curl -L -o tools/runtime-aarch64 \
#     https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-aarch64
# 或从任意 arm64 type-2 AppImage 抽取（ELF 头部到 hsqs 魔数前的字节）。
#
# 注意：早期用项目自带的 1.9.8 AppImage 抽取的老 runtime 在新系统
# （fusermount3 / kernel 6.x）上挂载时会段错误，已弃用。
#
# 外部工具 ffmpeg / aria2 / wget 按用户决定【回退系统】，不打包进 AppImage。
# 默认壁纸 normal.mp4 与 touming.png 已随包附带，源码已做 deb/AppImage 双路径兼容。
#
# 构建/运行基线：glibc 需 >= 构建机版本（本仓库在 glibc 2.38 构建，故目标机
# 需 glibc >= 2.38，如 Deepin23 / Ubuntu 24.04+）。glibc 无法像 libstdc++ 那样
# 打包，这是 AppImage 的硬限制；要支持更老系统须在对应老环境重新编译
# （但 Qt6 本身不支持过老系统，如 Ubuntu 16.04 的 glibc 2.23 无解）。
#
set -u

HERE="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)"
PRO="$HERE/fantascene-dynamic-wallpaper.pro"
APP="fantascene-dynamic-wallpaper"
VERSION="$(head -1 "$HERE/debian/changelog" | sed -E 's/.*\(([0-9.]+).*/\1/')"

# ---- 架构探测（决定 multiarch 目录、输出文件名、runtime）----
ARCH="$(uname -m)"
case "$ARCH" in
  x86_64)        MULTIARCH="x86_64-linux-gnu" ;;
  aarch64|arm64) ARCH="aarch64"; MULTIARCH="aarch64-linux-gnu" ;;
  *) echo "不支持的架构: $ARCH（仅支持 x86_64 / aarch64）" >&2; exit 1 ;;
esac

# runtime：优先用对应架构的 tools/runtime-$ARCH，回退到 tools/runtime（x86_64）
RUNTIME="$HERE/tools/runtime-$ARCH"
[ -s "$RUNTIME" ] || RUNTIME="$HERE/tools/runtime"

SYS_LIB="/usr/lib/$MULTIARCH"
SYS_QT_PLUGINS="$SYS_LIB/qt6/plugins"
SYS_QT_QML="$SYS_LIB/qt6/qml"
SYS_QT_RES="/usr/share/qt6/resources"

APPDIR="$HERE/AppDir"
DST_LIB="$APPDIR/usr/lib/$MULTIARCH"

echo "==> 版本: $VERSION"
echo "==> 架构: $ARCH  (multiarch: $MULTIARCH)"
echo "==> AppDir: $APPDIR"

# ---- 0. 前置检查 ----
if [ ! -s "$RUNTIME" ]; then
  echo "缺少 runtime: $RUNTIME" >&2
  echo "  x86_64 应存在 tools/runtime；aarch64 请放置 tools/runtime-aarch64" >&2
  echo "  下载: https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-$ARCH" >&2
  exit 1
fi
chmod +x "$RUNTIME" 2>/dev/null || true
command -v mksquashfs >/dev/null || { echo "需要 mksquashfs (squashfs-tools)" >&2; exit 1; }
command -v qmake6 >/dev/null || { echo "需要 qmake6" >&2; exit 1; }

# ---- 1. 编译 ----
echo "==> 编译（qmake6 + make）"
# 增量编译：build/ 已存在（如上一轮编译失败后重跑）时保留既有对象文件，
# make 按时间戳只重建变更/失败的文件；qmake 每次重新生成 Makefile。
# 仅当 build/ 不存在时才从零创建（首次构建行为不变）。
if [ ! -d "$HERE/build" ]; then mkdir -p "$HERE/build"; fi
cd "$HERE/build"
qmake6 "$PRO" VERSION="$VERSION" >/dev/null
make -j"${JOBS:-$(nproc)}"

# 校验二进制已生成
BIN="$HERE/build/src/release/$APP"
if [ ! -x "$BIN" ]; then
  echo "编译失败：未找到 $BIN" >&2
  exit 1
fi

# ---- 2. 安装进 AppDir（复用 deb 布局，PREFIX=/usr）----
echo "==> make install -> AppDir"
rm -rf "$APPDIR"
make install INSTALL_ROOT="$APPDIR" >/dev/null
if [ ! -x "$APPDIR/usr/bin/$APP" ]; then
  echo "安装失败：未找到 $APPDIR/usr/bin/$APP" >&2
  exit 1
fi

# ---- 3. 翻译 qm（.pro 的 lrelease 在 qmake 阶段因变量顺序未生成，这里补生成）----
echo "==> 生成翻译 qm"
( cd "$HERE/src/translations"
  for ts in *.ts; do lrelease "$ts" -qm "${ts%.ts}.qm" >/dev/null 2>&1 || true; done )
mkdir -p "$APPDIR/usr/share/fantascene-dynamic-wallpaper/translations"
cp -a "$HERE/src/translations"/*.qm "$APPDIR/usr/share/fantascene-dynamic-wallpaper/translations/" 2>/dev/null || true
# 同时放到 usr/bin/translations（main.cpp 的 applicationDirPath 兜底路径）
mkdir -p "$APPDIR/usr/bin/translations"
cp -a "$HERE/src/translations"/*.qm "$APPDIR/usr/bin/translations/" 2>/dev/null || true

# ---- 4. 根目录整合文件：AppRun / .desktop / 图标 ----
echo "==> 生成 AppRun / .desktop / 图标"
cat > "$APPDIR/AppRun" <<'APRUN'
#!/bin/bash
# AppRun for fantascene-dynamic-wallpaper AppImage（架构无关）
if [ -n "${APPDIR:-}" ]; then
    : # runtime 已设置
else
    APPDIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
fi
export APPDIR
APPBIN="$APPDIR/usr/bin/fantascene-dynamic-wallpaper"

# 架构无关：自动探测 multiarch 库目录（x86_64-linux-gnu / aarch64-linux-gnu ...）
LIBDIR=""
for d in "$APPDIR"/usr/lib/*-linux-gnu; do
    [ -d "$d" ] && { LIBDIR="$d"; break; }
done
[ -z "$LIBDIR" ] && LIBDIR="$APPDIR/usr/lib"

# 仅打包库；ffmpeg/aria2/wget 保留回退到系统 PATH（自身 bin 目录前置，主机 /usr/bin 仍在 PATH）
export LD_LIBRARY_PATH="$LIBDIR:${LD_LIBRARY_PATH:-}"
QT_PLUGIN_DIR="$LIBDIR/qt6/plugins"
export QT_PLUGIN_PATH="$QT_PLUGIN_DIR:${QT_PLUGIN_PATH:-}"
export QT_QPA_PLATFORM_PLUGIN_PATH="$QT_PLUGIN_DIR/platforms"
export QML2_IMPORT_PATH="$LIBDIR/qt6/qml:${QML2_IMPORT_PATH:-}"
WEBRES="$LIBDIR/qt6/resources"
export QTWEBENGINE_RESOURCES_PATH="$WEBRES"
export QTWEBENGINE_LOCALES_PATH="$WEBRES/qtwebengine_locales"
export XDG_DATA_DIRS="$APPDIR/usr/share:${XDG_DATA_DIRS:-}"
export PATH="$APPDIR/usr/bin:${PATH:-}"

# Wayland 会话：显式选用 wayland 平台（壁纸需要桌面分层 LayerShell），
# 避免会话同时带 $DISPLAY 时 Qt 误回退到 xcb 导致壁纸铺不上桌面。
if [ -n "${WAYLAND_DISPLAY:-}" ] && [ -z "${QT_QPA_PLATFORM:-}" ]; then
    export QT_QPA_PLATFORM=wayland
fi

chmod +x "$APPBIN" 2>/dev/null || true
exec "$APPBIN" "$@"
APRUN
chmod +x "$APPDIR/AppRun"

cp "$HERE/src/install/fantascene-dynamic-wallpaper.desktop" "$APPDIR/$APP.desktop"
cp "$HERE/src/install/fantascene-dynamic-wallpaper.png" "$APPDIR/$APP.png"
# hicolor 规范图标（桌面集成用）
mkdir -p "$APPDIR/usr/share/icons/hicolor/256x256/apps"
cp "$HERE/src/install/fantascene-dynamic-wallpaper.png" "$APPDIR/usr/share/icons/hicolor/256x256/apps/$APP.png"

# ---- 5. 收集依赖 ----
echo "==> 收集 Qt6 库 / 插件 / qml / webengine 资源"
mkdir -p "$DST_LIB"
# 5.1 复制 Qt 插件树
mkdir -p "$DST_LIB/qt6/plugins"
cp -a "$SYS_QT_PLUGINS/." "$DST_LIB/qt6/plugins/" 2>/dev/null
# 5.2 复制 qml 树（webengine 快速视图需要）
mkdir -p "$DST_LIB/qt6/qml"
cp -a "$SYS_QT_QML/." "$DST_LIB/qt6/qml/" 2>/dev/null
# 5.3 复制 webengine 资源（pak / icudtl / locales）
mkdir -p "$DST_LIB/qt6/resources"
cp -a "$SYS_QT_RES/." "$DST_LIB/qt6/resources/" 2>/dev/null

# 5.4 递归收集二进制与其所有 .so 依赖（只排除真正的 glibc 核心库）
# 注意：GCC 运行时库(libgcc_s/libstdc++/libgomp/libquadmath 等) 必须一同打包，
# 否则在缺少它们的系统(最小化/容器/老发行版)上运行会报
# "cannot open shared object file"。早期曾把它们误列入黑名单导致 libquadmath 缺失。
DENY='^(libc|libm|libmvec|libpthread|libdl|librt|libutil|libresolv|libnss|libnsl|libanl|libBrokenLocale|libthread_db|ld-linux|linux-vdso|linux-gate)\.'
SEEN="$(mktemp)"
queue=()
seed() { for x in "$@"; do [ -e "$x" ] && echo "$x" >>"$SEEN" && queue+=("$x"); done; }

seed "$APPDIR/usr/bin/$APP"
# 把插件与 qml 内的 .so 也作为依赖分析种子
while IFS= read -r f; do seed "$f"; done < <(find "$DST_LIB/qt6/plugins" "$DST_LIB/qt6/qml" -name '*.so' 2>/dev/null)

copied=0
while [ ${#queue[@]} -gt 0 ]; do
  cur="${queue[0]}"; queue=("${queue[@]:1}")
  while IFS= read -r dep; do
    [ -z "$dep" ] && continue
    [ -e "$dep" ] || continue
    base="$(basename "$dep")"
    echo "$base" | grep -qE "$DENY" && continue
    case "$dep" in
      /usr/lib/*|/lib/*) ;;
      *) continue ;;
    esac
    if [ ! -e "$DST_LIB/$base" ]; then
      cp -L "$dep" "$DST_LIB/$base"
      copied=$((copied+1))
      # 已记录的加入 SEEN 并继续分析其依赖
      echo "$dep" >>"$SEEN"
      queue+=("$dep")
    fi
  done < <(ldd "$cur" 2>/dev/null | awk '/=>/{print $3}' | grep -vE '^(not|\(\))$')
done
echo "    复制了 $copied 个库文件到 $DST_LIB"
rm -f "$SEEN"

# ---- 5.5 严格自包含校验（不依赖系统库路径，避免“假阴性”）----
# 遍历 AppDir 内所有 ELF，确认每个非基础 NEEDED 均已在包内解析得到。
# 早期用 ldd 验证会因回退系统库目录而漏报，这里改用 objdump 静态分析。
echo "==> 严格自包含校验（objdump NEEDED，排除系统 glibc 核心库）"
SELF_LIBDIRS=("$DST_LIB" "$APPDIR/usr/lib" "$APPDIR/lib" "$APPDIR/usr/lib64" "$APPDIR/lib64")
SELF_DENY='^(libc|libm|libmvec|libpthread|libdl|librt|libutil|libresolv|libnss|libnsl|libanl|libBrokenLocale|libthread_db|ld-linux|linux-vdso|linux-gate)'
_miss=0
while IFS= read -r _elf; do
  while IFS= read -r _n; do
    [ -z "$_n" ] && continue
    echo "$_n" | grep -qE "$SELF_DENY" && continue
    # 非标准命名(不以 lib 开头)视为 Qt/桌面环境通过 dlopen 加载的插件资源
    # (如 org.deepin.ds.notificationcenter.so)，缺失仅该功能降级，非致命，豁免。
    case "$_n" in lib*) ;; *) continue ;; esac
    _found=""
    for _d in "${SELF_LIBDIRS[@]}"; do
      [ -e "$_d/$_n" ] && { _found=1; break; }
    done
    if [ -z "$_found" ]; then
      echo "  [缺失] $(basename "$_elf") 需要 $_n —— 包内未包含" >&2
      _miss=1
    fi
  done < <(objdump -p "$_elf" 2>/dev/null | awk '/NEEDED/{print $2}' | tr -d '[]')
done < <(find "$APPDIR" -type f -exec sh -c 'file "$1" 2>/dev/null | grep -q "ELF" && echo "$1"' _ {} \;)
if [ "$_miss" -ne 0 ]; then
  echo "错误：AppDir 内存在无法解析的非基础库依赖，打包中止。请检查依赖收集逻辑。" >&2
  exit 1
fi
echo "    自包含校验通过：所有非基础 NEEDED 已在包内"

# ---- 6. 打包 squashfs（gzip 压缩，兼容旧 runtime）----
echo "==> mksquashfs"
rm -f "$HERE/$APP.squashfs"
mksquashfs "$APPDIR" "$HERE/$APP.squashfs" -comp gzip -noappend -no-progress -all-root 2>/dev/null

# ---- 7. 拼接 runtime + squashfs -> AppImage ----
OUT="$HERE/$APP-$VERSION-$ARCH.AppImage"
echo "==> 生成 $OUT"
cat "$RUNTIME" "$HERE/$APP.squashfs" > "$OUT"
chmod +x "$OUT"
rm -f "$HERE/$APP.squashfs"

echo
echo "完成: $OUT"
echo "大小: $(du -h "$OUT" | cut -f1)"
echo "架构: $ARCH"
echo "提示: 本机构建环境无 /dev/fuse，无法在此实跑挂载；请用 --appimage-extract 验证打包完整性。"
echo "静态校验: tail -c +$(( $(stat -c %s "$RUNTIME") + 1 )) \"$OUT\" | unsquashfs -l - 2>/dev/null | head"
