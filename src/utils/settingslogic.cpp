#include "settingslogic.h"
#include "ini/inimanager.h"

#include <QFileInfo>
#include <cmath>

namespace SettingsLogic {

CoreSettings readCoreSettings()
{
    IniManager *ini = IniManager::instance();
    CoreSettings s;
    s.currentPath       = ini->value("WallPaper/CurrentPath").toString();
    s.isPath2           = ini->value("WallPaper/IsPath2").toBool();
    s.currentPath2      = ini->value("WallPaper/CurrentPath2").toString();
    s.screenNumber      = ini->value("WallPaper/ScrrenNumber").toInt();
    s.autoStart         = ini->value("WallPaper/isAutoStart").toInt();
    const int widthPY   = ini->value("WallPaper/widthPY").toInt();
    const int heightPY  = ini->value("WallPaper/heightPY").toInt();
    const int width     = ini->value("WallPaper/width").toInt();
    const int height    = ini->value("WallPaper/height").toInt();
    s.widthPY = widthPY;
    s.heightPY = heightPY;
    s.width = width > 0 ? width : 1;
    s.height = height > 0 ? height : 1;
    s.mode              = ini->value("WallPaper/Mode").toString();
    s.voiceVolume       = ini->value("WallPaper/voiceVolume").toInt();
    s.videoAspect       = ini->value("WallPaper/videoAspect").toDouble();
    s.videoAspectStr    = ini->value("WallPaper/videoAspectStr").toString();

    s.videoAutoMode     = ini->value("WallPaper/videoAutoMode").toInt();
    s.fps               = ini->value("WallPaper/fps").toInt();
    s.hwdec             = normalizeHwdec(ini->value("WallPaper/hwdec").toString());
    s.vo                = ini->value("WallPaper/vo").toString();
    s.wallpaperEnginePath = ini->value("WallPaper/wallpaperEnginePath").toString();
    if (ini->contains("WallPaper/isPlayList")) {
        s.isPlayList = ini->value("WallPaper/isPlayList").toBool();
    }
    s.playlistTimer = ini->value("WallPaper/playlistTimer").toInt();
    if (ini->contains("WallPaper/desktopShow")) {
        s.isShowDesktopIcon = ini->value("WallPaper/desktopShow").toBool();
    }
    if (ini->contains("WallPaper/topDefault")) {
        s.isTop = ini->value("WallPaper/topDefault").toBool();
    }
    if (ini->contains("Wallpaper/EventPenetration")) {
        s.isEventPenetration = ini->value("Wallpaper/EventPenetration").toBool();
    }
    if (ini->contains("Wallpaper/DesktopFontColor")) {
        s.fontColor = ini->value("Wallpaper/DesktopFontColor").toString();
    }
    if (ini->contains("Wallpaper/Language")) {
        s.language = ini->value("Wallpaper/Language").toString();
    }
    s.theme = ini->value("WallPaper/theme").toString();
    s.defaultPath1 = ini->value("WallPaper/defaultPath1").toString();
    s.defaultPath2 = ini->value("WallPaper/defaultPath2").toString();
    if (ini->contains("WallPaper/DesktopTransparency")) {
        s.desktopTransparency = ini->value("WallPaper/DesktopTransparency").toDouble();
    }
    if (ini->contains("WallPaper/WallpaperTransparency")) {
        s.wallpaperTransparency = ini->value("WallPaper/WallpaperTransparency").toDouble();
    }
    if (ini->contains("WallPaper/IconSize")) {
        s.iconSize = ini->value("WallPaper/IconSize").toInt();
    }
    if (ini->contains("WallPaper/SortFilter")) {
        s.sortFilter = ini->value("WallPaper/SortFilter").toInt();
    }
    return s;
}

void writeCoreSettings(const CoreSettings &s)
{
    IniManager *ini = IniManager::instance();
    ini->setValue("WallPaper/ScrrenNumber", s.screenNumber);
    ini->setValue("WallPaper/isAutoStart", s.autoStart);
    ini->setValue("WallPaper/CurrentPath", s.currentPath);
    ini->setValue("WallPaper/IsPath2", s.isPath2);
    ini->setValue("WallPaper/CurrentPath2", s.currentPath2);
    ini->setValue("WallPaper/Mode", s.mode);
    ini->setValue("WallPaper/widthPY", s.widthPY);
    ini->setValue("WallPaper/heightPY", s.heightPY);
    ini->setValue("WallPaper/width", s.width);
    ini->setValue("WallPaper/height", s.height);
    ini->setValue("WallPaper/voiceVolume", s.voiceVolume);
    ini->setValue("WallPaper/videoAspect", s.videoAspect);
    ini->setValue("WallPaper/videoAspectStr", s.videoAspectStr);
    ini->setValue("WallPaper/videoAutoMode", s.videoAutoMode);
    ini->setValue("WallPaper/fps", s.fps);
    ini->setValue("WallPaper/hwdec", s.hwdec);
    ini->setValue("WallPaper/vo", s.vo);
    ini->setValue("WallPaper/desktopShow", s.isShowDesktopIcon);
    ini->setValue("WallPaper/topDefault", s.isTop);
    ini->setValue("WallPaper/wallpaperEnginePath", s.wallpaperEnginePath);
    ini->setValue("WallPaper/isPlayList", s.isPlayList);
    ini->setValue("WallPaper/playlistTimer", s.playlistTimer);
    if (s.iconSize > 0) {
        ini->setValue("WallPaper/IconSize", s.iconSize);
    }
    if (s.sortFilter >= 0) {
        ini->setValue("WallPaper/SortFilter", s.sortFilter);
    }
    ini->setValue("Wallpaper/EventPenetration", s.isEventPenetration);
    ini->setValue("Wallpaper/DesktopFontColor", s.fontColor);
    ini->setValue("Wallpaper/Language", s.language);
}

QStringList takeLegacyIniPaths(const QString &keyPrefix)
{
    IniManager *ini = IniManager::instance();
    QStringList paths;
    for (int i = 1; ; ++i) {
        const QString key = keyPrefix + QString::number(i);
        const QString value = ini->value(key).toString();
        if (value.isEmpty()) {
            ini->remove(key);
            break;
        }
        paths.append(value);
        ini->remove(key);
    }
    return paths;
}

QString normalizeHwdec(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty() || trimmed == QLatin1String("gpu") || trimmed == QLatin1String("gpu-next")) {
        return QStringLiteral("auto-safe");
    }
    return trimmed;
}

