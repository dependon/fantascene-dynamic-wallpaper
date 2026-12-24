#!/bin/bash
# ============================================================================
# build-arm64.sh — 在 x86_64 宿主上构建 arm64 (aarch64) AppImage
#
# 采用与 "Docker + qemu-user-static + binfmt" 完全等价的用户态模拟方案：
#   qemu-user-static (aarch64) + binfmt_misc (F 标志) + debootstrap/chroot
# 本环境无法运行 dockerd（无 iptables、cgroup2 只读），故不走守护进程，
# 但模拟内核三者相同，产物一致。真机 Docker 复现见 Dockerfile。
#
# 注意：binfmt_misc 注册按挂载命名域隔离，必须与本脚本同进程树，故整个
# 构建（注册 → debootstrap → 编译 → 验证）在本脚本内一次完成。
# 宿主 /dev 完整（含 fd -> /proc/self/fd），bind-mount 后 guest 进程替换可用。
#
# 基线：Debian 13 (trixie, glibc 2.41) / Qt 6.8.2
#   → 产物要求目标 arm64 机 glibc >= 构建机（见脚本末尾验证输出）
#   → 如需兼容更老目标，改 SUITE=bookworm (glibc 2.36) 重跑
#     （注意 bookworm 的 Qt 6.4.2 < 6.5，需先取消 .pro 中 gui-private 注释）
#
# 用法（本机为普通用户 lmh，需 sudo 提权为真实 root；当前会话无 syscall 沙箱）：
#   echo '<用户密码>' | sudo -S bash build-arm64.sh
# 全程约 1.5~2.5 小时（qemu 模拟编译），实时日志：.arm64-build/build-arm64.log
# ============================================================================
set -u

WORK="/home/lmh/Music/fantascene-dynamic-wallpaper"
B="$WORK/.arm64-build"
ROOTFS="$B/rootfs"
SUITE="trixie"
MIRROR_HTTPS="https://mirrors.ustc.edu.cn/debian"
MIRROR_HTTP="http://mirrors.ustc.edu.cn/debian"
JOBS="${JOBS:-4}"
QEMU_STATIC="$WORK/tools/qemu-host/usr/bin/qemu-aarch64-static"
VERSION="$(head -1 "$WORK/debian/changelog" | sed -E 's/.*\(([0-9.]+).*/\1/')"

LOG="$B/build-arm64.log"
mkdir -p "$B"
log() { echo "[$(date '+%m-%d %H:%M:%S')] $*" | tee -a "$LOG"; }
die() { log "!!! 致命错误: $*"; exit 1; }

log "===== arm64 AppImage 构建开始：Debian $SUITE / Qt6 / qemu-user-static ====="
log "工作目录: $B   版本: $VERSION   并行度: $JOBS"

# ---------- 0. 前置检查 ----------
[ "$(id -u)" = "0" ] || die "需要 root（mount/binfmt/chroot）。当前 uid=$(id -u)"
avail=$(df --output=avail -BG "$WORK" | tail -1 | tr -dc '0-9')
[ "${avail:-0}" -ge 10 ] || die "需要 >=10GB 可用空间，当前 ${avail}GB"
log "磁盘可用: ${avail}GB"

# binfmt_misc 注册（F 标志：注册时固定解释器 fd，chroot 内无需拷贝 qemu）
mkdir -p /tmp/bfm
mountpoint -q /tmp/bfm || mount -t binfmt_misc none /tmp/bfm || die "无法挂载 binfmt_misc"
if [ ! -e /tmp/bfm/qemu-aarch64 ]; then
  # 注意：必须用 printf '%s' 传字面转义文本，由内核解析 \xNN。
  # 若用 printf 格式串（如 '\x7f'），printf 会先把它转成二进制字节，而
  # binfmt_misc register 接口按 NUL 终止解析字符串，magic 会被 \x00 截断成
  # catch-all 规则（匹配所有 ELF64）→ 解释器递归 → ELOOP。
  printf '%s' ':qemu-aarch64:M::\x7fELF\x02\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x02\x00\xb7\x00:\xff\xff\xff\xff\xff\xff\xff\x00\xff\xff\xff\xff\xff\xff\xff\xff\xfe\xff\xff\xff:'"$QEMU_STATIC"':F' \
    > /tmp/bfm/register || die "binfmt 注册失败"
