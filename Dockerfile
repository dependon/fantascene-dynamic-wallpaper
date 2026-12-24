# ============================================================================
# Dockerfile — fantascene-dynamic-wallpaper arm64 (aarch64) AppImage 构建
#
# 本机无 dockerd 环境时的等价方案见 build-arm64.sh
# （qemu-user-static + binfmt_misc + debootstrap/chroot，产物一致）。
#
# 用法 A（BuildKit / buildx，推荐，自动处理 arm64 平台）：
#   docker run --rm --privileged multiarch/qemu-user-static --reset -p yes
#   docker buildx build --platform linux/arm64 \
#     --target export --output type=local,dest=./out .
#   # 产物：./out/fantascene-dynamic-wallpaper-<版本>-aarch64.AppImage
#
# 用法 B（传统 docker build，无 buildx）：
#   docker run --rm --privileged multiarch/qemu-user-static --reset -p yes
#   docker build -t fantascene-arm64 .          # 老版本 Docker 可换
#   docker create --name tmp fantascene-arm64   # FROM arm64v8/debian:trixie
#   docker cp tmp:/src/fantascene-dynamic-wallpaper-2.1.6-aarch64.AppImage .
#   docker rm tmp
#
# 基线：Debian 13 (trixie, glibc 2.41) / Qt 6.8.2
#   → 目标 arm64 机需 glibc >= 2.41（AppImage 无法打包 glibc，硬限制）
#   → 如需兼容更老目标，基础镜像换 arm64v8/debian:bookworm（glibc 2.36），
#     但 bookworm 的 Qt 6.4.2 < 6.5，需先取消 .pro 中 gui-private 注释
#
# 注意：宿主必须已通过 qemu-user-static 注册 binfmt_misc（文件头第一条命令），
# 否则容器内 aarch64 进程无法以用户态模拟执行（exec format error）。
# ============================================================================

# ---------- 构建阶段 ----------
# --platform=linux/arm64：本阶段所有进程以 aarch64 运行（宿主 qemu 用户态模拟）。
FROM --platform=linux/arm64 debian:trixie AS builder

ENV DEBIAN_FRONTEND=noninteractive

# 与 build-arm64.sh 的 PKGS 保持一致（含 libxcb-shape0-dev：settingwindow.cpp
# 的 #include <xcb/shape.h>；缺它会编译失败）
RUN apt-get update && apt-get install -y --no-install-recommends \
      build-essential pkg-config file binutils curl ca-certificates \
      xz-utils zstd squashfs-tools \
      qt6-base-dev qt6-declarative-dev qt6-multimedia-dev qt6-charts-dev \
      qt6-webengine-dev qt6-wayland qt6-qpa-plugins \
      qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools \
      libmpv-dev liblayershellqtinterface-dev qml6-module-org-kde-layershell \
      libxcb-ewmh-dev libxcb-shape0-dev libx11-dev libxext-dev libxrender-dev \
      libwayland-dev libgl1-mesa-dev libglib2.0-dev \
    && rm -rf /var/lib/apt/lists/*

# Debian 的 lrelease 位于 /usr/lib/qt6/bin，不在默认 PATH，补软链
# （qmake6 为 Debian 原生软链，无需处理）
RUN command -v lrelease >/dev/null 2>&1 \
      || ln -sf /usr/lib/qt6/bin/lrelease /usr/local/bin/lrelease

WORKDIR /src
COPY . .

# arm64 type2-runtime（国内网络经 ghfast.top / ghproxy.cn 代理，失败回退官方）
RUN for u in \
      "https://ghfast.top/https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-aarch64" \
      "https://ghproxy.cn/https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-aarch64" \
      "https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-aarch64"; do \
      curl -sSL --max-time 300 -o tools/runtime-aarch64 "$u" \
        && [ -s tools/runtime-aarch64 ] && break; sleep 2; \
    done \
    && [ -s tools/runtime-aarch64 ] \
    && head -c 4 tools/runtime-aarch64 | od -An -tx1 | grep -q "7f 45 4c 46" \
    && chmod +x tools/runtime-aarch64

# 编译 + 打包（qemu 模拟；JOBS 默认取容器可见核数）
RUN JOBS="${JOBS:-$(nproc)}" bash build-appimage.sh

# ---------- 导出阶段（仅提取 AppImage，不导出整棵文件系统）----------
FROM scratch AS export
COPY --from=builder /src/fantascene-dynamic-wallpaper-*-aarch64.AppImage /
