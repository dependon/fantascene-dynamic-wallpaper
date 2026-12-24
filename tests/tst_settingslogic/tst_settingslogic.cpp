/*
 * tst_settingslogic - 主设置页全部设置键读写与归一化纯逻辑单元测试
 *
 * 覆盖 SettingsLogic 模块（由 settingWindow::readSettings / slotTimerSaveSettings
 * 及各设置槽函数真实调用）：34 个 ini 键、旧版连续键迁移、模式/比例/路径/来源信息、
 * 透明度换算、手动分区钳制与 XDG autostart 禁用判定。
 */

#include <QtTest>
#include <QFileInfo>
#include <QTemporaryDir>

#include "inimanager.h"
#include "utils/settingslogic.h"

using SettingsLogic::CoreSettings;

class TstSettingsLogic : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void defaultsAndHwdecNormalization();
    void readAllIniKeys();
    void writeAllIniKeysRoundTrip();
    void iconSizeAndSortFilterGuards();
    void normalizeManualRectAndMode();
    void opacityAndPathHelpers();
    void describeSourceInfo();
    void videoAspectOptions();
    void autoStartEntryRules();
    void legacyIniMigration();
    void compatMirrorSwitch();
};

void TstSettingsLogic::init()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();
}

void TstSettingsLogic::defaultsAndHwdecNormalization()
{
    const CoreSettings s = SettingsLogic::readCoreSettings();
    QVERIFY(s.currentPath.isEmpty());
    QVERIFY(s.currentPath2.isEmpty());
    QVERIFY(!s.isPath2);
    QCOMPARE(s.screenNumber, 0);
    QCOMPARE(s.autoStart, 0);
    QCOMPARE(s.widthPY, 0);
    QCOMPARE(s.heightPY, 0);
    QCOMPARE(s.width, 1);
    QCOMPARE(s.height, 1);
    QVERIFY(s.mode.isEmpty());
    QCOMPARE(s.voiceVolume, 0);
    QCOMPARE(s.videoAspect, 0.0);
    QVERIFY(s.videoAspectStr.isEmpty());
    QCOMPARE(s.videoAutoMode, 0);
    QCOMPARE(s.fps, 0);
    QCOMPARE(s.hwdec, QStringLiteral("auto-safe"));
    QVERIFY(s.vo.isEmpty());
    QVERIFY(s.wallpaperEnginePath.isEmpty());
    QVERIFY(!s.isPlayList);
    QCOMPARE(s.playlistTimer, 0);
    QVERIFY(s.isShowDesktopIcon);
    QVERIFY(s.isTop);
    QVERIFY(!s.isEventPenetration);
    QCOMPARE(s.fontColor, QStringLiteral("default"));
    QVERIFY(s.language.isEmpty());
    QVERIFY(s.theme.isEmpty());
    QCOMPARE(s.desktopTransparency, 0.99);
    QCOMPARE(s.wallpaperTransparency, 0.99);

    QCOMPARE(SettingsLogic::normalizeHwdec(QStringLiteral("  gpu  ")), QStringLiteral("auto-safe"));
    QCOMPARE(SettingsLogic::normalizeHwdec(QStringLiteral("gpu-next")), QStringLiteral("auto-safe"));
    QCOMPARE(SettingsLogic::normalizeHwdec(QString()), QStringLiteral("auto-safe"));
    QCOMPARE(SettingsLogic::normalizeHwdec(QStringLiteral(" vaapi ")), QStringLiteral("vaapi"));
    QCOMPARE(SettingsLogic::normalizeHwdec(QStringLiteral("custom-hwdec")), QStringLiteral("custom-hwdec"));

    IniManager::instance()->setValue("WallPaper/hwdec", " gpu-next ");
    QCOMPARE(SettingsLogic::readCoreSettings().hwdec, QStringLiteral("auto-safe"));
    IniManager::instance()->setValue("WallPaper/hwdec", "vdpau");
    QCOMPARE(SettingsLogic::readCoreSettings().hwdec, QStringLiteral("vdpau"));
}

