#!/bin/bash
# 拉取 Gitee 最新源码并同步到 r8build 编译目录（仅编译准备，不含第三方组件）
set -euo pipefail
B=/home/lmh/fantascene-build
UP=$B/build/fantascene-full
DST=$B/r8/build/fantascene-full-app

echo "=== [1/2] git pull Gitee ==="
if [ -d "$UP/.git" ]; then
  cd "$UP"
  git fetch origin --prune
  git reset --hard origin/master
else
  git clone https://gitee.com/liuminghang/fantascene-dynamic-wallpaper.git "$UP"
  cd "$UP"
fi
VER=$(head -1 debian/changelog | sed -E 's/.*\(([0-9.]+(-[0-9]+)?).*/\1/')
echo "VERSION=$VER  COMMIT=$(git log -1 --format='%h %ad %s' --date=short)"

echo "=== [2/2] sync to r8build source tree ==="
# r8build 容器以 root 编译，需先清理旧产物目录（含 root 属主文件）
sudo -n rm -rf "$DST"
cp -a "$UP" "$DST"
echo "SYNC_OK=$DST"
