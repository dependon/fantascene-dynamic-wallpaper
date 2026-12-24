#!/bin/bash
# Assemble the full-feature AppImage AppDir INSIDE r8build (Rocky 8 + official
# Qt 6.8.3 + Gitee latest fantascene + C7 /opt/fsenv media stack + glibc 2.28
# runtime).  The finished AppDir is launched through its bundled glibc loader,
# so it runs unchanged on CentOS 7 (glibc 2.17) and other glibc distros.
set -u
A=/work/out/r8full/AppDir
LOG=/work/logs/assemble-r8full.log
mkdir -p /work/logs
exec >"$LOG" 2>&1
echo "=== ASSEMBLE R8 FULL APPDIR $(date) ==="
rm -rf /work/out/r8full
mkdir -p "$A/usr/lib/dri" "$A/usr/lib/locale" "$A/usr/libexec" "$A/usr/plugins" \
         "$A/usr/resources" "$A/usr/translations" "$A/usr/bin/translations" \
         "$A/usr/share/fantascene-dynamic-wallpaper" \
         "$A/usr/share/fantascene-dynamic-wallpaper/translations" \
         "$A/usr/share/fonts"
APP=/work/build/fantascene-full-app/build/src/release/fantascene-dynamic-wallpaper
SRC=/work/build/fantascene-full-app/src
[ -x "$APP" ] || { echo "FATAL: app binary missing"; exit 1; }

echo "=== [1] app binary ==="
cp -a "$APP" "$A/usr/bin/fantascene-dynamic-wallpaper"
chmod 755 "$A/usr/bin/fantascene-dynamic-wallpaper"

