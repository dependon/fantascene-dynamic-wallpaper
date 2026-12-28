#!/bin/bash
# 生成 fantascene-debian.10（Qt5 / 无 Wayland 打包）所需的 Debian 源码包三件套。
#
# 用法: debian-qt5/make_source_pkg.sh <输出目录> [修订号，默认 1]
#
# 产物（以 2.1.8-1 为例）:
#   fantascene-dynamic-wallpaper_2.1.8.orig.tar.gz     上游源码（来自 HEAD，排除 debian/ 与 debian-qt5/）
#   fantascene-dynamic-wallpaper_2.1.8-1.debian.tar.gz debian-qt5/ 重命名为 debian/ 后的打包目录
#   fantascene-dynamic-wallpaper_2.1.8-1.dsc           含 Build-Depends 与校验和的描述文件
#
# 注意: orig.tar.gz 用 `git archive HEAD` 生成，工作区未提交的改动不会包含；
#       如需包含新改动请先 commit。
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:?用法: $0 <输出目录> [修订号]}
REV=${2:-1}

VER=$(sed -n 's/^#define APP_VERSION "\([0-9][0-9.]*\)".*/\1/p' "$ROOT/src/application.h" | head -1)
if [ -z "$VER" ]; then
    echo "无法从 src/application.h 解析 APP_VERSION" >&2
    exit 1
fi

mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
cd "$ROOT"

if ! git diff --quiet -- . ':(exclude)debian-qt5' 2>/dev/null; then
    echo "警告: 工作区有未提交改动，orig.tar.gz 只包含 HEAD 提交的内容" >&2
fi

ORIG="fantascene-dynamic-wallpaper_$VER.orig.tar.gz"
DEBTAR="fantascene-dynamic-wallpaper_$VER-$REV.debian.tar.gz"
DSC="fantascene-dynamic-wallpaper_$VER-$REV.dsc"

# 1. 上游 orig.tar.gz（顶层目录带版本号，排除 Debian 打包目录）
git archive --format=tar.gz --prefix="fantascene-dynamic-wallpaper-$VER/" HEAD -- \
    . ':(exclude)debian' ':(exclude)debian-qt5' > "$OUT/$ORIG"

# 2. debian.tar.gz：把 debian-qt5 当作 debian/ 打包，并强制 LF
# 临时目录放在输出目录下（Windows Git Bash 的 mktemp 会返回带盘符和空格的路径，
# 既不便 tar 也不便清理）
TMP="$OUT/.debian-tmp"
rm -rf "$TMP"
mkdir -p "$TMP"
cp -a "$ROOT/debian-qt5" "$TMP/debian"
for f in $(find "$TMP/debian" -type f); do
    sed -i 's/\r$//' "$f"
done
tar -czf "$OUT/$DEBTAR" -C "$TMP" debian
rm -rf "$TMP"

# 3. 从 debian-qt5/control 读取字段生成 dsc（OBS 用 dsc 的 Build-Depends 装依赖）
BD=$(awk '
    /^Build-Depends:/ { f = 1; sub(/^Build-Depends: */, ""); print; next }
    f && /^[[:space:]]/ { print; next }
    f { exit }
' "$ROOT/debian-qt5/control")
MV=$(sed -n 's/^Maintainer: *//p' "$ROOT/debian-qt5/control" | head -1)
HV=$(sed -n 's/^Homepage: *//p' "$ROOT/debian-qt5/control" | head -1)
SV=$(sed -n 's/^Standards-Version: *//p' "$ROOT/debian-qt5/control" | head -1)

md5_of() { md5sum "$1" | awk '{print $1}'; }
sha1_of() { sha1sum "$1" | awk '{print $1}'; }
sha256_of() { sha256sum "$1" | awk '{print $1}'; }
size_of() { stat -c '%s' "$1"; }

{
    echo "Format: 3.0 (quilt)"
    echo "Source: fantascene-dynamic-wallpaper"
    echo "Binary: fantascene-dynamic-wallpaper"
    echo "Architecture: any"
    echo "Version: $VER-$REV"
    echo "Maintainer: $MV"
    echo "Homepage: $HV"
    echo "Standards-Version: $SV"
    echo "Build-Depends: $BD"
    echo "Package-List:"
    echo " fantascene-dynamic-wallpaper deb utils optional arch=any"
    echo "Checksums-Sha1:"
    echo " $(sha1_of "$OUT/$DEBTAR") $(size_of "$OUT/$DEBTAR") $DEBTAR"
    echo " $(sha1_of "$OUT/$ORIG") $(size_of "$OUT/$ORIG") $ORIG"
    echo "Checksums-Sha256:"
    echo " $(sha256_of "$OUT/$DEBTAR") $(size_of "$OUT/$DEBTAR") $DEBTAR"
    echo " $(sha256_of "$OUT/$ORIG") $(size_of "$OUT/$ORIG") $ORIG"
    echo "Files:"
    echo " $(md5_of "$OUT/$DEBTAR") $(size_of "$OUT/$DEBTAR") $DEBTAR"
    echo " $(md5_of "$OUT/$ORIG") $(size_of "$OUT/$ORIG") $ORIG"
} > "$OUT/$DSC"

echo "已生成 $VER-$REV:"
ls -l "$OUT/$ORIG" "$OUT/$DEBTAR" "$OUT/$DSC"
