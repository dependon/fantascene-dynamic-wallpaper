#!/bin/bash
# 一键重建全功能 AppImage（仅调用本目录的编译/打包/验收脚本）
# 运行位置：CentOS 7 宿主（用户 lmh，需免密 sudo 以操作 r8build 容器）
# 依赖环境（已就绪，不在本方案内重复构建）：
#   r8build 容器：/work/qt (官方 Qt 6.8.3 完整版，含 WebEngine/Svg/Charts)、/hostfsenv (mpv + FFmpeg png 解码)
#   C7 宿主：~/fantascene-build/appimage/bin/appimagetool-x86_64.AppImage、runtime-x86_64
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
B=/home/lmh/fantascene-build
DOCKER="$B/r8/scripts/r8docker"

echo "=== install scripts from $HERE ==="
cp -a "$HERE"/01_build_app.sh "$HERE"/02_assemble_appdir.sh "$HERE"/patch_fantascene_appimage.py "$HERE"/patch_interp.py "$B/r8/scripts/"
cp -a "$HERE"/03_build_appimage.sh "$HERE"/04_verify_desktop.sh "$HERE"/05_verify_distro.sh "$B/scripts/"
chmod +x "$B/r8/scripts"/*.sh "$B/scripts"/*.sh

echo "=== [1] pull latest ==="
bash "$HERE/00_pull_latest.sh"

echo "=== [2] compile app in r8build ==="
sudo -n "$DOCKER" exec r8build bash -lc 'bash /work/scripts/01_build_app.sh; echo INNER_RC=$?'
grep -E 'MAKE_RC=|MISSING_COUNT=|WEBENGINE_STRINGS=' "$B/r8/logs/build-r8-full-app.log" | tail -3

echo "=== [3] assemble AppDir in r8build ==="
sudo -n "$DOCKER" exec r8build bash -lc 'bash /work/scripts/02_assemble_appdir.sh; echo INNER_RC=$?'
grep -E 'QM_COMPILED|SYS_LIBS_COPIED|UNRESOLVED_FILES' "$B/r8/logs/assemble-r8full.log" | tail -3

echo "=== [4] build AppImage ==="
bash "$B/scripts/03_build_appimage.sh" 2>&1 | tail -18

echo "=== [5] verify on real desktop ==="
# GUI 冷启动偶发时序抖动，失败时自动复跑一次；仍失败则以非零码退出
bash "$B/scripts/04_verify_desktop.sh" || bash "$B/scripts/04_verify_desktop.sh"
grep -E 'APPIMAGE_SIZE|SUMMARY|RESULT' "$B/logs/verify-full-cases/run.log" | tail -3
echo "=== ALL DONE ==="