void TstSettingsLogic::readAllIniKeys()
{
    IniManager *ini = IniManager::instance();
    ini->setValue("WallPaper/CurrentPath", "/videos/main.mp4");
    ini->setValue("WallPaper/CurrentPath2", "/videos/second.mp4");
    ini->setValue("WallPaper/IsPath2", true);
    ini->setValue("WallPaper/ScrrenNumber", 2);
    ini->setValue("WallPaper/isAutoStart", 1);
    ini->setValue("WallPaper/widthPY", 100);
    ini->setValue("WallPaper/heightPY", 200);
    ini->setValue("WallPaper/width", 300);
    ini->setValue("WallPaper/height", 400);
    ini->setValue("WallPaper/Mode", "Extend");
    ini->setValue("WallPaper/voiceVolume", 65);
    ini->setValue("WallPaper/videoAspect", 1.78);
    ini->setValue("WallPaper/videoAspectStr", "16:9");
    ini->setValue("WallPaper/videoAutoMode", 1);
    ini->setValue("WallPaper/fps", 30);
    ini->setValue("WallPaper/hwdec", "vaapi");
    ini->setValue("WallPaper/vo", "gpu");
    ini->setValue("WallPaper/wallpaperEnginePath", "/steam/steamapps/common/Wallpaper Engine");
    ini->setValue("WallPaper/isPlayList", true);
    ini->setValue("WallPaper/playlistTimer", 900);
    ini->setValue("WallPaper/desktopShow", false);
    ini->setValue("WallPaper/topDefault", false);
    ini->setValue("WallPaper/DesktopTransparency", 0.75);
    ini->setValue("WallPaper/WallpaperTransparency", 0.42);
    ini->setValue("WallPaper/IconSize", 140);
    ini->setValue("WallPaper/SortFilter", 3);
    ini->setValue("WallPaper/theme", "white");
    ini->setValue("WallPaper/defaultPath1", "/default/1.mp4");
    ini->setValue("WallPaper/defaultPath2", "/default/2.mp4");
    ini->setValue("Wallpaper/EventPenetration", true);
    ini->setValue("Wallpaper/DesktopFontColor", "white");
    ini->setValue("Wallpaper/Language", "en");
    ini->sync();

    const CoreSettings s = SettingsLogic::readCoreSettings();
    QCOMPARE(s.currentPath, QStringLiteral("/videos/main.mp4"));
    QCOMPARE(s.currentPath2, QStringLiteral("/videos/second.mp4"));
    QVERIFY(s.isPath2);
    QCOMPARE(s.screenNumber, 2);
    QCOMPARE(s.autoStart, 1);
    QCOMPARE(s.widthPY, 100);
    QCOMPARE(s.heightPY, 200);
    QCOMPARE(s.width, 300);
    QCOMPARE(s.height, 400);
    QCOMPARE(s.mode, QStringLiteral("Extend"));
    QCOMPARE(s.voiceVolume, 65);
    QCOMPARE(s.videoAspect, 1.78);
    QCOMPARE(s.videoAspectStr, QStringLiteral("16:9"));
    QCOMPARE(s.videoAutoMode, 1);
    QCOMPARE(s.fps, 30);
    QCOMPARE(s.hwdec, QStringLiteral("vaapi"));
    QCOMPARE(s.vo, QStringLiteral("gpu"));
    QCOMPARE(s.wallpaperEnginePath, QStringLiteral("/steam/steamapps/common/Wallpaper Engine"));
    QVERIFY(s.isPlayList);
    QCOMPARE(s.playlistTimer, 900);
    QVERIFY(!s.isShowDesktopIcon);
    QVERIFY(!s.isTop);
    QVERIFY(s.isEventPenetration);
    QCOMPARE(s.fontColor, QStringLiteral("white"));
    QCOMPARE(s.language, QStringLiteral("en"));
    QCOMPARE(s.theme, QStringLiteral("white"));
    QCOMPARE(s.defaultPath1, QStringLiteral("/default/1.mp4"));
    QCOMPARE(s.defaultPath2, QStringLiteral("/default/2.mp4"));
    QCOMPARE(s.desktopTransparency, 0.75);
    QCOMPARE(s.wallpaperTransparency, 0.42);
    QCOMPARE(s.iconSize, 140);
    QCOMPARE(s.sortFilter, 3);
}