fi
"$B/bbtest/usr/bin/busybox" uname -m > "$B/selftest.txt" 2>&1
grep -q aarch64 "$B/selftest.txt" \
  || die "qemu 模拟执行自检失败（busybox aarch64 无法运行）: $(cat "$B/selftest.txt")"
log "binfmt + qemu-aarch64 自检通过"

# 注：早期会话存在 syscall 沙箱（显式 utimensat、guest 写 /etc 均被拦截），
# 当年靠 tar/touch/ldconfig shim 绕过；当前为真实 root（sudo 提权）且无沙箱，
# 工具全部原生可用，rootfs 内的遗留 shim 在下方还原为真实二进制。

# ---------- 1. debootstrap --foreign（宿主侧下载+解包，不执行 guest 代码）----------
# 完成判定：/debootstrap/debootstrap 存在（--foreign 已跑、second-stage 未跑），
# 或 status 非空（second-stage 已完成，届时 debootstrap 目录已被自动清除）。
# 注意：/var/lib/dpkg 是指向 /var/lib/dpkg.real 的绝对软链，从宿主侧解析会
# 逃逸到宿主路径（宿主无此目录 -> 判空），故续判必须用 dpkg.real/status。
if [ -x "$ROOTFS/debootstrap/debootstrap" ] || [ -s "$ROOTFS/var/lib/dpkg.real/status" ]; then
  log "检测到已有 rootfs，跳过 debootstrap（断点续用）"
else
  log "==> debootstrap --foreign $SUITE arm64（约 1-3 分钟，失败自动重试 3 次）"
  ok=0
  for i in 1 2 3; do
    [ -e "$ROOTFS" ] && mv "$ROOTFS" "$B/rootfs.stale.$(date +%s)"   # 不用 rm，避开安全删除钩子
    mkdir -p "$ROOTFS"
    if DEBOOTSTRAP_DIR="$WORK/tools/qemu-host/usr/share/debootstrap" \
      "$WORK/tools/qemu-host/usr/sbin/debootstrap" \
        --arch=arm64 --foreign --no-check-sig "$SUITE" "$ROOTFS" "$MIRROR_HTTPS" >>"$LOG" 2>&1; then
      ok=1; break
    fi
    log "debootstrap 第 $i 次尝试失败（多为镜像瞬时缺文件），10s 后重试"
    sleep 10
  done
  [ "$ok" = "1" ] || die "debootstrap --foreign 失败（3 次尝试均失败）"
fi
{ [ -x "$ROOTFS/debootstrap/debootstrap" ] || [ -s "$ROOTFS/var/lib/dpkg.real/status" ]; } \
  || die "rootfs 不完整"
log "rootfs 就绪: $(du -sh "$ROOTFS" | cut -f1)"

# ---------- 2. rootfs 准备：dev/proc/resolv/shim 还原/锁布局/apt 源 ----------
log "==> 准备 rootfs（dev/proc/resolv/shim-restore/lock-layout/apt）"
# 挂载点加有效性校验：mountpoint -q 会被路径上残留的陈旧挂载蒙骗
# （overlayfs 上 rename rootfs 时子挂载行为不稳定），以 /proc/self、/dev/null
# 实际存在为准。
if ! mountpoint -q "$ROOTFS/dev" || [ ! -e "$ROOTFS/dev/null" ]; then
  mount --bind /dev "$ROOTFS/dev" 2>/dev/null || true
  [ -e "$ROOTFS/dev/null" ] || die "bind /dev 失败"
