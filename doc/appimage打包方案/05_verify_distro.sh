#!/bin/bash
# ============================================================================
# 全功能 AppImage 跨发行版冒烟验证（在干净容器 rootfs 内运行，不修改目标系统）
#
# 用法（CentOS 7 宿主机）：
#   TAG=debian12  IMAGE=debian:12  bash ~/appimage/verify_full_distro.sh
#   TAG=ubuntu2204 IMAGE=ubuntu:22.04 bash ~/appimage/verify_full_distro.sh
#   TAG=rocky8    IMAGE=rockylinux:8 bash ~/appimage/verify_full_distro.sh
#   TAG=c7clean   IMAGE=... bash ~/appimage/verify_full_distro.sh
# 可选环境变量：
#   CLICK_TRAY=1   运行中点击托盘图标，验证中文主窗口能否打开
#   GUI_FILE=...   传给应用的壁纸文件（容器内路径，默认 /work/shots/wallpaper-demo.html）
#
# 用例：
#   A  --mpv --version 与 --mpv --vd=help（包内 glibc loader + mpv，检查 png/apng/gif）
#   B  --mpv 解码真实 y4m（video 链路）
#   C  GUI 在真实 GNOME :0 上启动：全屏桌面窗口、WebEngine 子进程（网页壁纸）、
#      进程归属在容器内、HDMI 截图（distro-full-<TAG>.png）
#   输出：~/fantascene-build/appimage/out-full-<TAG>/
#   AppImage 路径可用 AI=... 覆盖
# ============================================================================
set -u
B=/home/lmh/fantascene-build
W=$B/appimage
AI=${AI:-$(ls -t "$W"/fantascene-*-full-x86_64.AppImage 2>/dev/null | head -1)}
D=$B/r8/scripts/r8docker
TAG=${TAG:?set TAG}
IMAGE=${IMAGE:?set IMAGE}
GUI_FILE=${GUI_FILE:-/work/shots/wallpaper-demo.html}
C="ai-$TAG"
O="$W/out-full-$TAG"
mkdir -p "$O"
LOG=$O/gui.log
SHOT=$B/shots/distro-full-$TAG.png

[ -f "$AI" ] || { echo "FATAL: missing AppImage $AI"; exit 1; }
[ -x "$D" ] || { echo "FATAL: missing $D"; exit 1; }

GS=$(pgrep -u "$(id -u)" gnome-shell | head -1)
getenv() { tr '\0' '\n' < "/proc/$GS/environ" | grep -m1 "^$1=" | cut -d= -f2-; }
XA=$(getenv XAUTHORITY)
DBUS=$(getenv DBUS_SESSION_BUS_ADDRESS)
cp "$XA" "$O/xauth.cookie" && chmod 644 "$O/xauth.cookie"

echo "########## FULL $TAG ($IMAGE) $(date -Is) ##########"
echo "APPIMAGE=$(basename "$AI") SIZE=$(stat -c %s "$AI")"
"$D" rm -f "$C" >/dev/null 2>&1 || true
"$D" run -d --name "$C" --net=host --ipc=host \
    --security-opt seccomp=unconfined \
    -v "$AI:/work/fantascene.AppImage:ro" \
    -v "$B/shots:/work/shots:ro" \
    -v "$O:/work/out:rw" \
    -v /tmp/.X11-unix:/tmp/.X11-unix:rw \
    -w /work "$IMAGE" sleep infinity >/dev/null
echo "CONTAINER_RC=$?"

echo "=== BEFORE: untouched $IMAGE ==="
"$D" exec "$C" bash -lc '
  echo "OS=$(. /etc/os-release; echo "$PRETTY_NAME")"
  echo "KERNEL=$(uname -r)"
  echo "LIBC=$(ldd --version 2>&1 | head -1)"
  echo "HAS_BASH=$([ -x /bin/bash ] && echo yes || echo no)"
  echo "TMP_NOEXEC=$(awk "/ \/tmp /{print \$4}" /proc/mounts | grep -q noexec && echo yes || echo no)"
