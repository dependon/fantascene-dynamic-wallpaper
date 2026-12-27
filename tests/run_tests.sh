#!/bin/sh
# 构建并运行客户端单元测试（Qt Test）。
# 每个测试进程使用独立的临时 HOME，不会读写真实用户配置或数据库。
# 提交前必须运行本脚本且全部通过（见 CONTRIBUTING.md）。
set -e

ROOT=$(cd "$(dirname "$0")" && pwd)
BUILD="$ROOT/build"
QMAKE=${QMAKE:-qmake6}

mkdir -p "$BUILD"
cd "$BUILD"
"$QMAKE" "$ROOT/tests.pro" CONFIG+=release
make -j"$(nproc 2>/dev/null || echo 2)"

failed=0
for t in tst_clientutils tst_inimanager tst_dbmanager tst_httpclient tst_uploadclient tst_desktoputils tst_iconviewkeys tst_iconviewdeadlock tst_httpdownloader tst_downloadmanager tst_monitorformat tst_monitorwidgets tst_audioanalyzer tst_othersetdialog tst_moresetting tst_playlistsetting tst_settingslogic tst_settingsui tst_layoutgeometry tst_playbackpolicy tst_backupcodec tst_backupio tst_backuppanel tst_presenceservice tst_playbackcontroller tst_policystatus tst_layoutstore tst_layouteditor tst_rendereffects tst_imageeffects tst_slideshow tst_wallpapertypes tst_imagewallpaper tst_filefilters tst_customtitlebar tst_translations tst_helpdialog tst_multiscreen tst_multiscreensim tst_setdesktop; do
    bin="$BUILD/$t/$t"
    if [ ! -x "$bin" ]; then
        echo "FAIL: missing test binary $bin" >&2
        failed=1
        continue
    fi
    tmpHome=$(mktemp -d)
    echo "================ $t ================"
    if ! env -u XDG_CURRENT_DESKTOP HOME="$tmpHome" LC_ALL=C QT_QPA_PLATFORM=offscreen "$bin"; then
        failed=1
    fi
    rm -rf "$tmpHome"
done

if [ "$failed" -eq 0 ]; then
    echo "ALL UNIT TESTS PASSED"
else
    echo "SOME UNIT TESTS FAILED" >&2
fi
exit "$failed"