void TstSettingsLogic::writeAllIniKeysRoundTrip()
{
    CoreSettings s;
    s.currentPath = "/a.mp4";
    s.currentPath2 = "/b.mp4";
    s.isPath2 = true;
    s.screenNumber = 1;
    s.autoStart = 1;
    s.widthPY = 10;
    s.heightPY = 20;
    s.width = 640;
    s.height = 360;
    s.mode = "Manual";
    s.voiceVolume = 88;
    s.videoAspect = 1.85;
    s.videoAspectStr = "1.85:1";
    s.videoAutoMode = 1;
    s.fps = 60;
    s.hwdec = "auto-safe";
    s.vo = "libmpv";
    s.wallpaperEnginePath = "/steam/we";
    s.isPlayList = true;
    s.playlistTimer = 300;
    s.isShowDesktopIcon = false;
    s.isTop = false;
    s.isEventPenetration = true;
    s.fontColor = "cyan";
    s.language = "zh_CN";
    s.desktopTransparency = 0.6;
    s.wallpaperTransparency = 0.8;
    s.iconSize = 120;
    s.sortFilter = 1;

    // 透明度键由高级设置/透明度滑杆负责写入，主设置页保存时只保留不覆盖
    IniManager::instance()->setValue("WallPaper/DesktopTransparency", 0.6);
    IniManager::instance()->setValue("WallPaper/WallpaperTransparency", 0.8);
    SettingsLogic::writeCoreSettings(s);
    QCOMPARE(IniManager::instance()->value("WallPaper/DesktopTransparency").toDouble(), 0.6);
    QCOMPARE(IniManager::instance()->value("WallPaper/WallpaperTransparency").toDouble(), 0.8);
    const CoreSettings r = SettingsLogic::readCoreSettings();
    QCOMPARE(r.currentPath, s.currentPath);
    QCOMPARE(r.currentPath2, s.currentPath2);
    QCOMPARE(r.isPath2, s.isPath2);
    QCOMPARE(r.screenNumber, s.screenNumber);
    QCOMPARE(r.autoStart, s.autoStart);
    QCOMPARE(r.widthPY, s.widthPY);
    QCOMPARE(r.heightPY, s.heightPY);
    QCOMPARE(r.width, s.width);
    QCOMPARE(r.height, s.height);
    QCOMPARE(r.mode, s.mode);
    QCOMPARE(r.voiceVolume, s.voiceVolume);
    QCOMPARE(r.videoAspect, s.videoAspect);
    QCOMPARE(r.videoAspectStr, s.videoAspectStr);
    QCOMPARE(r.videoAutoMode, s.videoAutoMode);
    QCOMPARE(r.fps, s.fps);
    QCOMPARE(r.hwdec, s.hwdec);
    QCOMPARE(r.vo, s.vo);
    QCOMPARE(r.wallpaperEnginePath, s.wallpaperEnginePath);
    QCOMPARE(r.isPlayList, s.isPlayList);
    QCOMPARE(r.playlistTimer, s.playlistTimer);
    QCOMPARE(r.isShowDesktopIcon, s.isShowDesktopIcon);
    QCOMPARE(r.isTop, s.isTop);
    QCOMPARE(r.isEventPenetration, s.isEventPenetration);
    QCOMPARE(r.fontColor, s.fontColor);
    QCOMPARE(r.language, s.language);
    QCOMPARE(r.desktopTransparency, s.desktopTransparency);
    QCOMPARE(r.wallpaperTransparency, s.wallpaperTransparency);
    QCOMPARE(r.iconSize, s.iconSize);
    QCOMPARE(r.sortFilter, s.sortFilter);

    // theme / defaultPath1 / defaultPath2 由高级设置负责写入，这里保留而不清空
    IniManager::instance()->setValue("WallPaper/theme", "white");
    IniManager::instance()->setValue("WallPaper/defaultPath1", "/d1.mp4");
    SettingsLogic::writeCoreSettings(s);
    QCOMPARE(IniManager::instance()->value("WallPaper/theme").toString(), QStringLiteral("white"));
    QCOMPARE(IniManager::instance()->value("WallPaper/defaultPath1").toString(), QStringLiteral("/d1.mp4"));
}

void TstSettingsLogic::iconSizeAndSortFilterGuards()
{
    CoreSettings s;
    s.iconSize = 0;
    s.sortFilter = -1;
    SettingsLogic::writeCoreSettings(s);
    QVERIFY(!IniManager::instance()->contains("WallPaper/IconSize"));
    QVERIFY(!IniManager::instance()->contains("WallPaper/SortFilter"));

    s.iconSize = 96;
    s.sortFilter = 0;
    SettingsLogic::writeCoreSettings(s);
    QCOMPARE(IniManager::instance()->value("WallPaper/IconSize").toInt(), 96);
    QCOMPARE(IniManager::instance()->value("WallPaper/SortFilter").toInt(), 0);
}