' 2>&1

echo "=== A: --mpv version + codec list (env -i, APPIMAGE_EXTRACT_AND_RUN=1) ==="
"$D" exec "$C" env -i HOME=/root PATH=/usr/bin:/bin \
    APPIMAGE_EXTRACT_AND_RUN=1 \
    /work/fantascene.AppImage --mpv --version 2>&1 | head -3
A_RC=${PIPESTATUS[0]}
echo "A_RC=$A_RC"
"$D" exec "$C" env -i HOME=/root PATH=/usr/bin:/bin \
    APPIMAGE_EXTRACT_AND_RUN=1 \
    /work/fantascene.AppImage --mpv --no-config --vd=help >"$O/vd-help.txt" 2>&1
VD_RC=$?
echo "VD_RC=$VD_RC"
for c in png apng gif rawvideo h264; do
  if grep -qE "^ +$c " "$O/vd-help.txt"; then echo "DECODER_$c=YES"; else echo "DECODER_$c=NO"; fi
done

echo "=== B: real y4m decode via bundled mpv ==="
"$D" exec "$C" env -i HOME=/root PATH=/usr/bin:/bin \
    APPIMAGE_EXTRACT_AND_RUN=1 \
    timeout 40 /work/fantascene.AppImage --mpv --no-config --vo=null --ao=null --frames=1 \
    /work/shots/wallpaper-demo.y4m 2>&1 | tail -3
B_RC=${PIPESTATUS[0]}
echo "B_RC=$B_RC"

echo "=== C: GUI on real GNOME :0 (wallpaper=$GUI_FILE) ==="
"$D" exec r8run bash -lc '
  for f in /work/logs/r8-*.pid; do
    [ -f "$f" ] || continue
    P=$(cat "$f" 2>/dev/null); [ -n "$P" ] && kill "$P" 2>/dev/null
  done
  sleep 1
  ps -eo pid=,args= | awk "\$2 ~ /^\/usr\/bin\/fantascene-dynamic-wallpaper/ {print \$1}" | xargs -r kill 2>/dev/null
  rm -f /home/lmh/.cache/fantascene/single
' >/dev/null 2>&1

rm -f "$LOG" "$SHOT"
"$D" exec "$C" env -i HOME=/root PATH=/usr/bin:/bin USER=root LOGNAME=root \
    DISPLAY=:0 XAUTHORITY=/work/out/xauth.cookie \
    DBUS_SESSION_BUS_ADDRESS="$DBUS" \
    XDG_RUNTIME_DIR=/tmp QT_QPA_PLATFORM=xcb \
    APPIMAGE_EXTRACT_AND_RUN=1 \
    timeout 60 /work/fantascene.AppImage "$GUI_FILE" > "$LOG" 2>&1 &
CPID=$!
sleep 24

echo "--- window + ownership proof (DURING run) ---"
WLINES=$(DISPLAY=:0 XAUTHORITY="$XA" xwininfo -root -tree 2>/dev/null \
         | grep -i "fantascene-dynamic-wallpaper" | grep -v "16x16")
echo "$WLINES" | head -5
WID=$(echo "$WLINES" | grep -E "2358x1278|[0-9]{3,}x[0-9]{3,}" | head -1 | awk '{print $1}')
echo "FULLSCREEN_WINDOW=$WID"
if [ -n "$WID" ]; then
    WPID=$(DISPLAY=:0 XAUTHORITY="$XA" xprop -id "$WID" _NET_WM_PID 2>/dev/null | awk -F'= ' '{print $2}' | tr -d ' ')
    echo "WINDOW_PID_IN_CONTAINER=$WPID"
    "$D" exec "$C" bash -lc "echo -n 'CMDLINE='; tr '\0' ' ' < /proc/$WPID/cmdline 2>/dev/null | cut -c1-200; echo; echo -n 'CGROUP='; grep -o 'docker-[0-9a-f]*' /proc/$WPID/cgroup 2>/dev/null | head -1; echo -n 'MAPS_WEBENGINE='; grep -c 'libQt6WebEngineCore.so.6' /proc/$WPID/maps 2>/dev/null; echo -n 'MAPS_SVG='; grep -c 'libQt6Svg.so.6' /proc/$WPID/maps 2>/dev/null" 2>&1
