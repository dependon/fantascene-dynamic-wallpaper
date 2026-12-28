# Debian / Ubuntu OBS 打包说明（fantascene-debian.testing）

OBS 包地址：https://build.opensuse.org/package/show/home:liuminghang/fantascene-debian.testing

面向 Debian 与 Ubuntu 高版本系统，当前启用 7 个仓库：`Debian_13`、`Debian_Testing`、
`Debian_Unstable`、`Raspbian_13`、`xUbuntu_24.10`、`xUbuntu_25.04`、`xUbuntu_26.04`。
2026-12-28 实测 **7 个仓库 × x86_64(amd64) / aarch64(arm64) 共 14 个构建全部 succeeded 并 published**，
产物为 `fantascene-dynamic-wallpaper_2.1.8-1_{amd64,arm64}.deb`。

发布路径：`https://download.opensuse.org/repositories/home:/liuminghang/<仓库>/` 下的 `amd64/`、
`arm64/`（注意 Debian 系是 `amd64`/`arm64` 目录，不是 `x86_64`/`aarch64`）。

## 一、源码包组成与生成

OBS 的 Debian 配方需要一个 `.dsc` 以及它引用的 `orig.tar.gz`、`debian.tar.gz`（本包当前 3 个文件）：

| 文件 | 说明 |
|---|---|
| `fantascene-dynamic-wallpaper_2.1.8.orig.tar.gz` | `git archive --format=tar.gz --prefix=fantascene-dynamic-wallpaper-2.1.8/ 2.1.8 -- . ':(exclude)debian'`，顶层目录必须带版本号，且不含 `debian/` |
| `fantascene-dynamic-wallpaper_2.1.8-1.debian.tar.gz` | 打包工作树的 `debian/` 目录（顶层即 `debian/...`） |
| `fantascene-dynamic-wallpaper_2.1.8-1.dsc` | `Version: 2.1.8-1`，`Files`/`Checksums-Sha1`/`Checksums-Sha256` 填上面两个包的 md5/sha1/sha256 与字节数 |

要点：

1. **dsc 文件名必须带 Debian 修订号**（`..._2.1.8-1.dsc`），且 `Version:` 与 `debian/changelog` 顶部一致。
   OBS 用 dsc 文件名推导 lintian 检查的 `.changes` 路径；旧包只有 `..._2.1.2.dsc`（内容 Version 2.1.5）导致
   解包 2.1.5 却按 2.1.2 找 `.changes`，Ubuntu 构建必然失败。
2. **上游 tar 与 debian tar 必须是 LF**。Windows 工作树的 `debian/source/format` 曾被检出成
   `3.0 (quilt)\r\n`，dpkg-source 报 `source package format '3.0 (quilt)\r\n' is invalid`。
   打包前确保 `debian/` 为 LF，并重新计算 dsc 校验和。
3. 上传新版本后删除旧 `.dsc` 与旧 tarball，避免 OBS 继续选旧 dsc；本次已清理到仅剩 2.1.8 的 3 个文件。
4. 普通源码改动无需重发 orig：本包 `debian/` 的改动只进 `debian.tar.gz`，改完重算 dsc 中 debian 包的校验和即可。

生成参考（Git Bash）：

```bash
cd _local_repo
git archive --format=tar.gz --prefix=fantascene-dynamic-wallpaper-2.1.8/ 2.1.8 -- . ':(exclude)debian' \
  > ../_obs_deb_upload/fantascene-dynamic-wallpaper_2.1.8.orig.tar.gz
tar -czf ../_obs_deb_upload/fantascene-dynamic-wallpaper_2.1.8-1.debian.tar.gz debian
cd ../_obs_deb_upload
md5sum *.tar.gz; sha1sum *.tar.gz; sha256sum *.tar.gz; stat -c '%s %n' *.tar.gz
# 更新 fantascene-dynamic-wallpaper_2.1.8-1.dsc 的 Files/Checksums-Sha1/Checksums-Sha256
```

上传（全部加 `--ssl-no-revoke`）：

```bash
for f in fantascene-dynamic-wallpaper_2.1.8-1.dsc \
         fantascene-dynamic-wallpaper_2.1.8.orig.tar.gz \
         fantascene-dynamic-wallpaper_2.1.8-1.debian.tar.gz; do
  curl -sS --ssl-no-revoke -u "liuminghang:密码" -X PUT --data-binary "@$f" \
    -H "Content-Type: application/octet-stream" \
    "https://api.opensuse.org/source/home:liuminghang/fantascene-debian.testing/$f?comment=Update%20to%202.1.8"
done
```

## 二、OBS 依赖求解的适配

OBS 用 **dsc 的 `Build-Depends`** 安装构建依赖（不是只用 `debian/control`），且 Debian 仓库里存在
多个「提供同一能力」的包时会报 `have choice for ...`。因此 dsc 里比 `debian/control` 多一组显式
选择（`debian/control` 只保留真正需要的 `libcurl4-openssl-dev`）：