void TstSettingsLogic::normalizeManualRectAndMode()
{
    QCOMPARE(SettingsLogic::normalizeManualRect(10, 20, 0, -5), QRect(10, 20, 1, 1));
    QCOMPARE(SettingsLogic::normalizeManualRect(-1, -2, 800, 600), QRect(-1, -2, 800, 600));

    const QStringList data = { "Copy", "Extend", "Manual" };
    const QStringList texts = { "复制", "扩展", "手动" };
    QCOMPARE(SettingsLogic::resolveModeIndex("Extend", data, texts), 1);
    QCOMPARE(SettingsLogic::resolveModeIndex("手动", data, texts), 2); // 兼容旧版翻译文案
    QCOMPARE(SettingsLogic::resolveModeIndex("Unknown", data, texts), -1);
    QCOMPARE(SettingsLogic::resolveModeIndex("", data, texts), -1);
}

void TstSettingsLogic::opacityAndPathHelpers()
{
    QCOMPARE(SettingsLogic::opacityFromPercent(75), 0.75);
    QCOMPARE(SettingsLogic::percentFromOpacity(0.75), 75);
    QCOMPARE(SettingsLogic::percentFromOpacity(0.0), 1);
    QCOMPARE(SettingsLogic::percentFromOpacity(1.5), 100);

    QCOMPARE(SettingsLogic::cleanWallpaperPath(QStringLiteral("  file:///videos/a.mp4 ")),
             QStringLiteral("/videos/a.mp4"));
    QCOMPARE(SettingsLogic::cleanWallpaperPath(QStringLiteral("/videos/a.mp4")),
             QStringLiteral("/videos/a.mp4"));
    QVERIFY(SettingsLogic::isWallpaperUrl(QStringLiteral("https://example.com/a.mp4")));
    QVERIFY(SettingsLogic::isWallpaperUrl(QStringLiteral("http://example.com/a.mp4")));
    QVERIFY(!SettingsLogic::isWallpaperUrl(QStringLiteral("file:///videos/a.mp4")));
    QVERIFY(!SettingsLogic::isWallpaperUrl(QStringLiteral("/videos/a.mp4")));
}

void TstSettingsLogic::describeSourceInfo()
{
    const SettingsLogic::SourceInfo empty = SettingsLogic::describeSource("  ", false, 0, "未选择壁纸");
    QCOMPARE(empty.name, QStringLiteral("未选择壁纸"));
    QVERIFY(empty.meta.isEmpty());

    const SettingsLogic::SourceInfo url = SettingsLogic::describeSource("https://a.com/b.mp4", false, 0);
    QCOMPARE(url.name, QStringLiteral("b"));
    QCOMPARE(url.meta, QStringLiteral("URL"));

    const SettingsLogic::SourceInfo missing = SettingsLogic::describeSource("/no/such/file.mp4", false, 0);
    QCOMPARE(missing.name, QStringLiteral("file"));
    QVERIFY(missing.meta.isEmpty());

    const SettingsLogic::SourceInfo mb = SettingsLogic::describeSource("/videos/clip.mp4", true, 2 * 1048576LL);
    QCOMPARE(mb.name, QStringLiteral("clip"));
    QCOMPARE(mb.meta, QStringLiteral("2.0 MB"));

    const SettingsLogic::SourceInfo gb = SettingsLogic::describeSource("/videos/big.mp4", true,
                                                                       3LL * 1024 * 1048576LL);
    QCOMPARE(gb.meta, QStringLiteral("3.00 GB"));
}

void TstSettingsLogic::videoAspectOptions()
{
    bool custom = true;
    QCOMPARE(SettingsLogic::videoAspectFromOption("default", "1.33", &custom), -1.0);
    QVERIFY(!custom);
    QCOMPARE(SettingsLogic::videoAspectFromOption("4:3", "1.33", &custom), 1.33333333);
    QVERIFY(!custom);
    QCOMPARE(SettingsLogic::videoAspectFromOption("16:9", "1.33", &custom), 1.77777777);
    QCOMPARE(SettingsLogic::videoAspectFromOption("16:10", "1.33", &custom), 1.6);
    QCOMPARE(SettingsLogic::videoAspectFromOption("1.85:1", "1.33", &custom), 1.85);
    QCOMPARE(SettingsLogic::videoAspectFromOption("2.35:1", "1.33", &custom), 2.35);
    QCOMPARE(SettingsLogic::videoAspectFromOption("custom", "2.1", &custom), 2.1);
    QVERIFY(custom);
    QCOMPARE(SettingsLogic::videoAspectFromOption("自定义", "1.5", &custom), 1.5);
    QCOMPARE(SettingsLogic::videoAspectFromOption("未知", "1.5", &custom), -1.0);
    QVERIFY(!custom);
}