fi

"$D" exec "$C" bash -lc '
  : > /work/out/ps-container.txt
  for p in /proc/[0-9]*; do
    [ -r "$p/cmdline" ] || continue
    c=$(tr "\0" " " < "$p/cmdline" 2>/dev/null)
    [ -n "$c" ] && echo "${p#/proc/} $c" >> /work/out/ps-container.txt
  done
  echo "WEBENGINE_CHILDREN=$(grep -c -- "--webengine-schemes" /work/out/ps-container.txt)"
  echo "FSRT_LD=$([ -e /tmp/.fsrt/ld.so ] && echo yes || echo no)"
  echo "APP_PROCS=$(grep -c "fs-loader" /work/out/ps-container.txt)"
' 2>&1 | grep -vE '^grep'

if [ "${CLICK_TRAY:-0}" = "1" ]; then
    TLINE=$(DISPLAY=:0 XAUTHORITY="$XA" xwininfo -root -tree 2>/dev/null \
            | grep '16x16' | grep 'fantascene-dynamic-wallpaper' | tail -1)
    POS=$(echo "$TLINE" | awk '{print $NF}')
    case "$POS" in +*) ABSPOS="$POS";; *) ABSPOS=$(echo "$POS" | sed 's/^[0-9]*x[0-9]*//');; esac
    TX=$(echo "$ABSPOS" | sed 's/^+//; s/+.*//')
    TY=$(echo "$ABSPOS" | sed 's/.*+//')
    echo "TRAY=$TLINE CLICK=$((TX+8)),$((TY+8))"
    if [ -n "$TX" ] && [ -n "$TY" ]; then
        DISPLAY=:0 XAUTHORITY="$XA" xdotool mousemove "$((TX+8))" "$((TY+8))" click 1
        sleep 4
        echo "--- windows after tray click ---"
        DISPLAY=:0 XAUTHORITY="$XA" xwininfo -root -tree 2>/dev/null \
            | grep -E "星火|幻想|fantacy|fantascene" | head -8
    fi
fi

echo "--- screenshot ---"
DISPLAY=:0 XAUTHORITY="$XA" DBUS_SESSION_BUS_ADDRESS="$DBUS" \
    gnome-screenshot -f "$SHOT" 2>&1
echo "SHOT_RC=$?"; ls -lh "$SHOT" 2>/dev/null
wait "$CPID"
C_RC=$?
echo "C_RC=$C_RC  (124 = alive until timeout, good)"
echo "--- app log (tail) ---"
tail -25 "$LOG"

echo "=== AFTER: target system unchanged ==="
"$D" exec "$C" bash -lc '
  echo "OS=$(. /etc/os-release; echo "$PRETTY_NAME")"
  echo "PKG_INSTALLED=$( (dpkg -l 2>/dev/null || rpm -qa 2>/dev/null) | wc -l )"
  echo "FONTCONFIG=$([ -e /etc/fonts/fonts.conf ] && echo yes || echo no)"
' 2>&1
echo "RESULT_full_$TAG: A_RC=$A_RC VD_RC=$VD_RC B_RC=$B_RC C_RC=$C_RC WINDOW=${WID:-none} WEBENGINE=$(grep -c -- '--webengine-schemes' "$O/ps-container.txt" || true) SHOT=$(basename "$SHOT")"
echo "=== DONE FULL $TAG $(date -Is) ==="
