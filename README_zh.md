# 星火动态壁纸

**Linux 下支持 X11 与 Wayland 的动态壁纸管理器** —— 视频、网页与图片壁纸，多屏管理、桌面小组件、播放策略、画面增强与在线壁纸库，轻量且开箱即用。

- 官网：[https://www.fantacy.online/](https://www.fantacy.online/)
- 下载最新构建：[GitHub Releases `latest`](https://github.com/dependon/fantascene-dynamic-wallpaper/releases/tag/latest)
- 其他语言：[English](README.md) · [中文项目介绍](README_zh.md)
- 更新日志：[English](md/UpdateLog.md) · [中文日志](md/UpdateLog_zh.md)

## 功能特性

### 壁纸与画面渲染

- 支持 **视频壁纸**（mpv ≥ 29）、**网页壁纸**（Qt WebEngine）以及普通 **图片壁纸**。
- **原生 Wayland**：通过 LayerShellQt 为每个显示器创建独立的背景层窗口，支持显示器热插拔，以及主、副屏分别设置壁纸（请参阅 [Wayland.zh.md](./md/Wayland.zh.md)），需要合成器支持 `zwlr_layer_shell_v1`；X11 会话继续使用原有桌面窗口实现。
- **多屏模式**：复制（镜像）、跨屏拼接、每屏独立（按 EDID / 连接器 / 相对位置稳定绑定，热插拔与换接口后自动重绑）、手动区域；支持 3 块及以上屏幕、负坐标排列、视频解码并发预算，并提供 D-Bus `setScreenFile` / `listScreens` 接口。
- **图片轮播（素材库）**：选择图片文件夹后按设定间隔、顺序与过渡方式自动换图，支持 JPG / PNG / GIF / WebP / APNG / BMP / SVG；关闭后恢复当前壁纸。
- **画面效果与填充**：亮度、对比度、饱和度、伽马、锐化、模糊、暗化，以及铺满 / 适应 / 拉伸 / 平铺等填充方式；修改后立即生效，提供实时预览与一键恢复默认。
- **单壁纸控制**：音量、透明度、自定义窗口尺寸与画面比例，以及托盘一键截图。

### 播放策略与省电

- **全屏自动暂停**：指定应用全屏时（腾讯会议、Zoom、飞书、Teams、OBS、Steam）暂停动态壁纸，退出全屏后自动恢复播放。
- **电池供电省电**：使用电池时把帧率降到 30 fps（推荐）或 15 fps，接通电源立即恢复。
- **低电量暂停**：电量低于设定阈值时停止播放。
- **锁屏与休眠**：锁屏或休眠时暂停并暂停计时，回来后继续播放；若超时内无法恢复，则自动显示静态首帧。

### 桌面小组件

在「其他显示控件」中可开启叠加在桌面上的小组件：

| 控件 | 显示内容 |
|---|---|
| 时间 | 实时时间，支持格式、字体、字号、颜色与透明度 |
| CPU | 实时 CPU 占用 |
| 内存 | 实时内存占用 |
| 网速 | 上 / 下行速率，自动切换 KB/s、MB/s，上下行可分别配色 |
| 音频可视化 | 随系统音频输出变化的动态音浪 |

**音频可视化**

- 4 种样式：频谱柱、镜像柱、律动波浪、环形律动。
- 5 种配色：霓虹渐变、彩虹、冰蓝、暖橙、自定义。
- 16～96 频段可调，支持灵敏度与平滑档位。
- 柱宽 / 线宽根据频段数与控件尺寸自适应（环形样式推荐使用方形尺寸）。
- 仅采集系统音频输出（`parec` / `pw-cat` 回环监听），不采集麦克风、不落盘。
- 静音或未检测到音频服务时回落为细线，空闲时停止刷新计时器：活动 30 fps、静音降帧、静止时近乎零占用。

**桌面布局编辑器**

- 按屏幕调整全部桌面控件的位置，画布支持网格吸附与拖到边缘自动吸边。
- 九宫格锚点、安全区参考线、撤销 / 重做、恢复默认；方向键微调（1 px，Shift 10 px），Esc 取消、Enter 完成。

**组件级卡片背景**

- 每个控件都有独立的卡片背景开关与背景色，默认全部关闭。
- 开关关闭或颜色完全透明时不绘制卡片；浅色背景会自动切换为深色文字。

### 壁纸库、下载与投稿

- **在线壁纸库**：支持搜索，元数据默认走 **HTTP/JSON**（默认 `http://server.fantacy.online:26669`，可用环境变量 `FANTASCENE_HTTP_BASE` 覆盖；旧的 TCP 协议保留为编译开关）。
- **下载管理**：排队下载与进度显示、取消、45 秒无数据判定停滞、15 分钟超时，支持内置或外部下载工具，并提供第三方下载渠道列表。
- **上传投稿**：在在线壁纸页面可选择本地视频（MP4 / MKV / MOV，最大 300 MB，超过 32 MB 自动分片）或填写视频直链，补全标题、描述、分类、作者后提交审核；审核通过后才会出现在壁纸列表。
- **壁纸历史与播放列表**、**星火仓库（Spark Hub）** 入口，以及托盘菜单快速截图。

### 设置、备份与多语言

- 单窗口设置，各页面内嵌：壁纸（本地、历史、在线、下载）、其他显示控件、Wallpaper Engine 插件、高级设置与帮助。
- **更多设置**：暗黑 / 白色主题、语言、桌面显示（显示桌面图标、窗口层级、桌面透明度、事件穿透、壁纸透明度）、视频帧率 / 解码器 / VO、各屏默认壁纸路径、当前工作区 / 当前桌面模式、恢复普通壁纸、开机自启动。
- **配置备份与恢复**：可把全部设置导出为可读的 `.fanta.json`（导出后立刻回读校验），导入前提供预览与差异对比，支持合并（仅白名单键）或替换，导入前自动备份并可一键撤销。
- **29 种界面语言**（见下方列表），翻译文件完整并由 CI 校验。

### 测试与 CI

- Qt Test 单元测试（离屏运行，`tests/run_tests.sh`）与翻译完整性检查（`tests/check_translations.py`），仓库自带 pre-commit 钩子。
- GitHub Actions 在 Debian 13 (trixie) 容器内完成测试与构建，产出 **amd64 / arm64 `.deb`** 与 **x86_64 / aarch64 `.AppImage`**；每次 push `master` 自动刷新滚动 `latest` Release，推送 `v*` 标签发布正式版本。

## 下载与安装

### GitHub Releases（滚动最新构建）

开发构建会在每次 push `master` 后自动更新到 GitHub Release（标签 `latest`），作为正式 Release 展示；正式版本仍使用 `v*` 标签。

- 下载页：https://github.com/dependon/fantascene-dynamic-wallpaper/releases/tag/latest
- 资产：
  - `fantascene-dynamic-wallpaper_amd64.deb`（Debian 包，x86_64）
  - `fantascene-dynamic-wallpaper_arm64.deb`（Debian 包，ARM64）
  - `fantascene-dynamic-wallpaper_x86_64.AppImage`（便携 AppImage，x86_64）
  - `fantascene-dynamic-wallpaper_aarch64.AppImage`（便携 AppImage，ARM64）
  - `SHA256SUMS`、`BUILD-INFO.txt`（版本、提交、构建时间、运行链接与兼容性信息）

| 格式 | 兼容性 |
|---|---|
| `.deb`（amd64 / arm64） | 构建基线 Debian 13 (trixie) / Qt 6.8.2；适用于 Debian 13+、GXDE OS 25、Ubuntu 25.04+。**Ubuntu 24.04 不可用**（自带 Qt 6.4.2，不满足 `libqt6core6t64 >= 6.8.2`），请改用 AppImage。 |
| `.AppImage`（x86_64 / aarch64） | 自带 Qt 与运行库，不依赖系统 Qt；包内最高 GLIBC 符号为 2.39，需系统 glibc ≥ 2.39，适用于 Ubuntu 24.04+、Debian 13+、GXDE OS 25。 |

```bash
# 安装 deb
sudo apt install ./fantascene-dynamic-wallpaper_amd64.deb

# 运行 AppImage
chmod +x fantascene-dynamic-wallpaper_x86_64.AppImage
./fantascene-dynamic-wallpaper_x86_64.AppImage

# 校验文件
sha256sum -c SHA256SUMS
```

Release 标题、说明与元数据均为英文，方便不同国家的用户阅读。

### Open Build Service 与各发行版安装包

Debian testing、Ubuntu 18+、Fedora、openSUSE 等发行版的软件包由 OBS 提供（推荐优先使用发行版原生包）：

[https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper](https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper)

- **Arch Linux / Manjaro**：`yay -S fantascene-dynamic-wallpaper-git` 或 `yay -S fantascene-dynamic-wallpaper`
- **Fedora / openSUSE / CentOS Stream**：使用上面的 OBS 软件包

### 旧版构建

- 旧版 AppImage（1.9.8，在 Ubuntu 16.04 打包，mpv 版本较旧，切换网页壁纸时崩溃概率较高）：https://sourceforge.net/projects/fantascene-dynamic-wallpaper/files/1.9.8/ —— 能用 deb 或当前 GitHub Releases 构建时优先使用新包。
- Windows 简易 demo：https://sourceforge.net/projects/fantascene-dynamic-wallpaper/files/1.9.1/

## 运行依赖

- 原生 Wayland / LayerShell 构建需要 Qt 6；X11 构建仍可使用 Qt 5。
- 原生 Wayland 多屏支持需要 LayerShellQt 与 Qt Wayland。
- mpv ≥ 29.0。
- 音频可视化需要安装 `pulseaudio-utils`（`parec`）或 `pipewire-bin`（`pw-cat`），deb 已把两者写入 `Recommends`。

## 从源码构建

### debian / Deepin / 其他

```bash
git clone https://gitee.com/liuminghang/fantascene-dynamic-wallpaper
cd fantascene-dynamic-wallpaper
sh qt6-build.sh
```

### 打包为 deb

```bash
git clone https://gitee.com/liuminghang/fantascene-dynamic-wallpaper
cd fantascene-dynamic-wallpaper
sh start_deb.sh
```

### 单测与提交钩子

```bash
./tests/run_tests.sh
python3 tests/check_translations.py

# 启用 pre-commit 自动执行全量单测
git config core.hooksPath .githooks
```

新增功能必须补充对应单元测试，修复缺陷需补充回归测试；详见 [CONTRIBUTING.md](./CONTRIBUTING.md) 与 [doc/构建测试与发布流程.md](./doc/构建测试与发布流程.md)。

## 支持语言

共 29 种界面语言，当前为机器翻译并保持同步（每个 `.ts` 文件均为 589 条）：

English、中文、繁體中文（中国台湾）、繁體中文（中国香港）、Español、Polski、日本語、Deutsch、한국어、Italiano、Français、Русский、Português、Português (Brasil)、Suomi、Tiếng Việt、Türkçe、ภาษาไทย、Magyar、Svenska、Slovenčina、Română、Bahasa Melayu、Nederlands、Eesti keel、Български、Čeština、Dansk sprog、Ελληνική γλώσσα。

如果可能的话，欢迎提交 `.ts` 文件的更新以帮助我们改进翻译。

## Wiki

https://gitee.com/liuminghang/fantascene-dynamic-wallpaper/wikis/pages

## 关于 Ubuntu 可能显示双图标的问题

解决：在**更多设置**中关闭桌面显示即可。

造成双图标的原因是软件采用设置桌面的形式（即最底层）：多数系统里图标与壁纸是分离的，本软件只作为壁纸；而部分 Ubuntu 桌面（MATE / Unity 风格）图标与壁纸是同一个窗体无法分割，软件模拟的简单桌面会被图标层盖在上面。在**更多设置**里关闭桌面显示，原生图标层即可正常显示。

## 原理

将 mpv 窗口和 WebView 管理的窗口设置为桌面属性（最底层）。壁纸和图标分离时不需要软件自己提供桌面；如果两者揉在一个整体里，就需要桌面层，否则无法实现（所以原生桌面除非官方提供接口，否则无法完全替代）。

## 起源

灵感来自 deepin 桌面的 `dde-desktop`。修改其源码后可以通过 D-Bus 让壁纸透明，这就是第一版动态壁纸。后来因为每次改动都要重新编译 `dde-desktop` 过于痛苦，于是自己写了一套通用的桌面实现。

## 感谢

感谢 [shenmo](https://gitee.com/spark-store-project) 的大力支持。[欢迎体验星火商店，专为 Linux 应用分发打造的社区商店](https://www.spark-app.store)

感谢 [taotieren](https://github.com/taotieren) 对 Arch 的帮助。

感谢 [gesangtome](https://github.com/gesangtome) 修复了一些项目的问题。

感谢 [Akiba illusion](https://github.com/AkibaIllusionLinux) 的大力支持。

感谢 [raspin0](https://github.com/raspin0) 提供的波兰语翻译。

感谢 [Alvaro samudio](https://github.com/alvarosamudio) 提供的西班牙语翻译。

感谢 [M0rtzz](https://github.com/M0rtzz) 提供的 `pkg2mp4.md` 教程。

感谢 [lisuke](https://github.com/lisuke) 修改 bug。

感谢 [gfdgd_xi](https://github.com/gfdgd-xi) 对龙芯编译的支持，欢迎体验 [GXDE OS](https://www.gxde.top/)。

感谢 [SoHugePenguin](https://github.com/SoHugePenguin) 增加暗黑风格 QSS 并优化程序体验。

## 贡献

贡献总是被欢迎的。如有必要，请创建新的合并请求或者问题；提交前请运行完整测试套件。

## 最简单的例子

可以在较低版本的 mpv 和 Qt 下编译，代码结构简单（适合嵌入式设备）：https://github.com/dependon/simple-wallpaper

## 一种可能的 `scene.pkg` 解包为 `.mp4` 方案

[方案步骤](md/pkg2mp4.md)

## QQ 群

群号：917552088（及时反馈与分享 bug、需求等，申请时请备注来意，避免广告号混入）

## 许可

```
版权所有 (C) 2020-2024 LIUMINGHANG <liuminghang0821@gmail.com>
```

这个项目在 GPLv3 下发布：

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://raw.github.com/dependon/fantascene-dynamic-wallpaper/master/LICENSE)

## 截图

#### Manjaro Xfce4
<img src="https://s4.ax1x.com/2022/02/24/biMa9I.gif" alt="show" />

#### Manjaro KDE
<img src="https://s4.ax1x.com/2022/02/24/biMN4A.gif" alt="show" />

#### Cutefish
<img src="https://s4.ax1x.com/2022/02/24/biKHpt.gif" alt="show" />

#### Ubuntu
<img src="https://s4.ax1x.com/2022/02/24/biuJKO.gif" alt="show" />

[![biMxKK.gif](https://s4.ax1x.com/2022/02/24/biMxKK.gif)](https://imgtu.com/i/biMxKK)

---

## 服务端通信协议：TCP / HTTP 切换

在线壁纸列表的元数据查询默认使用 **HTTP/JSON**，以便 IPv4 机器通过标准 Web 端口（nginx 反代 443）访问，不再依赖公网 IPv6 直连。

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

在「在线壁纸」界面可点击「上传壁纸」投稿，支持两种模式：

- **上传视频文件**：选本地视频，服务端算 md5、自动生成宽高和预览图，视频本体传到服务器暂存。
- **提交视频链接**：视频已在 CDN/别处，只登记直链 URL。

填写标题 / 描述 / 分类 / 作者后点「提交审核」，内容进入服务端待审核队列，**不会立即上架**，需管理员在审核后台通过后才会出现在壁纸列表。

实现文件：`src/download/uploadclient.h/.cpp`（对接 `/api/upload`，multipart 文件 + JSON URL）、`src/download/uploaddialog.h/.cpp`（投稿界面）。入口按钮用 `FANTASCENE_USE_HTTP` 宏保护——TCP 模式的旧服务端没有上传接口，故不显示。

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