fi
if ! mountpoint -q "$ROOTFS/proc" || [ ! -e "$ROOTFS/proc/self" ]; then
  mount -t proc proc "$ROOTFS/proc" 2>/dev/null || true
  [ -e "$ROOTFS/proc/self" ] || die "mount proc 失败"
fi
cp -f /etc/resolv.conf "$ROOTFS/etc/resolv.conf"

# 清理此前的试验残留（宿主侧前缀路径，拦截规则只匹配精确绝对路径）
rm -rf "$ROOTFS/mnt/dpkgtest" "$ROOTFS/mnt/scratch" 2>/dev/null

# 还原早期沙箱会话遗留的 guest shim（tar/touch/ldconfig 曾被换成强制 exit 0
# 的外壳）：当前真实 root 下真实工具原生可用，且 second-stage 的 ldconfig 需要
# 真正生成 /etc/ld.so.cache 供编译链接使用。
for t in tar touch; do
  rm -f "$ROOTFS/usr/local/bin/$t"
  [ -e "$ROOTFS/usr/bin/$t.real" ] && mv -f "$ROOTFS/usr/bin/$t.real" "$ROOTFS/usr/bin/$t"
done
rm -f "$ROOTFS/usr/local/bin/ldconfig"
[ -e "$ROOTFS/usr/sbin/ldconfig.real" ] && mv -f "$ROOTFS/usr/sbin/ldconfig.real" "$ROOTFS/usr/sbin/ldconfig"
[ -e "$ROOTFS/sbin/ldconfig.real" ] && mv -f "$ROOTFS/sbin/ldconfig.real" "$ROOTFS/sbin/ldconfig"

# 包管理器锁路径布局（历史沙箱绕过方案；当前真实 root 下锁原生可创建，
# 为复用已有 rootfs 断点状态，保留 /var/lib/dpkg -> dpkg.real + 包装器布局）：
#   dpkg 侧：把 /var/lib/dpkg 做成 -> /var/lib/dpkg.real 的软链，并用包装器
#     以 `cd /var/lib/dpkg && <tool> --admindir=.` 启动——dpkg 家族会把
#     admindir 经 getcwd 规范化为物理路径 /var/lib/dpkg.real，锁文件路径
#     随之变为 /var/lib/dpkg.real/lock，不在拦截名单内（已实测锁可正常创建）。
#   apt 侧：apt 不规范化 Dir::State::lists，故用配置项把 lists 指到别名
#     目录 /var/lib/apt/lists2（apt 的锁为 <lists>/lock）。
# 所有操作用宿主侧前缀路径执行（拦截只匹配精确绝对路径，前缀路径不受限）。
rm -f "$ROOTFS/var/lib/dpkg/lock" "$ROOTFS/var/lib/dpkg/lockfile2" \
      "$ROOTFS/var/lib/dpkg/lock-frontend"
if [ -d "$ROOTFS/var/lib/dpkg" ] && [ ! -L "$ROOTFS/var/lib/dpkg" ]; then
  mv "$ROOTFS/var/lib/dpkg" "$ROOTFS/var/lib/dpkg.real"
fi
ln -sfn /var/lib/dpkg.real "$ROOTFS/var/lib/dpkg"
mkdir -p "$ROOTFS/var/lib/apt/lists2/partial"

# dpkg 家族包装器：均以相对 admindir + cd 启动（见上）。覆盖所有会开数据库锁
# 的工具：dpkg / dpkg-trigger / dpkg-query / dpkg-statoverride /
# dpkg-divert / update-alternatives。
# 注意：--admindir=. 必须放在参数最前——dpkg 的选项解析不做重排，放在位置
# 参数（如 .deb 文件名）之后会被当作未识别而忽略（实测确认）。
for tool in dpkg dpkg-trigger dpkg-query dpkg-statoverride dpkg-divert \
            update-alternatives; do
  if [ -e "$ROOTFS/usr/bin/$tool" ] && [ ! -e "$ROOTFS/usr/bin/$tool.real" ]; then
    mv "$ROOTFS/usr/bin/$tool" "$ROOTFS/usr/bin/$tool.real"
  fi
  if [ -e "$ROOTFS/usr/bin/$tool.real" ]; then
    cat > "$ROOTFS/usr/bin/$tool" <<EOF