echo "=== [2] Qt 6.8.3 runtime libraries ==="
cp -a /work/qt/lib/*.so* "$A/usr/lib/"
# fsenv brings the PNG-enabled FFmpeg 7.1.2; drop Qt's own libav* so one ABI wins
rm -f "$A/usr/lib"/libav*.so* "$A/usr/lib"/libswresample*.so* "$A/usr/lib"/libswscale*.so*

echo "=== [3] C7 media stack (/opt/fsenv) ==="
cp -a /hostfsenv/lib/*.so* "$A/usr/lib/" 2>/dev/null || true
cp -a /hostfsenv/lib64/*.so* "$A/usr/lib/" 2>/dev/null || true
cp -a /hostfsenv/bin/mpv "$A/usr/bin/mpv"
chmod 755 "$A/usr/bin/mpv"

echo "=== [4] C7-only legacy libs missing from Rocky 8 ==="
for f in /work/c7libs/*.so*; do
  [ -e "$f" ] || continue
  b=$(basename "$f")
  cp -aL "$f" "$A/usr/lib/$b"
done
echo "C7LIBS=$(ls /work/c7libs | tr '\n' ' ')"

echo "=== [5] Qt plugins + WebEngine process/resources ==="
cp -a /work/qt/plugins/. "$A/usr/plugins/"
find "$A/usr/plugins" -type f \( -name '*.a' -o -name '*.prl' -o -name '*.debug' \) -delete
cp -a /work/qt/libexec/QtWebEngineProcess "$A/usr/libexec/QtWebEngineProcess.real"
python3 /work/scripts/patch_interp.py "$A/usr/libexec/QtWebEngineProcess.real" /tmp/.fsrt/ld.so || exit 1
cat > "$A/usr/libexec/QtWebEngineProcess" <<'WRAP'
#!/bin/sh
D=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exec "$D/lib/ld-linux-x86-64.so.2" --inhibit-cache --library-path "$D/lib" "$D/libexec/QtWebEngineProcess.real" "$@"
WRAP
chmod 755 "$A/usr/libexec/QtWebEngineProcess" "$A/usr/libexec/QtWebEngineProcess.real"
cp -a /work/qt/resources/. "$A/usr/resources/"
cp -a /work/qt/translations/. "$A/usr/translations/"
echo "WEBENGINE_PROC=$(ls -l "$A/usr/libexec")"
echo "RESOURCES=$(ls "$A/usr/resources" | tr '\n' ' ')"

echo "=== [6] app translations compiled from latest Gitee TS ==="
n=0
for ts in "$SRC"/translations/*.ts; do
  [ -f "$ts" ] || continue
  b=$(basename "$ts" .ts)
  LD_LIBRARY_PATH=/work/qt/lib /work/qt/bin/lrelease "$ts" -qm "$A/usr/bin/translations/$b.qm" >/dev/null 2>&1 \
    || echo "LRELEASE_FAIL $ts"
  n=$((n + 1))
done
cp -a "$A/usr/bin/translations/"*.qm "$A/usr/share/fantascene-dynamic-wallpaper/translations/"
echo "QM_COMPILED=$n  QM_COUNT=$(ls "$A/usr/bin/translations"/*.qm 2>/dev/null | wc -l)  ZH=$([ -s "$A/usr/bin/translations/fantascene-dynamic-wallpaper_zh_CN.qm" ] && echo yes || echo no)"

echo "=== [7] share assets + demo mirror ==="
cp -a "$SRC"/install/. "$A/usr/share/fantascene-dynamic-wallpaper/"
cp -a "$SRC"/style/*.qss "$A/usr/share/fantascene-dynamic-wallpaper/" 2>/dev/null || true
SH=$A/usr/share/fantascene-dynamic-wallpaper
mkdir -p "$SH/normal"
for f in normal.mp4 touming.png; do
  if [ -s "$SH/$f" ]; then cp -a "$SH/$f" "$SH/normal/$f"; else echo "ASSET_MISS $f"; fi
done
echo "SHARE=$(ls "$SH" | tr '\n' ' ')"
echo "NORMAL=$(ls "$SH/normal" 2>/dev/null | tr '\n' ' ')"

echo "=== [8] fonts + zh_CN locale ==="
cp -a /work/assets/wqy-microhei.ttc "$A/usr/share/fonts/"
cp -a /work/glibc-langpack-zh/usr/lib/locale/zh_CN.utf8 "$A/usr/lib/locale/"
cp -a /usr/lib/locale/C.utf8 "$A/usr/lib/locale/" 2>/dev/null || true
cp -a /usr/lib/locale/en_US.utf8 "$A/usr/lib/locale/" 2>/dev/null || true
ln -sfn zh_CN.utf8 "$A/usr/lib/locale/zh_CN.UTF-8"
echo "LOCALES=$(ls "$A/usr/lib/locale" | tr '\n' ' ')"

echo "=== [9] Mesa swrast + GLVND Mesa vendor drivers ==="
cp -L /usr/lib64/dri/swrast_dri.so "$A/usr/lib/dri/swrast_dri.so" || exit 1
ln -sfn swrast_dri.so "$A/usr/lib/dri/kms_swrast_dri.so"
# GLVND libGL/libGLX/libEGL only dispatch; the actual Mesa vendor drivers
# (libGLX_mesa / libEGL_mesa / libglapi) must be bundled too or GLX init
# fails on minimal distros without system Mesa (e.g. debian:12).
for n in libGLX_mesa.so.0 libEGL_mesa.so.0 libglapi.so.0 libGLESv2.so.2 libGLESv1_CM.so.1; do
  p=$(find /usr/lib64 /lib64 -maxdepth 1 -name "$n" 2>/dev/null | head -1)
  if [ -n "$p" ]; then
    cp -L "$p" "$A/usr/lib/$n" && echo "MESA_COPIED $n ($(stat -c %s "$A/usr/lib/$n") bytes)"
  else
    echo "WARN_MESA_MISS $n"
  fi
done
echo "MESA_LIBS=$(ls "$A/usr/lib" | grep -iE 'mesa|glapi|GLES' | tr '\n' ' ')"
# QtWebEngine's Chromium dlopens libudev during profile init.  --library-path
# overrides LD_LIBRARY_PATH, so on minimal distros without libudev the dlopen
# fails and the browser thread dies with int3 (SIGTRAP).  Bundle it.
p=$(find /usr/lib64 /lib64 -maxdepth 1 -name 'libudev.so.1' 2>/dev/null | head -1)
if [ -n "$p" ]; then
  cp -L "$p" "$A/usr/lib/libudev.so.1" && echo "UDEV_COPIED $(stat -c %s "$A/usr/lib/libudev.so.1") bytes"
else
  echo "WARN_UDEV_MISS"
fi

echo "=== [10] glibc 2.28 runtime + NSS modules ==="
for n in ld-linux-x86-64.so.2 libc.so.6 libm.so.6 libdl.so.2 libpthread.so.0 librt.so.1 \
         libresolv.so.2 libutil.so.1 libanl.so.1 libnss_files.so.2 libnss_dns.so.2 \
         libnss_compat.so.2 libnss_myhostname.so.2 libgcc_s.so.1 libstdc++.so.6; do
  p=$(find /lib64 /usr/lib64 -maxdepth 1 -name "$n" 2>/dev/null | head -1)
  if [ -n "$p" ]; then cp -L "$p" "$A/usr/lib/$n"; else echo "WARN_GLIBC_MISS $n"; fi
done
for n in libnss3.so libnssutil3.so libsmime3.so libssl3.so libnspr4.so libplc4.so \
         libplds4.so libsoftokn3.so libfreebl3.so libnssckbi.so; do
  p=$(find /usr/lib64 /lib64 -maxdepth 1 -name "$n" 2>/dev/null | head -1)
  [ -n "$p" ] && cp -L "$p" "$A/usr/lib/$n"
done
echo "LD_SO_PRESENT=$([ -e "$A/usr/lib/ld-linux-x86-64.so.2" ] && echo yes || echo no)"

echo "=== [11] system library closure ==="
export LD_LIBRARY_PATH="$A/usr/lib:/work/qt/lib:/hostfsenv/lib:/hostfsenv/lib64"
LIST=/tmp/r8sys.txt
: > "$LIST"
scan() {
  for f in "$@"; do
    [ -f "$f" ] && [ ! -L "$f" ] || continue
    ldd "$f" 2>/dev/null | awk '$2=="=>" && $3 ~ /^\// {print $3}' >> "$LIST" || true
  done
}
scan "$A/usr/bin/fantascene-dynamic-wallpaper" "$A/usr/bin/mpv" \
     "$A/usr/libexec/QtWebEngineProcess.real" "$A/usr/lib/dri/swrast_dri.so" \
     "$A"/usr/lib/*.so*
for p in "$A"/usr/plugins/*/*.so "$A"/usr/plugins/*/*/*.so; do
  [ -f "$p" ] && scan "$p"