QRect normalizeManualRect(int x, int y, int w, int h)
{
    return QRect(x, y, w > 0 ? w : 1, h > 0 ? h : 1);
}

double opacityFromPercent(int percent)
{
    return percent / 100.0;
}

int percentFromOpacity(double opacity)
{
    return qBound(1, qRound(opacity * 100.0), 100);
}

QString cleanWallpaperPath(const QString &raw)
{
    QString path = raw.trimmed();
    if (path.startsWith(QLatin1String("file://"))) {
        path.remove(0, 7);
    }
    return path;
}

bool isWallpaperUrl(const QString &path)
{
    return path.startsWith(QLatin1String("http://")) || path.startsWith(QLatin1String("https://"));
}

QString applyCompatMirror(const QString &url, bool chineseLocale)
{
    bool useMirror = chineseLocale;
    if (IniManager::instance()->contains("Download/CompatMirror")) {
        useMirror = IniManager::instance()->value("Download/CompatMirror").toBool();
    }
    if (!useMirror) {
        return url;
    }
    QString result = url;
    if (result.contains(QLatin1String("http://download.fantacy.online/"))) {
        result.replace(QLatin1String("http://download.fantacy.online/"),
                       QLatin1String("http://server.fantacy.online:26668/"));
    } else if (result.contains(QLatin1String("https://download.fantacy.online/"))) {
        result.replace(QLatin1String("https://download.fantacy.online/"),
                       QLatin1String("http://server.fantacy.online:26668/"));
    }
    return result;
}

SourceInfo describeSource(const QString &rawPath, bool exists, qint64 sizeBytes,
                          const QString &emptyText)
{
    const QString path = rawPath.trimmed();
    SourceInfo info;
    if (path.isEmpty()) {
        info.name = emptyText;
        return info;
    }
    const QFileInfo fi(path);
    info.name = fi.completeBaseName();
    if (info.name.isEmpty()) {
        info.name = path;
    }
    if (exists) {
        const double mb = sizeBytes / 1048576.0;
        info.meta = mb >= 1024.0
                    ? QStringLiteral("%1 GB").arg(mb / 1024.0, 0, 'f', 2)
                    : QStringLiteral("%1 MB").arg(mb, 0, 'f', 1);
    } else if (path.startsWith(QLatin1String("http"))) {
        info.meta = QStringLiteral("URL");
    }
    return info;
}

double videoAspectFromOption(const QString &option, const QString &customEdit, bool *isCustom)
{
    if (isCustom) {
        *isCustom = false;
    }
    if (option == QLatin1String("default")) {
        return -1.0;
    }
    if (option.contains(QLatin1String("4:3")))   return 1.33333333;
    if (option.contains(QLatin1String("16:9")))  return 1.77777777;
    if (option.contains(QLatin1String("16:10"))) return 1.6;
    if (option.contains(QLatin1String("1.85:1"))) return 1.85;
    if (option.contains(QLatin1String("2.35:1"))) return 2.35;
    if (option == QLatin1String("custom") || option == QStringLiteral("自定义")) {
        if (isCustom) {
            *isCustom = true;
        }
        return customEdit.toDouble();
    }
    return -1.0;
}

int resolveModeIndex(const QString &savedMode, const QStringList &itemData, const QStringList &itemTexts)
{
    if (savedMode.isEmpty()) {
        return -1;
    }
    int idx = itemData.indexOf(savedMode);
    if (idx < 0) {
        idx = itemTexts.indexOf(savedMode);
    }
    return idx;
}

bool autoStartEntryDisabled(const QByteArray &content)
{
    for (const QByteArray &line : content.split('\n')) {
        const int eq = line.indexOf('=');
        if (eq < 0) {
            continue;
        }
        const QByteArray key = line.left(eq).trimmed();
        const QByteArray value = line.mid(eq + 1).trimmed();
        if (key.compare("Hidden", Qt::CaseInsensitive) == 0 &&
            value.compare("true", Qt::CaseInsensitive) == 0) {
            return true;
        }
        if (key.compare("X-GNOME-Autostart-enabled", Qt::CaseInsensitive) == 0 &&
            value.compare("false", Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

bool shouldSyncAutoStartEntry(const QByteArray &current, const QByteArray &installed)
{
    if (current.isEmpty() || installed.isEmpty() || current == installed) {
        return false;
    }
    return !autoStartEntryDisabled(current);
}

} // namespace SettingsLogic