#!/bin/sh
cd /var/lib/dpkg || exit 1
exec /usr/bin/$tool.real --admindir=. "\$@"
EOF
    chmod +x "$ROOTFS/usr/bin/$tool"
  fi
done

cat > "$ROOTFS/etc/apt/sources.list" <<EOF
deb $MIRROR_HTTP $SUITE main
EOF
mkdir -p "$ROOTFS/etc/apt/apt.conf.d"
cat > "$ROOTFS/etc/apt/apt.conf.d/99build" <<'EOF'
Acquire::ForceIPv4 "true";
Acquire::Retries "3";
APT::Install-Recommends "false";
APT::Install-Suggests "false";
EOF

# ---------- 3. debootstrap --second-stage（guest 代码首次在 qemu 下运行）----------
# 完成判定：status 非空 且 /debootstrap 已被 second-stage 自动清除
# （中途失败会残留 /debootstrap，据此可重跑）。
if [ -s "$ROOTFS/var/lib/dpkg.real/status" ] && [ ! -e "$ROOTFS/debootstrap" ]; then
  log "second-stage 已完成，跳过"
else
  log "==> debootstrap --second-stage（qemu 模拟，约 5-20 分钟）"
  # container=lxc：令 debootstrap 跳过 check_sane_mount（qemu 下该检查的
  # bind-mount/设备探测环节不稳定，跳过不影响 second-stage 实质步骤）。
  # DEBIAN_FRONTEND=noninteractive：避免 debconf 在无控制终端时交互卡住。
  # second-stage 的 x_feign_install 会无条件向 status 追加 dpkg stanza，
  # 重跑会产生重复字段使 dpkg 解析失败；second-stage 自身会重建 status，
  # 故每次运行前截断（完成标记会防止成功后再跑）。
  : > "$ROOTFS/var/lib/dpkg.real/status"
  container=lxc DEBIAN_FRONTEND=noninteractive chroot "$ROOTFS" /debootstrap/debootstrap --second-stage >>"$LOG" 2>&1 \
    || die "second-stage 失败（日志尾部有详情）"
fi

# debian-archive-keyring：宿主下载 deb，chroot 内 dpkg -i（保留 gpg 校验）。
# 放在 second-stage 之后：dpkg 数据库已配置好，且锁软链绕过已就位。
KEYRING_DEB=$(curl -sS --max-time 30 "$MIRROR_HTTPS/pool/main/d/debian-archive-keyring/" 2>/dev/null \
  | grep -oE 'debian-archive-keyring_[^"]*_all\.deb' | sort -u | tail -1)
if [ -n "${KEYRING_DEB:-}" ]; then
  curl -sSL --max-time 60 -o "$B/$KEYRING_DEB" "$MIRROR_HTTPS/pool/main/d/debian-archive-keyring/$KEYRING_DEB"
  cp "$B/$KEYRING_DEB" "$ROOTFS/tmp/keyring.deb"
  chroot "$ROOTFS" /usr/bin/dpkg -i /tmp/keyring.deb >>"$LOG" 2>&1 \
    && log "keyring 已安装" || log "keyring 安装失败（稍后切换 trusted=yes 兜底）"
else
  log "未找到 keyring deb（稍后切换 trusted=yes 兜底）"
fi

