#!/bin/bash
# ============================================================================
# fantascene-dynamic-wallpaper 全功能 AppImage 一键回归验收（真实桌面）
#
# 用法（在 CentOS 7 虚拟机 lmh 用户下）：
#   bash ~/scripts/verify_full_cases.sh [AppImage 路径]
# 默认被测对象：
#   ~/fantascene-build/appimage/fantascene-<版本>-full-x86_64.AppImage
#
# 覆盖用例：
#   S*  静态结构：WebEngine / SVG / Charts 库与插件、.qm 翻译、zh_CN locale、
#       中文字体、内置 normal/ 资源、ffmpeg shim、loader、QtWebEngineProcess
#       的 PT_INTERP 补丁、mpv 的 png/apng/gif/rawvideo 解码器
#   V*  Qt SVG 插件探针（QImageReader 读 SVG + QIcon 加载 SVG 图标）
#   C*  真实 GNOME :0 桌面：
#          default  空配置 → 内置 normal.mp4（h264）全屏
#          video    y4m 视频壁纸全屏
#          png      PNG 图片壁纸全屏 + 屏幕中心像素校验（255,32,64）
#          html     HTML 网页壁纸 → WebEngine 子进程 + 截图
#          ui       托盘右键菜单 / 左键主窗口中文界面（窗口标题含「星火壁纸」）
#   每组运行都检查：应用存活、libQt6WebEngineCore 映射、zh_CN 事件、
#   无 “Failed to initialize a decoder”、截图落盘。
#
# 输出：~/fantascene-build/logs/verify-full-cases/run.log 以及截图/日志/字体探针
# 退出码：0 全通过；非 0 = 失败用例数。
# 测试会自动备份并还原 ~/.config/fantascene-dynamic-wallpaper/{config.ini,fantascene.db}，
# 并停止测试期间启动的应用；若要恢复 el8 r8run 常驻桌面，测试后再执行
#   bash ~/scripts/s77_final_clean.sh
# ============================================================================
set -u
B=/home/lmh/fantascene-build
AI=${1:-$(ls -t "$B"/appimage/fantascene-*-full-x86_64.AppImage 2>/dev/null | head -1)}
OUT=${VERIFY_OUT:-$B/logs/verify-full-cases}
CFG=/home/lmh/.config/fantascene-dynamic-wallpaper/config.ini
DB=/home/lmh/.config/fantascene-dynamic-wallpaper/fantascene.db
Y4M=$B/shots/leak-10s-320x180-25fps.y4m
SVGPROBE=$B/r8/svgprobe/svgprobe
LDR=ld-linux-x86-64.so.2