void TstSettingsLogic::autoStartEntryRules()
{
    QVERIFY(!SettingsLogic::autoStartEntryDisabled("[Desktop Entry]\nExec=/usr/bin/app\n"));
    QVERIFY(SettingsLogic::autoStartEntryDisabled("[Desktop Entry]\nHidden=true\n"));
    QVERIFY(SettingsLogic::autoStartEntryDisabled("[Desktop Entry]\n  hidden = TRUE  \n"));
    QVERIFY(SettingsLogic::autoStartEntryDisabled("[Desktop Entry]\nX-GNOME-Autostart-enabled=false\n"));
    QVERIFY(!SettingsLogic::autoStartEntryDisabled("[Desktop Entry]\nX-GNOME-Autostart-enabled=true\n"));

    const QByteArray installed = "[Desktop Entry]\nExec=/usr/bin/new\n";
    const QByteArray stale = "[Desktop Entry]\nExec=/usr/bin/old\n";
    QVERIFY(!SettingsLogic::shouldSyncAutoStartEntry(QByteArray(), installed));
    QVERIFY(!SettingsLogic::shouldSyncAutoStartEntry(installed, installed));
    QVERIFY(!SettingsLogic::shouldSyncAutoStartEntry(installed, QByteArray()));
    QVERIFY(SettingsLogic::shouldSyncAutoStartEntry(stale, installed));
    QVERIFY(!SettingsLogic::shouldSyncAutoStartEntry(stale + "Hidden=true\n", installed));
}

void TstSettingsLogic::legacyIniMigration()
{
    IniManager *ini = IniManager::instance();
    ini->setValue("Movie/localPath1", "/movie/1.mp4");
    ini->setValue("Movie/localPath2", "/movie/2.mp4");
    ini->setValue("Movie/localPath3", "/movie/3.mp4");
    ini->setValue("Movie/playlistPath1", "/list/1.txt");
    ini->setValue("Movie/playlistPath2", "/list/2.txt");
    ini->sync();

    const QStringList locals = SettingsLogic::takeLegacyIniPaths("Movie/localPath");
    QCOMPARE(locals.size(), 3);
    QCOMPARE(locals.at(0), QStringLiteral("/movie/1.mp4"));
    QCOMPARE(locals.at(2), QStringLiteral("/movie/3.mp4"));
    QVERIFY(!ini->contains("Movie/localPath1"));
    QVERIFY(!ini->contains("Movie/localPath2"));
    QVERIFY(!ini->contains("Movie/localPath3"));
    QVERIFY(!ini->contains("Movie/localPath4"));

    const QStringList lists = SettingsLogic::takeLegacyIniPaths("Movie/playlistPath");
    QCOMPARE(lists.size(), 2);
    QCOMPARE(lists.at(1), QStringLiteral("/list/2.txt"));
    QVERIFY(!ini->contains("Movie/playlistPath1"));
    QVERIFY(!ini->contains("Movie/playlistPath2"));
    QVERIFY(SettingsLogic::takeLegacyIniPaths("Movie/localPath").isEmpty());
}

void TstSettingsLogic::compatMirrorSwitch()
{
    const QString httpUrl = QStringLiteral("http://download.fantacy.online/video/a.mp4");
    const QString httpsUrl = QStringLiteral("https://download.fantacy.online/video/b.mp4");
    const QString mirror = QStringLiteral("http://server.fantacy.online:26668/video/");

    // 未配置时：中文环境启用镜像，非中文环境保持原链接
    QCOMPARE(SettingsLogic::applyCompatMirror(httpUrl, true), mirror + "a.mp4");
    QCOMPARE(SettingsLogic::applyCompatMirror(httpsUrl, true), mirror + "b.mp4");
    QCOMPARE(SettingsLogic::applyCompatMirror(httpUrl, false), httpUrl);

    // 显式关闭：即使中文环境也不替换
    IniManager::instance()->setValue("Download/CompatMirror", false);
    QCOMPARE(SettingsLogic::applyCompatMirror(httpUrl, true), httpUrl);
    QCOMPARE(SettingsLogic::applyCompatMirror(httpsUrl, true), httpsUrl);

    // 显式开启：非中文环境也替换
    IniManager::instance()->setValue("Download/CompatMirror", true);
    QCOMPARE(SettingsLogic::applyCompatMirror(httpUrl, false), mirror + "a.mp4");
    QCOMPARE(SettingsLogic::applyCompatMirror(httpsUrl, false), mirror + "b.mp4");
    QCOMPARE(SettingsLogic::applyCompatMirror("https://other.example.com/a.mp4", true),
             QStringLiteral("https://other.example.com/a.mp4"));
}

QTEST_GUILESS_MAIN(TstSettingsLogic)
#include "tst_settingslogic.moc"