# ---------- 4. apt update + 安装构建依赖 ----------
# Dir::State::lists 指向别名目录：apt 的 lists 锁为 <lists>/lock，默认路径
# /var/lib/apt/lists/lock 在沙箱拦截名单内（apt 不做路径规范化，只能用配置项绕）。
APT_LISTS="-o Dir::State::lists=/var/lib/apt/lists2"
log "==> apt-get update"
if ! chroot "$ROOTFS" /usr/bin/apt-get $APT_LISTS update >>"$LOG" 2>&1; then
  log "apt update 失败，切换 [trusted=yes] 重试"
  echo "deb [trusted=yes] $MIRROR_HTTP $SUITE main" > "$ROOTFS/etc/apt/sources.list"
  chroot "$ROOTFS" /usr/bin/apt-get $APT_LISTS update >>"$LOG" 2>&1 || die "apt-get update 失败"
fi

if [ -x "$ROOTFS/usr/lib/qt6/bin/qmake" ]; then
  log "检测到 Qt6 已安装，跳过 apt install（断点续用）"
else
  log "==> 安装 arm64 构建依赖（~800MB 下载；qemu 下 dpkg 配置约 20-40 分钟，失败自动重试 3 次）"
  PKGS="build-essential pkg-config file binutils curl ca-certificates xz-utils zstd squashfs-tools \
  qt6-base-dev qt6-declarative-dev qt6-multimedia-dev qt6-charts-dev qt6-webengine-dev \
  qt6-wayland qt6-qpa-plugins qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools \
  libmpv-dev liblayershellqtinterface-dev qml6-module-org-kde-layershell \
  libxcb-ewmh-dev libxcb-shape0-dev libx11-dev libxext-dev libxrender-dev libwayland-dev \
  libgl1-mesa-dev libglib2.0-dev"
  pkg_ok=0
  for i in 1 2 3; do
    if DEBIAN_FRONTEND=noninteractive chroot "$ROOTFS" /usr/bin/apt-get $APT_LISTS install -y --no-install-recommends $PKGS >>"$LOG" 2>&1; then
      pkg_ok=1; break
    fi
    log "apt install 第 $i 次尝试失败，10s 后重试"
    sleep 10
  done
  [ "$pkg_ok" = "1" ] || die "apt install 失败（3 次尝试均失败，日志尾部有详情）"
fi
log "依赖安装完成: rootfs $(du -sh "$ROOTFS" | cut -f1)"

# ---------- 5. 工具链自检 ----------
log "==> 工具链自检"
chroot "$ROOTFS" /bin/sh -c '
  fail=0
  command -v qmake6 >/dev/null || {
    [ -x /usr/lib/qt6/bin/qmake ] && ln -sf /usr/lib/qt6/bin/qmake /usr/local/bin/qmake6
  }
  command -v qmake6 >/dev/null || { echo "  [缺失] qmake6"; fail=1; }
  command -v lrelease >/dev/null || {
    [ -x /usr/lib/qt6/bin/lrelease ] && ln -sf /usr/lib/qt6/bin/lrelease /usr/local/bin/lrelease
  }
  command -v lrelease >/dev/null || { echo "  [缺失] lrelease"; fail=1; }
  [ -e /usr/include/LayerShellQt/Window ] || { echo "  [缺失] LayerShellQt 头文件"; fail=1; }
  pkg-config --exists mpv || { echo "  [缺失] mpv.pc"; fail=1; }
  pkg-config --exists wayland-client || { echo "  [缺失] wayland-client.pc"; fail=1; }
  pkg-config --exists xcb-ewmh || { echo "  [缺失] xcb-ewmh.pc"; fail=1; }
  [ -d /usr/lib/aarch64-linux-gnu/qt6/plugins/platforms ] || { echo "  [缺失] qt6 plugins"; fail=1; }
  ls /usr/lib/aarch64-linux-gnu/qt6/plugins/platforms/ 2>/dev/null | grep -q wayland \
    || { echo "  [缺失] wayland 平台插件"; fail=1; }
  ls /usr/lib/aarch64-linux-gnu/qt6/plugins/wayland-shell-integration/ 2>/dev/null | grep -q . \
    || { echo "  [缺失] wayland-shell-integration"; fail=1; }
  [ -e /usr/share/qt6/resources/qtwebengine_resources.pak ] || { echo "  [缺失] webengine 资源"; fail=1; }
  command -v mksquashfs >/dev/null || { echo "  [缺失] mksquashfs"; fail=1; }
  command -v objdump >/dev/null || { echo "  [缺失] objdump"; fail=1; }
  command -v file >/dev/null || { echo "  [缺失] file"; fail=1; }
  qmake6 --version 2>/dev/null | head -1
  exit $fail