done
sort -u "$LIST" -o "$LIST"
added=0
while read -r p; do
  [ -n "$p" ] || continue
  case "$p" in "$A"/*|/work/*|/hostfsenv/*) continue ;; esac
  b=$(basename "$p")
  if [ ! -e "$A/usr/lib/$b" ]; then
    cp -L "$p" "$A/usr/lib/$b" && added=$((added + 1))
  fi
done < "$LIST"
echo "SYS_LIBS_COPIED=$added TOTAL_LIBS=$(ls "$A/usr/lib"/*.so* | wc -l) APPDIR_SIZE=$(du -sh "$A" | cut -f1)"

echo "=== [12] unresolved dependency check ==="
# Optional Quick3D audio lib shipped by Qt but not linked by the app and
# missing its Quick3D runtime deps in this Qt package; drop it.
rm -f "$A/usr/lib"/libQt6Quick3DSpatialAudio.so*
bad=0
for f in "$A/usr/bin/fantascene-dynamic-wallpaper" "$A/usr/bin/mpv" "$A/usr/libexec/QtWebEngineProcess.real" "$A"/usr/lib/*.so*; do
  [ -f "$f" ] || continue
  m=$(ldd "$f" 2>/dev/null | grep "not found" || true)
  if [ -n "$m" ]; then echo "UNRESOLVED $(basename "$f"): $m"; bad=$((bad + 1)); fi
done
echo "UNRESOLVED_FILES=$bad"

echo "=== [13] launcher, qt.conf, ffmpeg shim ==="
cat > "$A/usr/bin/qt.conf" <<'QTCONF'
[Paths]
Prefix = ..
Libraries = lib
Plugins = plugins
LibraryExecutables = libexec
Resources = resources
Translations = translations
Data = share
QTCONF

cat > "$A/usr/bin/ffmpeg" <<'SHIM'
#!/bin/sh
# Thumbnail shim for QProcess("ffmpeg", ...): uses bundled mpv (PPM encoder)
# through the bundled glibc loader.  Qt sniffs PPM from the file bytes.
HERE=$(dirname "$(readlink -f "$0")")
LIB="$HERE/../lib"
IN=""; OUT=""; VF=""; SS="0"
while [ $# -gt 0 ]; do
  case "$1" in
    -i) IN=$2; shift 2 ;;
    -ss) SS=$2; shift 2 ;;
    -vframes) shift 2 ;;
    -vf) VF=$2; shift 2 ;;
    -y|-hide_banner|-nostdin) shift ;;
    -loglevel) shift 2 ;;
    -*) shift ;;
    *) OUT=$1; shift ;;
  esac
done
[ -n "$IN" ] && [ -n "$OUT" ] || exit 2
set -- --no-config --really-quiet --frames=1 --start="$SS"
[ -n "$VF" ] && set -- "$@" "--vf=$VF"
exec "$LIB/ld-linux-x86-64.so.2" --inhibit-cache --library-path "$LIB" "$HERE/mpv" "$@" --ovc=ppm --of=image2 --o="$OUT" "$IN"
SHIM
chmod 755 "$A/usr/bin/ffmpeg"

cat > "$A/AppRun" <<'APPRUN'
#!/bin/bash
# Full-feature self-contained launcher: bundled glibc 2.28 loader + Qt 6.8.3
# (WebEngine/Svg/Charts/Multimedia) + PNG-capable FFmpeg/mpv runtime.
HERE="$(dirname "$(readlink -f "$0")")"
D="$HERE/usr"
LIB="$D/lib"

# stable short path for patched QtWebEngineProcess.real PT_INTERP
mkdir -p /tmp/.fsrt 2>/dev/null || true
ln -sfn "$LIB/ld-linux-x86-64.so.2" /tmp/.fsrt/ld.so 2>/dev/null || true

export PATH="$D/bin:$PATH"
export QT_PLUGIN_PATH="$D/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$D/plugins/platforms"
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-xcb}"
export XDG_DATA_DIRS="$D/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
export QT_DATA_DIRS="$D/share"

export QTWEBENGINE_DISABLE_SANDBOX=1
export QTWEBENGINE_CHROMIUM_FLAGS="${QTWEBENGINE_CHROMIUM_FLAGS:-} --no-sandbox --disable-dev-shm-usage"
export QTWEBENGINE_RESOURCES_PATH="$D/resources"
export QTWEBENGINEPROCESS_PATH="$D/libexec/QtWebEngineProcess"

export LIBGL_DRIVERS_PATH="$LIB/dri${LIBGL_DRIVERS_PATH:+:$LIBGL_DRIVERS_PATH}"
export __GLX_VENDOR_LIBRARY_NAME=mesa
if ! ls /dev/dri/renderD* >/dev/null 2>&1; then
    export LIBGL_ALWAYS_SOFTWARE="${LIBGL_ALWAYS_SOFTWARE:-1}"
    export MESA_LOADER_DRIVER_OVERRIDE="${MESA_LOADER_DRIVER_OVERRIDE:-swrast}"
fi

FC="${TMPDIR:-/tmp}/.fantascene-full-fonts-$(basename "$HERE").conf"
cat > "$FC" <<FCFG
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "fonts.dtd">
<fontconfig>
  <include ignore_missing="yes">/etc/fonts/fonts.conf</include>
  <dir>$D/share/fonts</dir>
  <cachedir>${XDG_CACHE_HOME:-$HOME/.cache}/fontconfig</cachedir>
  <match target="pattern">
    <edit name="family" mode="append" binding="strong"><string>sans-serif</string></edit>
  </match>
</fontconfig>
FCFG
export FONTCONFIG_FILE="$FC"

export LOCPATH="$D/lib/locale${LOCPATH:+:$LOCPATH}"
case "${LC_ALL:-${LANG:-}}" in
    ""|C|POSIX|POSIX*|C.UTF-8|C.utf8) export LANG=zh_CN.UTF-8 ;;
esac

if [ "${1:-}" = "--mpv" ]; then
    shift
    exec "$LIB/ld-linux-x86-64.so.2" --inhibit-cache --library-path "$LIB" "$D/bin/mpv" "$@"
fi
# Use a COPY of the loader inside usr/bin so /proc/self/exe resolves to
# usr/bin, making Qt's applicationDirPath() == usr/bin (needed for the
# translations/ and ../share/ lookups).
exec "$D/bin/fs-loader" --inhibit-cache --library-path "$LIB" "$D/bin/fantascene-dynamic-wallpaper" "$@"
APPRUN
cp -L "$A/usr/lib/ld-linux-x86-64.so.2" "$A/usr/bin/fs-loader"
chmod 755 "$A/AppRun" "$A/usr/bin/fs-loader"

echo "=== [14] desktop entry + icon ==="
cp "$SRC/install/fantascene-dynamic-wallpaper.desktop" "$A/fantascene.desktop" || echo "NO_DESKTOP_SRC"
cp "$SRC/install/fantascene-dynamic-wallpaper.png" "$A/fantascene.png" || echo "NO_PNG_SRC"
sed -i -e '/^Version=/d' -e '/^Comment/d' \
       -e 's/^Icon=.*/Icon=fantascene/' \
       -e 's|^Exec=.*|Exec=fantascene-dynamic-wallpaper %F|' "$A/fantascene.desktop" 2>/dev/null || true
grep -q '^Comment=' "$A/fantascene.desktop" 2>/dev/null || echo 'Comment=Qt 6.8 full dynamic wallpaper (WebEngine/SVG/PNG, self-contained runtime)' >> "$A/fantascene.desktop"

chown -R 1000:1000 /work/out/r8full
echo "=== ASSEMBLE DONE $(date) ==="
du -sh "$A"
