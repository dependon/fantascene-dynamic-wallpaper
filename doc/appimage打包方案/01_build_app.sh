#!/bin/bash
# Runs INSIDE r8build: build the FULL fantascene (WebEngine + Charts + SVG +
# Multimedia + Wayland) from the Gitee latest source against official Qt 6.8.3.
set -u
Q=/opt/qt6-6.8.3
F=/opt/fsenv
SRC=/work/build/fantascene-full-app
APP=/work/build/fantascene-full-app
LOG=/work/logs/build-r8-full-app.log
exec >"$LOG" 2>&1
echo "=== R8 FULL APPIMAGE APP BUILD $(date) ==="

ln -sfn /work/qt "$Q"
ln -sfn /hostfsenv "$F"
if [ ! -e /work/qt/lib/libicuuc.so.73 ]; then
  cp -a /work/qt/libicu*.so.73* /work/qt/lib/
fi
cat > /etc/ld.so.conf.d/qt6-fsenv.conf <<'EOF'
/opt/qt6-6.8.3/lib
/opt/fsenv/lib
/opt/fsenv/lib64
EOF
ldconfig

source /opt/rh/gcc-toolset-11/enable
export PATH="$Q/bin:$PATH"
export LD_LIBRARY_PATH="$Q/lib:$F/lib:$F/lib64"
export PKG_CONFIG_PATH="$F/lib64/pkgconfig:$F/lib/pkgconfig"
export QT_QPA_PLATFORM=xcb
export LANG=C.UTF-8
echo "gcc: $(gcc --version | head -1)"
qmake6 -query QT_VERSION

echo "=== patch ==="
rm -f "$SRC/src/wallpaper.cpp.orig"
python3 /work/scripts/patch_fantascene_appimage.py "$SRC" || exit 1
echo "--- .pro config ---"
grep -nE 'CONFIG \+=|QT \+=|PKGCONFIG|QMAKE_RPATHDIR' "$SRC/src/fantascene-dynamic-wallpaper.pro" | head -25

echo "=== qmake6 ==="
rm -rf "$SRC/build"
mkdir -p "$SRC/build"
cd "$SRC/build" || exit 1
qmake6 .. CONFIG+=release || exit 1
grep -rhoE 'USE_WEBENGINE|USE_CHARTS' "$SRC/build"/*.Makefile "$SRC/build"/Makefile 2>/dev/null | sort -u | tr '\n' ' '; echo

echo "=== make ==="
make -j3
BRC=$?
echo "MAKE_RC=$BRC"
[ "$BRC" -ne 0 ] && exit "$BRC"

BIN=$(find "$SRC/build" -type f -name 'fantascene-dynamic-wallpaper' -perm -u+x | head -1)
echo "BIN=$BIN"
[ -z "$BIN" ] && exit 1
ls -lh "$BIN"
ldd "$BIN" | grep -E 'not found|Qt6WebEngine|Qt6Charts|Qt6Svg|Qt6Multimedia|libmpv' | head -20
echo "MISSING_COUNT=$(ldd "$BIN" | grep -c 'not found')"
echo "WEBENGINE_STRINGS=$(strings "$BIN" | grep -c QWebEngineView)"
echo "$BIN" > /work/logs/app_binary_path_r8full
echo "=== DONE $(date) ==="