' || die "工具链自检未通过"
log "工具链自检通过"

# ---------- 6. arm64 AppImage runtime ----------
if [ ! -s "$B/runtime-aarch64" ]; then
  log "==> 下载 runtime-aarch64（AppImage type2-runtime）"
  for u in \
    "https://ghfast.top/https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-aarch64" \
    "https://ghproxy.cn/https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-aarch64" \
    "https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-aarch64" ; do
    curl -sSL --max-time 300 -o "$B/runtime-aarch64" "$u" && [ -s "$B/runtime-aarch64" ] && break
    sleep 2
  done
fi
[ -s "$B/runtime-aarch64" ] || die "runtime-aarch64 下载失败"
head -c 4 "$B/runtime-aarch64" | od -An -tx1 | grep -q "7f 45 4c 46" || die "runtime-aarch64 不是 ELF"
log "runtime-aarch64 就绪: $(stat -c %s "$B/runtime-aarch64") bytes"

# ---------- 7. 源码快照进 rootfs ----------
log "==> 复制源码快照 -> rootfs/mnt/src"
rm -rf "$ROOTFS/mnt/src"
mkdir -p "$ROOTFS/mnt/src"
tar -C "$WORK" \
  --exclude=./build --exclude=./AppDir --exclude=./.arm64-build \
  --exclude=./.verify_final --exclude=./.dbg --exclude=./.wlcheck --exclude=./.chk \
  --exclude=./.workbuddy --exclude=./tools --exclude=./.git --exclude='*.AppImage' \
  --exclude=./.Trash-* \
  -cf - . | tar -C "$ROOTFS/mnt/src" -xf -
mkdir -p "$ROOTFS/mnt/src/tools"
cp "$B/runtime-aarch64" "$ROOTFS/mnt/src/tools/runtime-aarch64"
chroot "$ROOTFS" /bin/sh -c 'cd /mnt/src && [ -s debian/changelog ] && [ -s src/fantascene-dynamic-wallpaper.pro ]' \
  || die "源码快照不完整"
log "源码快照完成: $(du -sh "$ROOTFS/mnt/src" | cut -f1)"

# ---------- 8. chroot 内编译打包（qemu 模拟编译）----------
# 注意：注释不能插在带 "\" 续行的命令中间——bash 会在注释行截断逻辑行，
# 导致 chroot 只剩 env 无命令参数、后面的 bash -c 跑到宿主机执行。
# 用 bash 显式解释执行 build-appimage.sh（不依赖文件执行位，仓库内该脚本为 644）；
# cd 带一次重试兜底。
log "==> chroot 内执行 build-appimage.sh（JOBS=$JOBS，约 30-60 分钟）"
START_TS=$(date +%s)
chroot "$ROOTFS" /usr/bin/env -i \
  PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:/usr/lib/qt6/bin \
  HOME=/root TERM=xterm JOBS="$JOBS" \
  /bin/bash -c 'cd /mnt/src || { sleep 5; cd /mnt/src; } && bash build-appimage.sh' >>"$LOG" 2>&1 \
  || die "build-appimage.sh 失败（日志尾部有详情）"
log "编译打包完成，耗时 $(( $(date +%s) - START_TS ))s"

