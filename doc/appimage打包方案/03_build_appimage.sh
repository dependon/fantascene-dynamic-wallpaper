#!/bin/bash
# Build the full-feature AppImage from the r8full AppDir (assembled in r8build)
# and assert the contents of the finished squashfs image.
set -eo pipefail
B=/home/lmh/fantascene-build
W=$B/appimage
A=$B/r8/out/r8full/AppDir
SRC=$B/r8/build/fantascene-full-app
VERSION=$(head -1 "$SRC/debian/changelog" | sed -E 's/.*\(([0-9.]+(-[0-9]+)?).*/\1/')
[ -n "$VERSION" ] || { echo "FATAL: cannot read VERSION from debian/changelog"; exit 1; }
OUT=$W/fantascene-$VERSION-full-x86_64.AppImage
TOOL=$W/bin/appimagetool-x86_64.AppImage
RT=$W/bin/runtime-x86_64

echo "=== build full AppImage from $A ==="
[ -x "$A/AppRun" ] || { echo "FATAL: AppDir not assembled"; exit 1; }
[ -s "$A/usr/lib/ld-linux-x86-64.so.2" ] || { echo "FATAL: bundled loader missing"; exit 1; }
[ -x "$A/usr/bin/fantascene-dynamic-wallpaper" ] || { echo "FATAL: app binary missing"; exit 1; }
[ -s "$RT" ] || { echo "FATAL: runtime-x86_64 missing"; exit 1; }
rm -f "$OUT"
ARCH=x86_64 "$TOOL" --no-appstream --runtime-file "$RT" "$A" "$OUT"

echo "=== verify finished image ==="
V=$W/.r8fullverify
rm -rf "$V"; mkdir -p "$V"
( cd "$V" && "$OUT" --appimage-extract >/dev/null 2>&1 ) || { echo "FATAL: cannot extract"; exit 1; }
M=$V/squashfs-root
QM=$(find "$M/usr/bin/translations" -maxdepth 1 -name '*.qm' | wc -l)
echo "QM_COUNT=$QM"
[ "$QM" -eq 29 ] || { echo "FATAL: qm count $QM"; exit 1; }
[ -s "$M/usr/bin/translations/fantascene-dynamic-wallpaper_zh_CN.qm" ] && echo "QM_ZH_CN=YES" || { echo "FATAL: zh_CN.qm missing"; exit 1; }
[ -s "$M/usr/lib/locale/zh_CN.utf8/LC_CTYPE" ] && echo "LOCALE_ZH_CN=YES" || { echo "FATAL: zh_CN locale missing"; exit 1; }
[ -s "$M/usr/share/fonts/wqy-microhei.ttc" ] && echo "CJK_FONT=YES" || { echo "FATAL: font missing"; exit 1; }
for f in usr/bin/fantascene-dynamic-wallpaper usr/bin/mpv usr/bin/ffmpeg usr/bin/qt.conf \
         usr/lib/ld-linux-x86-64.so.2 usr/lib/libQt6WebEngineCore.so.6 usr/lib/libQt6WebEngineWidgets.so.6 \
         usr/lib/libQt6Svg.so.6 usr/lib/libQt6Charts.so.6 \
         usr/plugins/platforms/libqxcb.so usr/plugins/imageformats/libqsvg.so usr/plugins/iconengines/libqsvgicon.so \
         usr/libexec/QtWebEngineProcess usr/libexec/QtWebEngineProcess.real \
         usr/resources/icudtl.dat usr/resources/qtwebengine_resources.pak \
         usr/lib/dri/swrast_dri.so \
         usr/lib/libGLX_mesa.so.0 usr/lib/libEGL_mesa.so.0 usr/lib/libglapi.so.0 usr/lib/libudev.so.1 \
         usr/share/fantascene-dynamic-wallpaper/normal/normal.mp4 \
         usr/share/fantascene-dynamic-wallpaper/normal/touming.png; do
    [ -e "$M/$f" ] || { echo "FATAL: missing $f"; exit 1; }
done
readelf -d "$M/usr/bin/fantascene-dynamic-wallpaper" | grep 'libQt6WebEngineWidgets' >/dev/null && echo "WEBENGINE_LINKED=YES" || { echo "FATAL: no webengine link"; exit 1; }
readelf -d "$M/usr/bin/fantascene-dynamic-wallpaper" | grep 'libQt6Charts' >/dev/null && echo "CHARTS_LINKED=YES" || { echo "FATAL: no charts link"; exit 1; }
echo "STRUCTURE=OK"
echo "WEBENGINE_INTERP=$(python3 - "$M/usr/libexec/QtWebEngineProcess.real" <<'PY'
import struct,sys
d=open(sys.argv[1],'rb').read(); ph=struct.unpack_from('<Q',d,0x20)[0]; es=struct.unpack_from('<H',d,0x36)[0]; pn=struct.unpack_from('<H',d,0x38)[0]
for i in range(pn):
    t=struct.unpack_from('<I',d,ph+i*es)[0]
    if t==3:
        off,sz=struct.unpack_from('<QQ',d,ph+i*es+8)
        print(d[off:off+sz].split(b'\0')[0].decode()); break
PY
)"
if ldd "$M/usr/bin/fantascene-dynamic-wallpaper" >/dev/null 2>&1; then
    echo "HOST_LDD_UNRESOLVED=$(LD_LIBRARY_PATH="$M/usr/lib" ldd "$M/usr/bin/fantascene-dynamic-wallpaper" 2>/dev/null | grep -c 'not found' || true)"
fi
# mpv PNG check through bundled loader (valid on C7 glibc 2.17)
"$M/usr/lib/ld-linux-x86-64.so.2" --inhibit-cache --library-path "$M/usr/lib" \
    "$M/usr/bin/mpv" --no-config --vd=help > /tmp/r8mpvhelp.txt 2>/dev/null || true
grep -qE '^ +png ' /tmp/r8mpvhelp.txt && echo "PNG_DECODER=YES" || { echo "FATAL: png decoder missing"; exit 1; }
# locale check through bundled loader
cat > /tmp/loctest.c <<'EOF'
#include <stdio.h>
#include <locale.h>
#include <langinfo.h>
int main(void){ setlocale(LC_ALL,""); printf("LC=%s CS=%s\n", setlocale(LC_CTYPE,NULL), nl_langinfo(CODESET)); return 0; }
EOF
gcc -O2 -o /tmp/loctest /tmp/loctest.c
LOCPATH="$M/usr/lib/locale" LANG=zh_CN.UTF-8 "$M/usr/lib/ld-linux-x86-64.so.2" --inhibit-cache --library-path "$M/usr/lib" /tmp/loctest || true
rm -rf "$V"
echo "=== RESULT ==="
ls -lh "$OUT"
sha256sum "$OUT"
echo "APPIMAGE_FULL_BUILD_OK"