mkdir -p "$OUT/assets"
rm -rf "$OUT/extract" "$OUT"/*.png "$OUT"/*.txt "$OUT"/*.log "$OUT"/*.bak
mkdir -p "$OUT/extract"
exec >"$OUT/run.log" 2>&1
echo "=== VERIFY FULL CASES $(date -Is) ==="
echo "APPIMAGE=$AI"
if [ ! -f "$AI" ]; then echo "FATAL: AppImage not found: $AI"; exit 2; fi
echo "APPIMAGE_SIZE=$(stat -c %s "$AI")  SHA256=$(sha256sum "$AI" | awk '{print $1}')"

PASS=0; FAIL=0; SKIP=0
pass() { PASS=$((PASS + 1)); echo "PASS  $*"; }
fail() { FAIL=$((FAIL + 1)); echo "FAIL  $*"; }
skip() { SKIP=$((SKIP + 1)); echo "SKIP  $*"; }
rc_check() { # rc_check <rc> <message>
  if [ "$1" -eq 0 ]; then pass "$2"; else fail "$2"; fi
}
have() { [ -e "$1" ] || [ -L "$1" ]; }

# ---------------------------------------------------------------- cleanup ----
stop_app() {
  for p in $(ps -eo pid,args | awk '/fantascene-dynamic-wallpaper/ && !/awk/ && !/verify_full_cases/ {print $1}'); do
    kill "$p" 2>/dev/null || true
  done
  sleep 2
  for p in $(ps -eo pid,args | awk '/fantascene-dynamic-wallpaper/ && !/awk/ && !/verify_full_cases/ {print $1}'); do
    kill -9 "$p" 2>/dev/null || true
  done
  for p in $(ps -eo pid,args | awk '/appimage_extracted_/ && /--type=/ && !/awk/ {print $1}'); do
    kill -9 "$p" 2>/dev/null || true
  done
  for p in $(ps -eo pid,args | awk '/QtWebEngineProcess/ && !/awk/ && !/verify_full_cases/ {print $1}'); do
    kill -9 "$p" 2>/dev/null || true
  done
  rm -f /home/lmh/.cache/fantascenesingle /home/lmh/.cache/fantascene/single
}
cleanup() {
  stop_app
  if [ -f "$OUT/config.ini.bak" ]; then cp "$OUT/config.ini.bak" "$CFG"; fi
  if [ -f "$OUT/fantascene.db.bak" ]; then cp "$OUT/fantascene.db.bak" "$DB"; fi
  rm -rf "$OUT/extract"
  echo "SUMMARY PASS=$PASS FAIL=$FAIL SKIP=$SKIP"
  if [ "$FAIL" -eq 0 ]; then echo "RESULT=PASS"; else echo "RESULT=FAIL"; fi
  echo "=== VERIFY FULL CASES DONE $(date -Is) ==="
  exit "$FAIL"
}
trap cleanup EXIT

# 停掉可能占着单实例锁的 el8 r8run 常驻应用（best-effort）
if [ -x "$B/r8/scripts/r8docker" ]; then
  "$B/r8/scripts/r8docker" exec r8run bash -lc '
    for f in /work/logs/r8-*.pid; do [ -f "$f" ] && kill "$(cat "$f" 2>/dev/null)" 2>/dev/null; done
    ps -eo pid=,args= | awk "\$2 ~ /^\/usr\/bin\/fantascene-dynamic-wallpaper/ {print \$1}" | xargs -r kill -9
    rm -f /home/lmh/.cache/fantascene/single
  ' >/dev/null 2>&1 || true
fi
stop_app

# --------------------------------------------------- 0. static extraction ----
echo "=== [S] static checks ==="
( cd "$OUT/extract" && "$AI" --appimage-extract >/dev/null 2>&1 )
rc_check $? "S01 AppImage extract (type2 squashfs)"
M=$OUT/extract/squashfs-root
[ -d "$M" ] || { echo "FATAL: squashfs-root missing"; exit 2; }
BIN=$M/usr/bin/fantascene-dynamic-wallpaper
echo "EXTRACTED_SIZE=$(du -sh "$M" | cut -f1)  FILES=$(find "$M" | wc -l)"

[ -x "$BIN" ] && pass "S02 app binary present" || fail "S02 app binary present"
have "$M/usr/bin/fs-loader" && pass "S03 fs-loader present" || fail "S03 fs-loader present"
have "$M/usr/lib/$LDR" && pass "S04 bundled glibc loader present" || fail "S04 bundled glibc loader present"
have "$M/usr/bin/qt.conf" && have "$M/usr/bin/ffmpeg" && have "$M/usr/bin/mpv" \
  && pass "S05 mpv + ffmpeg shim + qt.conf present" || fail "S05 mpv + ffmpeg shim + qt.conf present"

NEEDED=$(readelf -d "$BIN" 2>/dev/null)
echo "$NEEDED" | grep -q 'libQt6WebEngineWidgets' && pass "S06 app linked with Qt6WebEngineWidgets" || fail "S06 app linked with Qt6WebEngineWidgets"
echo "$NEEDED" | grep -q 'libQt6WebEngineCore' && pass "S07 app linked with Qt6WebEngineCore" || fail "S07 app linked with Qt6WebEngineCore"
echo "$NEEDED" | grep -q 'libQt6Charts' && pass "S08 app linked with Qt6Charts" || fail "S08 app linked with Qt6Charts"
echo "$NEEDED" | grep -q 'libQt6Widgets' && pass "S09 app linked with Qt6Widgets" || fail "S09 app linked with Qt6Widgets"
echo "$NEEDED" | grep -q 'libQt6Multimedia' && pass "S10 app linked with Qt6Multimedia" || fail "S10 app linked with Qt6Multimedia"

for f in usr/lib/libQt6WebEngineCore.so.6 usr/lib/libQt6WebEngineWidgets.so.6 \
         usr/lib/libQt6WebEngineQuick.so.6 usr/lib/libQt6Svg.so.6 usr/lib/libQt6Charts.so.6 \
         usr/lib/libQt6Quick.so.6 usr/lib/libQt6Qml.so.6 usr/lib/libQt6Multimedia.so.6; do
  have "$M/$f" && pass "S11 $(basename "$f") bundled" || fail "S11 $(basename "$f") bundled"
done
have "$M/usr/plugins/platforms/libqxcb.so" && pass "S12 Qt xcb platform plugin" || fail "S12 Qt xcb platform plugin"
have "$M/usr/plugins/imageformats/libqsvg.so" && pass "S13 Qt SVG imageformat plugin" || fail "S13 Qt SVG imageformat plugin"
have "$M/usr/plugins/iconengines/libqsvgicon.so" && pass "S14 Qt SVG iconengine plugin" || fail "S14 Qt SVG iconengine plugin"
have "$M/usr/plugins/imageformats/libqjpeg.so" && have "$M/usr/plugins/imageformats/libqgif.so" \
  && pass "S15 Qt JPEG/GIF imageformat plugins" || fail "S15 Qt JPEG/GIF imageformat plugins"

[ -x "$M/usr/libexec/QtWebEngineProcess" ] && [ -s "$M/usr/libexec/QtWebEngineProcess.real" ] \
  && pass "S16 QtWebEngineProcess wrapper + real binary" || fail "S16 QtWebEngineProcess wrapper + real binary"
INTERP=$(python3 - "$M/usr/libexec/QtWebEngineProcess.real" <<'PY'
import struct, sys
d = open(sys.argv[1], 'rb').read()
ph = struct.unpack_from('<Q', d, 0x20)[0]
es = struct.unpack_from('<H', d, 0x36)[0]
pn = struct.unpack_from('<H', d, 0x38)[0]
for i in range(pn):
    if struct.unpack_from('<I', d, ph + i * es)[0] == 3:
        off, sz = struct.unpack_from('<QQ', d, ph + i * es + 8)
        print(d[off:off + sz].split(b'\0')[0].decode()); break
PY
)
echo "WEBENGINE_PROCESS_INTERP=$INTERP"
[ "$INTERP" = "/tmp/.fsrt/ld.so" ] && pass "S17 QtWebEngineProcess.real PT_INTERP patched" || fail "S17 QtWebEngineProcess.real PT_INTERP patched"
for f in usr/resources/icudtl.dat usr/resources/qtwebengine_resources.pak \
         usr/resources/qtwebengine_resources_100p.pak usr/resources/qtwebengine_devtools_resources.pak; do
  have "$M/$f" && pass "S18 $(basename "$f") present" || fail "S18 $(basename "$f") present"
done
have "$M/usr/lib/dri/swrast_dri.so" && pass "S19 Mesa swrast DRI driver bundled" || fail "S19 Mesa swrast DRI driver bundled"
for n in libGLX_mesa.so.0 libEGL_mesa.so.0 libglapi.so.0; do
  have "$M/usr/lib/$n" && pass "S19 Mesa GLVND vendor lib: $n" || fail "S19 Mesa GLVND vendor lib: $n"
done
have "$M/usr/lib/libudev.so.1" && pass "S19 libudev.so.1 bundled (QtWebEngine runtime dlopen)" || fail "S19 libudev.so.1 bundled (QtWebEngine runtime dlopen)"

QM=$(find "$M/usr/bin/translations" -maxdepth 1 -name '*.qm' 2>/dev/null | wc -l)
echo "QM_COUNT=$QM"
[ "$QM" -ge 29 ] && pass "S20 $( [ "$QM" -ge 29 ] && echo "$QM" ) .qm translations compiled from latest TS" || fail "S20 .qm translations present ($QM)"
[ -s "$M/usr/bin/translations/fantascene-dynamic-wallpaper_zh_CN.qm" ] \
  && pass "S21 zh_CN.qm present" || fail "S21 zh_CN.qm present"
[ -s "$M/usr/lib/locale/zh_CN.utf8/LC_CTYPE" ] && pass "S22 zh_CN.UTF-8 locale bundled" || fail "S22 zh_CN.UTF-8 locale bundled"
[ -s "$M/usr/share/fonts/wqy-microhei.ttc" ] && pass "S23 WenQuanYi CJK font bundled" || fail "S23 WenQuanYi CJK font bundled"
[ -s "$M/usr/share/fantascene-dynamic-wallpaper/normal/normal.mp4" ] \
  && pass "S24 built-in normal/normal.mp4 present" || fail "S24 built-in normal/normal.mp4 present"
[ -s "$M/usr/share/fantascene-dynamic-wallpaper/normal/touming.png" ] \
  && pass "S25 built-in normal/touming.png present" || fail "S25 built-in normal/touming.png present"

"$M/usr/lib/$LDR" --inhibit-cache --library-path "$M/usr/lib" "$M/usr/bin/mpv" \
  --no-config --vd=help >"$OUT/mpv-vd.txt" 2>&1
for c in png apng gif rawvideo; do
  grep -qE "^ +$c " "$OUT/mpv-vd.txt" && pass "S26 mpv decoder: $c" || fail "S26 mpv decoder: $c"
done
"$M/usr/lib/$LDR" --inhibit-cache --library-path "$M/usr/lib" "$M/usr/bin/mpv" --version 2>/dev/null \
  | head -1

# 包内共享库在宿主 glibc 2.17 上无法直接 ldd，改用包内 loader --list 检查未解析依赖
"$M/usr/lib/$LDR" --inhibit-cache --library-path "$M/usr/lib" --list "$BIN" >"$OUT/ldlist-app.txt" 2>&1
UNRES=$(grep -c 'not found' "$OUT/ldlist-app.txt" || true)
echo "APP_UNRESOLVED=$UNRES"
[ "$UNRES" -eq 0 ] && pass "S27 app has 0 unresolved libraries (bundled loader)" || fail "S27 app has $UNRES unresolved libraries"

# --------------------------------------------------- 1. test assets ----------
echo "=== prepare assets ==="
python3 - "$OUT/assets/test.png" <<'PY'
import sys, struct, zlib
w, h = 1280, 720
def chunk(t, d):
    return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
raw = b"".join(b"\x00" + bytes((255, 32, 64)) * w for _ in range(h))
png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
       + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))
open(sys.argv[1], "wb").write(png)
print("WROTE", sys.argv[1], len(png))
PY
cat > "$OUT/assets/test.svg" <<'SVG'
<svg xmlns="http://www.w3.org/2000/svg" width="240" height="160" viewBox="0 0 240 160">
  <rect width="240" height="160" rx="18" fill="#0088ff"/>
  <circle cx="120" cy="80" r="48" fill="#ffcc00"/>
  <text x="120" y="150" font-size="20" text-anchor="middle" fill="#ffffff">SVG OK</text>
</svg>
SVG
cat > "$OUT/assets/test.html" <<'HTML'
<!DOCTYPE html>
<html lang="zh"><head><meta charset="utf-8"><title>Web Wallpaper Test</title>
<style>
html,body{margin:0;height:100%;overflow:hidden;font-family:sans-serif}
body{background:linear-gradient(135deg,#0b1f4b 0%,#7a1fa2 45%,#ff5722 100%);
     display:flex;align-items:center;justify-content:center;flex-direction:column;color:#fff}
h1{font-size:84px;margin:0;text-shadow:0 4px 18px rgba(0,0,0,.6)}
p{font-size:34px;opacity:.9}
.bar{width:70%;height:26px;border-radius:13px;background:rgba(255,255,255,.25);overflow:hidden;margin-top:30px}
.bar i{display:block;height:100%;width:35%;background:#00e5ff;border-radius:13px;animation:m 3s linear infinite}
@keyframes m{0%{transform:translateX(-100%)}100%{transform:translateX(300%)}}
</style></head>
<body><h1>WEB WALLPAPER OK</h1><p>QtWebEngine 网页动态壁纸验证</p>
<div class="bar"><i></i></div></body></html>
HTML
cp "$Y4M" "$OUT/assets/test.y4m"
ls -l "$OUT/assets"

# --------------------------------------------------- 2. Qt SVG plugin --------
echo "=== [V] Qt SVG plugin probe ==="
if [ -x "$SVGPROBE" ]; then
  QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH="$M/usr/plugins" \
  "$M/usr/lib/$LDR" --inhibit-cache --library-path "$M/usr/lib" \
    "$SVGPROBE" "$OUT/assets/test.svg" >"$OUT/svgprobe.log" 2>&1
  rc_check $? "V01 svgprobe exits 0 with bundled Qt runtime"
  cat "$OUT/svgprobe.log"
  grep -q 'SVG_READER_OK true 240 160' "$OUT/svgprobe.log" && pass "V02 QImageReader decodes SVG via libqsvg.so" || fail "V02 QImageReader decodes SVG via libqsvg.so"
  grep -q 'SVG_ICON_OK true' "$OUT/svgprobe.log" && pass "V03 QIcon loads SVG via libqsvgicon.so" || fail "V03 QIcon loads SVG via libqsvgicon.so"
else
  skip "V01-V03 svgprobe not built ($SVGPROBE)"
fi

# ------------------------------------------- 3. real GNOME desktop cases ------
echo "=== desktop environment ==="
GS=$(pgrep -u "$(id -u)" gnome-shell | head -1)
if [ -z "$GS" ]; then
  skip "C01-C30 desktop cases: no gnome-shell session for current user"
  exit 0
fi
getenv() { tr '\0' '\n' <"/proc/$GS/environ" | grep -m1 "^$1=" | cut -d= -f2-; }
XA=$(getenv XAUTHORITY); DBUS=$(getenv DBUS_SESSION_BUS_ADDRESS)
export DISPLAY=:0 XAUTHORITY="$XA" DBUS_SESSION_BUS_ADDRESS="$DBUS"
echo "DISPLAY=:0 XAUTHORITY=$XA DBUS=$DBUS"
xrandr 2>/dev/null | head -2

minimise_ordinary() {
  for w in $(xprop -root _NET_CLIENT_LIST 2>/dev/null | sed 's/.*# //' | tr ',' ' '); do
    cls=$(xprop -id "$w" WM_CLASS 2>/dev/null | tr -d '"' | awk -F= '{print $2}')
    typ=$(xprop -id "$w" _NET_WM_WINDOW_TYPE 2>/dev/null | awk -F= '{print $2}')
    case "$cls" in *desktop*|*Desktop*) continue;; esac
    case "$typ" in *_NET_WM_WINDOW_TYPE_DESKTOP*) continue;; esac
    xdotool windowminimize "$w" 2>/dev/null || true
  done
}

set_wallpaper() {
  local P="$1"
  python3 - "$CFG" "$DB" "$P" <<'PY'
import sys, sqlite3
cfg, db, val = sys.argv[1], sys.argv[2], sys.argv[3]
s = open(cfg, encoding='utf-8').read()
out = []
for line in s.splitlines():
    if line.startswith('CurrentPath='): line = 'CurrentPath=' + val
    elif line.startswith('CurrentPath2='): line = 'CurrentPath2=' + val
    out.append(line)
open(cfg, 'w', encoding='utf-8').write('\n'.join(out) + '\n')
c = sqlite3.connect(db)
c.execute('delete from CurrentWallpaper')
if val:
    c.execute('insert into CurrentWallpaper(path) values(?)', (val,))
    c.execute('delete from WallpaperData where path=?', (val,))
    c.execute('insert into WallpaperData(path,name,iconpath,type) values(?,?,NULL,NULL)',
              (val, val.rsplit('/', 1)[-1]))
c.commit(); c.close()
PY
}

daily_log() { echo "/home/lmh/.cache/fantascene/log/log_$(date +%Y_%m_%d).txt"; }

launch_app() {
  local tag="$1"
  LANG=zh_CN.UTF-8 QT_QPA_PLATFORM=xcb APPIMAGE_EXTRACT_AND_RUN=1 \
    setsid "$AI" >"$OUT/app-$tag.log" 2>&1 </dev/null &
  echo $! >"$OUT/launcher-$tag.pid"
}

app_pid() {
  ps -eo pid,args | awk '/fs-loader/ && /fantascene-dynamic-wallpaper/ && !/awk/ {print $1}' | head -1
}

cp "$CFG" "$OUT/config.ini.bak"; cp "$DB" "$OUT/fantascene.db.bak"

# run_case <tag> <wallpaper path or empty> <expect: default|video|png|html>
run_case() {
  local tag="$1" path="$2" kind="$3"
  echo "=== CASE $tag path=${path:-<empty>} $(date -Is) ==="
  stop_app
  DL=$(daily_log)
  if [ -f "$DL" ]; then cp "$DL" "$OUT/daily-$tag.before"; BL=$(wc -l < "$DL"); else : >"$OUT/daily-$tag.before"; BL=0; fi
  set_wallpaper "$path"
  launch_app "$tag"
  sleep 14
  local PID; PID=$(app_pid)
  ps -eo pid,args >"$OUT/ps-$tag.txt" 2>/dev/null || true
  echo "APP_PID=${PID:-none}"
  if [ -n "$PID" ] && kill -0 "$PID" 2>/dev/null; then
    pass "C-$tag-1 app process alive (pid $PID)"
    local MAPW; MAPW=$(grep -c 'libQt6WebEngineCore.so.6' "/proc/$PID/maps" 2>/dev/null || true)
    [ "${MAPW:-0}" -ge 1 ] && pass "C-$tag-2 libQt6WebEngineCore mapped" || fail "C-$tag-2 libQt6WebEngineCore mapped"
    echo "MAPS: WebEngine=$MAPW Svg=$(grep -c 'libQt6Svg.so.6' /proc/$PID/maps 2>/dev/null) Charts=$(grep -c 'libQt6Charts.so.6' /proc/$PID/maps 2>/dev/null) Loader=$(grep -m1 -E 'fs-loader|ld-linux-x86-64' /proc/$PID/maps | awk '{print $6}')"
  else
    fail "C-$tag-1 app process alive"
  fi

  # new lines in the app's own cache log
  local CURDL; CURDL=$(daily_log)
  if [ -f "$CURDL" ]; then
    tail -n +$((BL + 1)) "$CURDL" >"$OUT/applog-$tag.txt" 2>/dev/null || : >"$OUT/applog-$tag.txt"
  else
    : >"$OUT/applog-$tag.txt"
  fi
  local NL; NL=$(wc -l <"$OUT/applog-$tag.txt")
  echo "LOG_NEW_LINES=$NL"
  echo "--- stdout tail"; tail -4 "$OUT/app-$tag.log" 2>/dev/null
  echo "--- app log highlights"; grep -E 'mpv\[cplayer/info\]|Image |Video |Failed to initialize|Cannot open|event:' "$OUT/applog-$tag.txt" | head -8

  grep -q 'Failed to initialize a decoder' "$OUT/applog-$tag.txt" \
    && fail "C-$tag-3 no decoder failure in app log" || pass "C-$tag-3 no decoder failure in app log"

  if [ "$kind" = "png" ]; then
    grep -qE '\(png [0-9]+x[0-9]+\)' "$OUT/applog-$tag.txt" && pass "C-$tag-4 mpv decoded PNG ($(grep -oE '\(png [0-9]+x[0-9]+\)' "$OUT/applog-$tag.txt" | head -1))" || fail "C-$tag-4 mpv decoded PNG"
  elif [ "$kind" = "default" ]; then
    grep -qE '\(h264 1920x1080 ' "$OUT/applog-$tag.txt" && pass "C-$tag-4 built-in demo normal.mp4 (h264 1920x1080) decoded" || fail "C-$tag-4 built-in demo normal.mp4 (h264 1920x1080) decoded"
    grep -qE 'VO: \[libmpv\] 1920x1080' "$OUT/applog-$tag.txt" && pass "C-$tag-5 demo video output active 1920x1080" || fail "C-$tag-5 demo video output active 1920x1080"
  elif [ "$kind" = "video" ]; then
    grep -qE 'VO: \[libmpv\]' "$OUT/applog-$tag.txt" && pass "C-$tag-4 mpv video output active" || fail "C-$tag-4 mpv video output active"
  elif [ "$kind" = "html" ]; then
    local WEP; WEP=$(grep -c -- '--webengine-schemes' "$OUT/ps-$tag.txt" || true)
    echo "WEBENGINE_CHILD_PROCS=${WEP:-0}"
    grep -- '--webengine-schemes' "$OUT/ps-$tag.txt" | head -2 | cut -c1-180
    [ "${WEP:-0}" -ge 1 ] && pass "C-$tag-4 WebEngine child processes spawned ($WEP)" || fail "C-$tag-4 WebEngine child processes spawned"
  fi

  minimise_ordinary
  sleep 2
  import -window root "$OUT/desktop-$tag.png" 2>/dev/null || true
  local SZ; SZ=$(stat -c %s "$OUT/desktop-$tag.png" 2>/dev/null || echo 0)
  [ "$SZ" -gt 20000 ] && pass "C-$tag-6 desktop screenshot ($SZ bytes)" || fail "C-$tag-6 desktop screenshot ($SZ bytes)"

  if [ "$kind" = "png" ] && command -v convert >/dev/null 2>&1 && [ "$SZ" -gt 0 ]; then
    local PIX; PIX=$(convert "$OUT/desktop-$tag.png" -gravity center -crop 1x1+0+0 +repage \
      -format '%[fx:int(255*r)],%[fx:int(255*g)],%[fx:int(255*b)]' info: 2>/dev/null)
    echo "PNG_CENTER_PIXEL=$PIX (expect 255,32,64)"
    [ "$PIX" = "255,32,64" ] && pass "C-$tag-7 desktop center pixel is the PNG color" || fail "C-$tag-7 desktop center pixel is $PIX"
  fi
}

# 1) default demo (empty CurrentWallpaper)
run_case default "" default
# 2) y4m video wallpaper
run_case video "$OUT/assets/test.y4m" video
# 3) PNG wallpaper
run_case png "$OUT/assets/test.png" png
# 4) HTML web wallpaper
run_case html "$OUT/assets/test.html" html

# 5) Chinese UI: tray menu + main window
echo "=== CASE ui $(date -Is) ==="
stop_app
set_wallpaper ""
launch_app ui
sleep 12
PID=$(app_pid)
[ -n "$PID" ] && pass "C-ui-1 app process alive (pid $PID)" || fail "C-ui-1 app process alive"
TLINE=$(xwininfo -root -tree 2>/dev/null | grep '16x16' | grep 'fantascene-dynamic-wallpaper' | tail -1)
TID=$(echo "$TLINE" | awk '{print $1}')
POS=$(echo "$TLINE" | awk '{print $NF}')
TX=$(echo "$POS" | sed 's/^+//; s/^.*+\([0-9]*\)+.*$/\1/')
TY=$(echo "$POS" | sed 's/.*+//')
# 解析形如 1234x16+1180+0 的绝对坐标
ABSPOS=$(echo "$POS" | sed 's/^[0-9]*x[0-9]*//')
AX=$(echo "$ABSPOS" | sed 's/^+//; s/+.*//')
AY=$(echo "$ABSPOS" | sed 's/.*+//')
echo "TRAY_WINDOW=$TID POS=$POS ABS=$AX,$AY"
if [ -n "$TID" ] && [ -n "$AX" ] && [ -n "$AY" ]; then
  CX=$((AX + 8)); CY=$((AY + 8))
  xdotool mousemove "$CX" "$CY" click 3
  sleep 2
  import -window root "$OUT/ui-tray-menu.png" 2>/dev/null || true
  TMS=$(stat -c %s "$OUT/ui-tray-menu.png" 2>/dev/null || echo 0)
  [ "$TMS" -gt 50000 ] && pass "C-ui-2 tray context menu screenshot ($TMS bytes)" || fail "C-ui-2 tray context menu screenshot ($TMS bytes)"
  xdotool key Escape
  sleep 1
  xdotool mousemove "$CX" "$CY" click 1
  sleep 4
  MW=$(xdotool search --name "星火壁纸" 2>/dev/null | head -1)
  TITLE=$(xdotool getwindowname "$MW" 2>/dev/null)
  echo "MAIN_WINDOW=$MW TITLE=$TITLE"
  if [ -n "$MW" ]; then
    pass "C-ui-3 main window opens from tray"
    xwininfo -id "$MW" 2>/dev/null | grep -E 'Width|Height|Map State'
    import -window "$MW" "$OUT/ui-main-window.png" 2>/dev/null || true
    MWS=$(stat -c %s "$OUT/ui-main-window.png" 2>/dev/null || echo 0)
    [ "$MWS" -gt 20000 ] && pass "C-ui-4 main window screenshot ($MWS bytes)" || fail "C-ui-4 main window screenshot ($MWS bytes)"
    case "$TITLE" in *星火壁纸*) pass "C-ui-5 window title is Chinese: $TITLE";; *) fail "C-ui-5 window title is Chinese: $TITLE";; esac
  else
    fail "C-ui-3 main window opens from tray"
  fi
  grep -q 'event: *"zh_CN"' "$OUT/applog-default.txt" && pass "C-ui-6 QLocale zh_CN event seen in app log" || fail "C-ui-6 QLocale zh_CN event seen in app log"
else
  fail "C-ui-2 tray icon 16x16 window not found"
fi
echo "--- open windows"; xwininfo -root -tree 2>/dev/null | grep -iE 'fantascene|星火' | head -6