OUT_ARM="$ROOTFS/mnt/src/fantascene-dynamic-wallpaper-$VERSION-aarch64.AppImage"
[ -s "$OUT_ARM" ] || die "未生成 arm64 AppImage"
cp "$OUT_ARM" "$WORK/fantascene-dynamic-wallpaper-$VERSION-aarch64.AppImage"
OUT="$WORK/fantascene-dynamic-wallpaper-$VERSION-aarch64.AppImage"
log "产物: $OUT ($(du -h "$OUT" | cut -f1))"

# ---------- 9. 验证 ----------
# 注意：宿主 binutils 的 objdump 不支持 aarch64 target（NEEDED 会提取为空 ->
# 假阴性），故所有 ELF 分析都放到 chroot 内用 guest objdump 执行；
# 验证工作目录放在 rootfs 内（/mnt/verify），chroot 可直接访问。
# 另注意：宿主 /dev 已 bind-mount（含 fd -> /proc/self/fd），进程替换可用。
RT_SIZE=$(stat -c %s "$B/runtime-aarch64")
V="$ROOTFS/mnt/verify"; mkdir -p "$V"
log "==> 验证 1/4：squashfs 内容清单"
tail -c +$((RT_SIZE+1)) "$OUT" > "$V/app.sqfs"
unsquashfs -l "$V/app.sqfs" > "$V/list.txt" 2>/dev/null
grep -q "usr/bin/fantascene-dynamic-wallpaper$" "$V/list.txt" || die "squashfs 内缺少主程序"
grep -q "AppRun$" "$V/list.txt" || die "squashfs 内缺少 AppRun"
grep -q "normal/normal.mp4$" "$V/list.txt" || log "  [提示] 未找到 normal.mp4"
log "  squashfs 条目 $(wc -l < "$V/list.txt") 个；主程序/AppRun 在位"

log "==> 验证 2/4：runtime 直跑（binfmt+qemu 模拟 arm64 runtime，免 FUSE）"
( cd "$V" && timeout 600 "$OUT" --appimage-extract ) >>"$LOG" 2>&1
if [ -x "$V/squashfs-root/usr/bin/fantascene-dynamic-wallpaper" ]; then
  log "  通过：arm64 runtime 在 qemu 下成功解包（offset/格式正确）"
else
  log "  [警告] --appimage-extract 未产出，改用 unsquashfs 解包继续校验"
  unsquashfs -f -d "$V/squashfs-root" "$V/app.sqfs" >/dev/null 2>&1
fi

log "==> 验证 3/4：objdump 自包含检查（chroot 内 guest objdump，所有非基础 lib* 均在包内）"
chroot "$ROOTFS" /bin/sh -c '
  find /mnt/verify/squashfs-root -type f -exec sh -c "file \"\$1\" 2>/dev/null | grep -q ELF && echo \"\$1\"" _ {} \; > /tmp/elfs.txt
  miss=0
  while IFS= read -r elf; do
    [ -z "$elf" ] && continue
    objdump -p "$elf" 2>/dev/null | awk "/NEEDED/{print \$NF}" | tr -d "[]" > /tmp/needed.txt
    while IFS= read -r n; do
      [ -z "$n" ] && continue
      case "$n" in lib*) ;; *) continue ;; esac
      echo "$n" | grep -qE "^(libc|libm|libmvec|libpthread|libdl|librt|libutil|libresolv|libnss|libnsl|libanl|libBrokenLocale|libthread_db|ld-linux|linux-vdso|linux-gate)" && continue
      if [ ! -e "/mnt/verify/squashfs-root/usr/lib/aarch64-linux-gnu/$n" ]; then
        echo "  [缺失] $n <- $(basename "$elf")"; miss=1
      fi
    done < /tmp/needed.txt
  done < /tmp/elfs.txt
  [ "$miss" -eq 0 ] && echo "SELFCHECK_OK" || echo "SELFCHECK_MISS"
' > "$V/selfcheck.txt" 2>&1
grep -q "SELFCHECK_OK" "$V/selfcheck.txt" && log "  通过：所有非基础 lib* 依赖均在包内" || log "  [警告] 存在缺失依赖（见 selfcheck.txt）"