| 歧义点 | 处理 |
|---|---|
| `libcurl4-dev \| libcurl4-gnutls-dev`（libmpv-dev） | dsc/control 显式 `Build-Depends: libcurl4-openssl-dev` |
| `libselinux-dev`（libglib2.0-dev） | `Prefer: libselinux-dev` 写入项目 `_config`；**不要**在 dsc 里固定 `libselinux1-dev`，Debian_Unstable 的 `libselinux1-dev 3.9-2` 与仓库里的 `libselinux1 3.12-1` 冲突导致 unresolvable |
| `libjpeg-dev`、`libsdl2-dev`、`libjack-dev`、`qmake6-bin`、`pkg-kde-tools` 等 | 沿用旧 dsc 的显式 pin（在 dsc 中保留，`debian/control` 无需全列） |
| `libavcodecXX` vs `libavcodec-extraXX`、`libavformatXX`、`libavfilterXX`（libmpv-dev / qt6-multimedia 触发） | 不在 dsc 固定 `ffmpeg` / `libav*-extra`，改为项目 `_config` 的 `Prefer: libavcodec61 libavformat61 libavfilter10 libavcodec62 libavformat62 libavfilter11 libavcodec63 libavformat63 libavfilter12`（选非 extra 库）。原因：Ubuntu 24.10 已 EOL，其 OBS 上游镜像失效，`ffmpeg`、`libavcodec-extra` 等未缓存包会永久 `blocked (downloading N dod packages)`；选非 extra 且不依赖 ffmpeg 命令行后 dod 归零 |

项目 `_config` 当前追加的两行（属于 home:liuminghang 全局配置，改动前确认不会影响其他包）：

```
Prefer: libselinux-dev
Prefer: libavcodec61 libavformat61 libavfilter10 libavcodec62 libavformat62 libavfilter11 libavcodec63 libavformat63 libavfilter12
```

## 三、Ubuntu lintian 与 changelog

OBS 的 Ubuntu 构建环境自带 lintian 并在打包后执行 `lintian -i *.changes`，默认把 `E:` 视为失败。
旧 changelog 顶部是 `unstable`，Ubuntu 的 lintian 报
`E: ... changes: bad-distribution-in-changes-file unstable`，导致 Ubuntu 25.04/26.04 在编译成功后仍失败。
当前 `debian/changelog` 顶部改为 `UNRELEASED`（`fantascene-dynamic-wallpaper (2.1.8-1) UNRELEASED; urgency=medium`），
Debian 与 Ubuntu 两边均通过。

另外 lintian 仍会打印历史 changelog 语法警告（`syntax-error-in-debian-changelog`，W 级，不失败）与
`pkg-config => pkgconf` 等警告；不影响构建。

## 四、重建与验证

```bash
# 逐仓库重建（也可用 package 级重建，但会重建全部仓库）
for r in Debian_13 Debian_Testing Debian_Unstable Raspbian_13 xUbuntu_24.10 xUbuntu_25.04 xUbuntu_26.04; do
  curl -sS --ssl-no-revoke -u "liuminghang:密码" -X POST -d "" \
    "https://api.opensuse.org/build/home:liuminghang?cmd=rebuild&package=fantascene-debian.testing&repository=$r"
done

# 查状态
curl -sS --ssl-no-revoke -u "liuminghang:密码" \
  "https://api.opensuse.org/build/home:liuminghang/_result?package=fantascene-debian.testing"

# 核对发布产物（Debian 系目录是 amd64 / arm64）
curl -sS --ssl-no-revoke -u "liuminghang:密码" \
  "https://api.opensuse.org/published/home:liuminghang/Debian_13/amd64/" | grep -o 'fantascene[^"<]*\.deb'
```

OBS 偶尔会返回 `503 This website is under heavy load (queue full)`，PUT/POST 失败时重试即可。

## 附：旧发行版的 Qt5 包（fantascene-debian.10）

Debian 10/11、Ubuntu 20.04/22.04、Raspbian 10/11 没有可用的 Qt6，改用同一份源码的 **Qt5 / 无 Wayland**
构建，单独放在 OBS 包 `home:liuminghang/fantascene-debian.10`：打包目录 `debian-qt5/`，生成/上传/验证
流程见 **`debian-qt5/README.md`**。2.1.8 源码已同时支持 Qt6 与 Qt5（最低 Qt 5.11）编译。

## 五、2.1.8-1 验证结果（2026-12-28）

| 仓库 | x86_64 / amd64 | aarch64 / arm64 |
|---|---|---|
| Debian_13 | ✅ published | ✅ published |
| Debian_Testing | ✅ published | ✅ published |
| Debian_Unstable | ✅ published | ✅ published |
| Raspbian_13 | ✅ published | ✅ published |
| xUbuntu_24.10 | ✅ published | ✅ published |
| xUbuntu_25.04 | ✅ published | ✅ published |
| xUbuntu_26.04 | ✅ published | ✅ published |

其他架构（riscv64、loongarch64、aarch64_ilp32、armv7l 等）未要求，仍为 OBS 仓库/基础设施原因 broken 或 unknown。
