# 星火动态壁纸

### Linux 下支持 X11 与 Wayland 的动态壁纸管理器

[![biMxKK.gif](https://s4.ax1x.com/2022/02/24/biMxKK.gif)](https://imgtu.com/i/biMxKK)

在原生 Wayland 会话中，程序通过 LayerShellQt 为每个显示器创建独立的背景层窗口，支持显示器热插拔以及主、副屏分别设置壁纸（请参阅[Wayland.zh.md](./md/Wayland.zh.md)），需要合成器支持`zwlr_layer_shell_v1`。X11 会话继续使用原有桌面窗口实现。

### 官网:

[https://www.fantacy.online/](https://www.fantacy.online/)

## 其他语言介绍

[English](README.md) [中文项目介绍](README_zh.md)


## 更新日志

[English](md/UpdateLog.md)

[中文](md/UpdateLog_zh.md)

## 支持语言（当前使用的机器翻译）

#### 如果可能的话，您可以提交.ts文件的更新以帮助我们

English 
中文 
繁體中文(中国台湾)
繁體中文(中国香港) 
Español Polski 
日本語 
Deutsch 
한국어 
Italiano 
Français 
Русский 
Português 
Português (Brasil) 
Suomi 
Tiếng Việt
Türkçe
ภาษาไทย
Magyar
Svenska
Slovenčina
Română
Bahasa Melayu
Nederlands
Eesti keel
Български
Čeština
Dansk sprog
Ελληνική γλώσσα

## wiki

https://gitee.com/liuminghang/fantascene-dynamic-wallpaper/wikis/pages

## 最新版本下载，来自obs打包，覆盖debian10-testing ubuntu 18+ fedora openfuse等(Open Build Service),建议使用这里安装最新，appimage可能显示不全(通过调整视频比例解决问题)

[https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper](https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper)


AppImage:，在ubuntu16.04打包，兼容大部分版本，但是mpv版本为很旧版本，能够使用deb，尽量使用deb包

下载地址 https://sourceforge.net/projects/fantascene-dynamic-wallpaper/

### GitHub Releases 自动构建（滚动最新版）

开发构建会自动更新到 GitHub Release（标签 `latest`，每次 master 推送覆盖资产；正式版本仍使用 `v*` 标签）：

- 下载页：https://github.com/dependon/fantascene-dynamic-wallpaper/releases/tag/latest
- 资产：`fantascene-dynamic-wallpaper_amd64.deb`、`fantascene-dynamic-wallpaper_arm64.deb`、`fantascene-dynamic-wallpaper_x86_64.AppImage`、`fantascene-dynamic-wallpaper_aarch64.AppImage`、`SHA256SUMS`、`BUILD-INFO.txt`
- 兼容性：
  - `.deb`（amd64/arm64）：构建基线 Debian 13 (trixie) / Qt 6.8.2；适用于 Debian 13+、GXDE OS 25、Ubuntu 25.04+。Ubuntu 24.04 自带 Qt 6.4.2，不满足 `libqt6core6t64 >= 6.8.2`，不能安装该 deb，请改用 AppImage。
  - `.AppImage`（x86_64/aarch64）：自带 Qt 与运行库，不依赖系统 Qt；包内最高 GLIBC 符号为 2.39，需系统 glibc >= 2.39，适用于 Ubuntu 24.04+、Debian 13+、GXDE OS 25。

Windows:

下载地址 https://sourceforge.net/projects/fantascene-dynamic-wallpaper/


## qq群(及时反馈和分享bug需求等) 2023/08/29

群号:917552088
请申请的时候备注下加群的信息(比如:使用动态壁纸等，防止有小广告选手混入其中)

## 许可
```
版权所有 (C) 2020-2024 LIUMINGHANG <liuminghang0821@gmail.com>
```

这个项目在GPLv3下发布：

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://raw.github.com/dependon/fantascene-dynamic-wallpaper/master/LICENSE)


## 关于 ubuntu 可能会显示双图标的问题

解决:需要在更多设置中关闭桌面显示即可

造成双图标的原因，本质上我们软件是采用设置桌面的形式(即最底层，在部分操作系统是图标和壁纸揉在一块的，也就是图标和壁纸是单窗体，并且无法分割，但是部分ubuntu的桌面，我不清楚是mate的环境还是unity的环境，设计与windows类似，壁纸和图标分离。也就是我们软件作为了壁纸，而图标层依然在我们的上一层，而我们软件实现了简单的桌面的功能(这也是有些人认为没有实现像windows一样的动态壁纸的原因，被骂的原因之一)，我们在更多设置点是否显示桌面点击否即可)

## 原理

将mpv窗口和webview管理的窗口设置为桌面属性

即壁纸和图标是分离的，即不需要我们软件提供的桌面，如果是揉在一起的一个整体，则需要，否则无法实现(所以如果是原生桌面的这样，除非官方提供接口，否则无法实现)

## 维基

请查找项目wiki。


### fedora and centos stream

Please see: [https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper](https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper)

### archlinux and manjaro

yay -S fantascene-dynamic-wallpaper-git

或者

yay -S fantascene-dynamic-wallpaper

### windows 简易demo

Please see: [https://github.com/dependon/mpv-dynamic-wallpaper](https://github.com/dependon/mpv-dynamic-wallpaper)

## 构建依赖

```
Qt 6（原生 Wayland/LayerShell 构建）
LayerShellQt
mpv >=29.0
```

Qt 5 仍可用于 X11 构建；原生 Wayland 多屏支持需要 Qt 6、Qt Wayland 和 LayerShellQt。

### debian/Deepin/Other

```
git clone https://gitee.com/liuminghang/fantascene-dynamic-wallpaper

cd fantascene-dynamic-wallpaper

sh qt6-build.sh

```

## 打包为deb

debian and ubuntu and deepin

```
git clone https://gitee.com/liuminghang/fantascene-dynamic-wallpaper

cd fantascene-dynamic-wallpaper

sh start_deb.sh

```

## 感谢

感谢[shenmo](https://gitee.com/spark-store-project)的大力支持。[欢迎体验星火商店，专为linux应用分发打造的社区商店](https://www.spark-app.store)

感谢[M0rtzz](https://github.com/M0rtzz)的提供pkg转化mp4教程。

感谢[Akiba illusion](https://github.com/AkibaIllusionLinux)的大力支持。

感谢[taotieren](https://github.com/taotieren)对arch的帮助

感谢[gesangtome](https://github.com/gesangtome)修复了一些项目的问题。

感谢[raspin0](https://github.com/raspin0)提供的波兰语翻译。

感谢[Alvaro samudio](https://github.com/alvarosamudio)提供的西班牙语翻译。

感谢[lisuke](https://github.com/lisuke) 修改bug

感谢 [gfdgd_xi](https://github.com/gfdgd-xi) 对龙芯编译的支持,欢迎体验[GXDE OS](https://www.gxde.top/)

感谢 [SoHugePenguin](https://github.com/SoHugePenguin) 增加暗黑风格qss和优化程序体验

## 贡献
```
贡献总是被欢迎的。如有必要，请创建新的合并请求或者问题。
```
## 最简单的例子,可以在较低版本的mpv和qt编译,且代码结构简单(适合嵌入式设备)

[https://github.com/dependon/simple-wallpaper](https://github.com/dependon/simple-wallpaper)

## 一种可能的`scene.pkg`解包为`.mp4`方案

[方案步骤](md/pkg2mp4.md)

## 截图

#### manjaro xfce4
<img src="https://s4.ax1x.com/2022/02/24/biMa9I.gif" alt="show" />

#### manjaro kde
<img src="https://s4.ax1x.com/2022/02/24/biMN4A.gif" alt="show" />

#### cutefish
<img src="https://s4.ax1x.com/2022/02/24/biKHpt.gif" alt="show" />

#### ubuntu
<img src="https://s4.ax1x.com/2022/02/24/biuJKO.gif" alt="show" />

---

## 服务端通信协议：TCP / HTTP 切换

在线壁纸列表的元数据查询默认已从原 TCP 自定义协议切换为 **HTTP/JSON**，以便 IPv4 机器通过标准 Web 端口（nginx 反代 443）访问，不再依赖公网 IPv6 直连。

### 构建开关

在 `src/fantascene-dynamic-wallpaper.pro` 中：

```pro
DEFINES += FANTASCENE_USE_HTTP   # 默认启用 HTTP
```

- **启用 HTTP（默认）**：`onlineclient` 使用 `src/download/httpclient.cpp`，把原来的管道命令翻译成 HTTP 请求。
- **回退 TCP**：注释掉上面这一行即可切回 `src/download/tcpclient.cpp`（原 `server.fantacy.online:26667` 行为）。

两种模式对上层调用完全透明——`sendData()` 仍接收同样的管道命令字符串，数据仍通过 `sigShowData` / `sigSearchTotalCount` 信号回传，UI 代码无需改动。

### HTTP 入口配置

默认请求 `http://server.fantacy.online:26669`。可通过环境变量覆盖（例如走 HTTPS 反代后）：

```bash
export FANTASCENE_HTTP_BASE=https://你的域名
```

### 为什么改 HTTP

原 TCP 协议用 `|` 分隔字段、`TTTSTART/TTTOVER` 分包，而部分视频的 `downloadPath` 字段本身包含 `|`，会导致客户端解析错位。JSON 天然免疫该问题，同时标准 HTTP 走 80/443 不会被严格网络环境拦截。视频文件下载通道（26668 / nginx）不受影响，仍走原路径。

### 上传投稿功能（仅 HTTP 模式）

在「在线壁纸」界面右上角新增「上传」按钮，点击打开投稿对话框，支持两种模式：

- **上传视频文件**：选本地视频，服务端算 md5、自动生成宽高和预览图，视频本体传到服务器暂存。
- **提交视频链接**：视频已在 CDN/别处，只登记直链 URL。

填写标题/描述/分类/作者后点「提交审核」。内容进入服务端待审核队列，**不会立即上架**，需管理员在审核后台通过后才会出现在壁纸列表。

实现文件：`src/download/uploadclient.h/.cpp`（对接 `/api/upload`，multipart 文件 + JSON URL）、`src/download/uploaddialog.h/.cpp`（对话框 UI，代码构建不依赖 .ui）。入口按钮在 `onlineclient.cpp` 构造函数中动态添加，用 `FANTASCENE_USE_HTTP` 宏保护——TCP 模式的旧服务端没有上传接口，故不显示。

上传地址固定为 `server.fantacy.online:26669`（与元数据 HTTP 服务同端口）。投稿无鉴权；审核在服务端网页后台 `/admin` 完成（需密码）。

## 测试与提交规范

- 新增功能必须补充对应的单元测试用例，修复缺陷需补充回归测试。
- 每次提交代码前必须运行完整测试套件并全部通过：

```bash
./tests/run_tests.sh
```

- 仓库内置 `.githooks/pre-commit`，启用方式：

```bash
git config core.hooksPath .githooks
```

启用后每次 `git commit` 会自动运行测试，有任何失败会阻止提交。详见 [CONTRIBUTING.md](./CONTRIBUTING.md)。