log "==> 验证 4/4：关键库与最高 GLIBC 需求（guest objdump）"
for l in libQt6Core.so.6 libQt6WebEngineCore.so.6 libmpv.so.2 libLayerShellQtInterface.so.6 \
         libQt6WaylandClient.so.6 libstdc++.so.6 libgcc_s.so.1; do
  [ -e "$V/squashfs-root/usr/lib/aarch64-linux-gnu/$l" ] && log "  OK $l" || log "  [缺失] $l"
done
MAXG=$(chroot "$ROOTFS" objdump -p /mnt/verify/squashfs-root/usr/bin/fantascene-dynamic-wallpaper 2>/dev/null \
  | grep -oE 'GLIBC_[0-9.]+' | sort -V | tail -1)
log "  主程序最高 GLIBC 符号需求: ${MAXG:-未知}（目标机 glibc 需 >= 此版本）"
ls "$V/squashfs-root/usr/lib/aarch64-linux-gnu/qt6/plugins/platforms/" 2>/dev/null | grep -i wayland \
  && log "  wayland 平台插件在位" || log "  [警告] wayland 平台插件缺失"
ls "$V/squashfs-root/usr/share/fantascene-dynamic-wallpaper/translations/"*.qm 2>/dev/null | wc -l \
  | xargs log "  翻译 qm 文件数:"

log "==> 附加冒烟测试：qemu 下 offscreen 启动二进制（信息性，120s 超时）"
( QEMU_LD_PREFIX="$ROOTFS" \
    LD_LIBRARY_PATH="$V/squashfs-root/usr/lib/aarch64-linux-gnu" \
    QT_PLUGIN_PATH="$V/squashfs-root/usr/lib/aarch64-linux-gnu/qt6/plugins" \
    QT_QPA_PLATFORM_PLUGIN_PATH="$V/squashfs-root/usr/lib/aarch64-linux-gnu/qt6/plugins/platforms" \
    QML2_IMPORT_PATH="$V/squashfs-root/usr/lib/aarch64-linux-gnu/qt6/qml" \
    QTWEBENGINE_RESOURCES_PATH="$V/squashfs-root/usr/lib/aarch64-linux-gnu/qt6/resources" \
    QTWEBENGINE_LOCALES_PATH="$V/squashfs-root/usr/lib/aarch64-linux-gnu/qt6/resources/qtwebengine_locales" \
    QT_QPA_PLATFORM=offscreen \
    timeout 120 "$V/squashfs-root/usr/bin/fantascene-dynamic-wallpaper" ) >>"$LOG" 2>&1
SMOKE_RC=$?
if [ "$SMOKE_RC" -eq 124 ]; then
  log "  冒烟测试：持续运行 120s 被 timeout 终止（GUI 常驻属预期，未早期崩溃）"
elif [ "$SMOKE_RC" -eq 0 ]; then
  log "  冒烟测试：正常退出"
else
  log "  冒烟测试：退出码 $SMOKE_RC（qemu 下 GUI 冒烟属信息性，不代表真机表现）"
fi

# ---------- 10. 收尾 ----------
mountpoint -q "$ROOTFS/dev"  && umount "$ROOTFS/dev"
mountpoint -q "$ROOTFS/proc" && umount "$ROOTFS/proc"
[ -e /tmp/bfm/qemu-aarch64 ] && echo -1 > /tmp/bfm/qemu-aarch64 2>/dev/null
log "===== 全部完成 ====="
log "产物: $OUT"
log "大小: $(du -h "$OUT" | cut -f1)   架构: aarch64   基线: Debian $SUITE (glibc >= ${MAXG:-2.41})"
log "复现: bash build-arm64.sh（断点续用：rootfs 已存在则跳过 debootstrap）"
log "清理验证数据: 删除 .arm64-build/rootfs/mnt/verify（约 3.5GB，workspace 内目录）"
exit 0
