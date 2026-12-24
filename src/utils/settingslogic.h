#ifndef SETTINGSLOGIC_H
#define SETTINGSLOGIC_H

#include <QByteArray>
#include <QRect>
#include <QString>
#include <QStringList>

/**
 * 主设置页设置读写与归一化纯逻辑。
 *
 * 从 settingWindow 抽出，供主界面与单元测试共用，保证「读配置 → 归一化 → 写配置」
 * 与 UI 交互规则在测试里覆盖的是真实生产代码，而不是测试副本。
 */
namespace SettingsLogic {

struct CoreSettings {
    QString currentPath;
    QString currentPath2;
    bool isPath2 = false;
    int screenNumber = 0;
    int autoStart = 0;
    int widthPY = 0;
    int heightPY = 0;
    int width = 1;
    int height = 1;
    QString mode;
    int voiceVolume = 0;
    double videoAspect = 0.0;
    QString videoAspectStr;
    int videoAutoMode = 0;
    int fps = 0;
    QString hwdec = "auto-safe";
    QString vo;
    QString wallpaperEnginePath;
    bool isPlayList = false;
    int playlistTimer = 0;
    bool isShowDesktopIcon = true;
    bool isTop = true;
    bool isEventPenetration = false;
    QString fontColor = "default";
    QString language;
    QString theme;
    QString defaultPath1;
    QString defaultPath2;
    double desktopTransparency = 0.99;
    double wallpaperTransparency = 0.99;
    int iconSize = 0;
    int sortFilter = 0;
};

/** 从 IniManager 读取全部核心设置，含 contains 守卫与 hwdec 归一化 */
CoreSettings readCoreSettings();
/** 将核心设置写回 IniManager（含 IconSize/SortFilter 保留规则） */
void writeCoreSettings(const CoreSettings &s);

/** 读取并删除旧版连续键（Movie/localPath1..N、Movie/playlistPath1..N） */
QStringList takeLegacyIniPaths(const QString &keyPrefix);

/** 硬件解码参数归一化：空/gpu/gpu-next 统一为 auto-safe */
QString normalizeHwdec(const QString &raw);
/** 手动分屏矩形：宽高至少为 1 */
QRect normalizeManualRect(int x, int y, int w, int h);
/** 透明度滑杆百分比(1~100) -> 0.01~1.00 的 opacity */
double opacityFromPercent(int percent);
/** opacity -> 滑杆百分比(1~100) */
int percentFromOpacity(double opacity);
/** 去掉用户粘贴的 file:// 前缀并 trim */
QString cleanWallpaperPath(const QString &raw);
/** 是否为 http/https 网络壁纸地址 */
bool isWallpaperUrl(const QString &path);
/** 按 Download/CompatMirror 配置（或中文环境默认）把下载域名替换为兼容镜像 */
QString applyCompatMirror(const QString &url, bool chineseLocale);

struct SourceInfo {
    QString name;
    QString meta;
};
/** 生成壁纸来源名称与大小/URL 元信息 */
SourceInfo describeSource(const QString &rawPath, bool exists, qint64 sizeBytes,
                          const QString &emptyText = QString());

/** 视频比例下拉项 -> mpv video-aspect 数值；custom 返回输入框的值 */
double videoAspectFromOption(const QString &option, const QString &customEdit, bool *isCustom = nullptr);

/** 多屏模式兼容解析：优先 itemData，回退旧版可能保存的翻译文本 */
int resolveModeIndex(const QString &savedMode, const QStringList &itemData, const QStringList &itemTexts);

/** XDG autostart 条目是否被系统工具禁用（Hidden=true / X-GNOME-Autostart-enabled=false） */
bool autoStartEntryDisabled(const QByteArray &content);
/** 是否需要把过期副本刷新为安装版本（禁用条目不刷新、内容一致不刷新） */
bool shouldSyncAutoStartEntry(const QByteArray &current, const QByteArray &installed);

} // namespace SettingsLogic

#endif // SETTINGSLOGIC_H
