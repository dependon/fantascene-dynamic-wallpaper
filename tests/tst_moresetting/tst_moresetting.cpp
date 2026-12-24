/*
 * tst_moresetting - 「高级设置」页面全部设置项 UI 层单元测试
 *
 * 覆盖：setData 回填、autoBox/fpsbox 稳定 itemData、hwdec/vo 的 other 自定义输入显隐、
 *       桌面图标/置顶/事件穿透开关与信号、桌面/壁纸透明度滑块与 ini、
 *       字体/语言/主题/默认路径/Deepin23 检测、播放器后端切换与控件显隐、
 *       okBtn 持久化与取消/返回行为。
 */

#include <QtTest>
#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QLabel>
#include <QFrame>
#include <QRadioButton>
#include <QSpinBox>
#include <QSignalSpy>

#include "application.h"
#include "inimanager.h"
#include "moresetting.h"
#include "othertools/backuppanel.h"
#include "othertools/playbackpolicypanel.h"
#include "runtime/backupcodec.h"
#include "runtime/presencestatus.h"

#include <QDateTime>
#include <QFile>
#include <QTemporaryDir>

extern double g_lastPidOpacity;
extern double g_lastMeOpacity;
extern int g_specialDesktopCalls;

class TstMoreSetting : public QObject
{
    Q_OBJECT

private:
    template <typename T>
    static T *child(QWidget &w, const char *name)
    {
        return w.findChild<T *>(QString::fromLatin1(name));
    }

    static void resetApp()
    {
        dApp->m_moreData = MoreSetData();
        dApp->m_currentDesktopName = QStringLiteral("DDE");
        dApp->m_isDDE23 = false;
        g_lastPidOpacity = -1.0;
        g_lastMeOpacity = -1.0;
        g_specialDesktopCalls = 0;
    }

private Q_SLOTS:
    void init();
    void itemDataAndLanguageList();
    void setDataFillsAllControls();
    void okButtonPersistsAllSettings();
    void transparencySliders();
    void hwdecAndVoOtherVisibility();
    void videoPluginVisibilityAndSignal();
    void cancelAndCloseBehavior();
    void playbackPolicyDefaults();
    void playbackPolicyWritesAndReloads();
    void playbackPolicyPillsFollowPresence();
    void backupCardPresentAndReloadsPolicy();
};

void TstMoreSetting::init()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();
    resetApp();
}

void TstMoreSetting::itemDataAndLanguageList()
{
    MoreSetting dlg(nullptr, true);
    QComboBox *autoBox = child<QComboBox>(dlg, "autoBox");
    QComboBox *fpsbox = child<QComboBox>(dlg, "fpsbox");
    QComboBox *hwdecBox = child<QComboBox>(dlg, "hwdecBox");
    QComboBox *voBox = child<QComboBox>(dlg, "voBox");
    QComboBox *langbox = child<QComboBox>(dlg, "langbox");
    QVERIFY(autoBox && fpsbox && hwdecBox && voBox && langbox);

    // 逻辑判断依赖 itemData 而非翻译后的文本
    QCOMPARE(autoBox->itemData(0).toString(), QStringLiteral("continue"));
    QCOMPARE(autoBox->itemData(1).toString(), QStringLiteral("pause"));
    QCOMPARE(fpsbox->itemData(0).toString(), QStringLiteral("default"));
    QCOMPARE(hwdecBox->itemData(hwdecBox->findText(QStringLiteral("other"))).toString(),
             QStringLiteral("other"));
    QCOMPARE(voBox->itemData(voBox->findText(QStringLiteral("other"))).toString(),
             QStringLiteral("other"));
    QVERIFY(langbox->count() >= 20);
    QVERIFY(langbox->findText(QStringLiteral("中文")) >= 0);
    QVERIFY(langbox->findText(QStringLiteral("English")) >= 0);
}

void TstMoreSetting::setDataFillsAllControls()
{
    MoreSetData data;
    data.isAuto = 1;
    data.fps = 30;
    data.hwdec = "custom-hwdec";
    data.vo = "custom-vo";
    data.isShowDesktopIcon = false;
    data.isTop = true;
    data.isEventPenetration = true;
    data.theme = "white";
    data.defaultPath1 = "/tmp/a.mp4";
    data.defaultPath2 = "/tmp/b.mp4";
    dApp->m_moreData = data;
    dApp->m_moreData.m_DesktopTransparency = 0.75;
    dApp->m_moreData.m_WallpaperTransparency = 0.42;
    dApp->m_moreData.fontColor = "white";
    dApp->m_moreData.language = "en";
    dApp->m_isDDE23 = true;
    IniManager::instance()->setValue("Media/CurrentPlugin", 0); // libmpv：显示 hwdec/vo 控件

    MoreSetting dlg(nullptr, true);
    dlg.setData(data);

    QCOMPARE(child<QComboBox>(dlg, "autoBox")->currentData().toString(), QStringLiteral("pause"));
    QCOMPARE(child<QComboBox>(dlg, "fpsbox")->currentText(), QStringLiteral("30"));
    QCOMPARE(child<QComboBox>(dlg, "hwdecBox")->currentData().toString(), QStringLiteral("other"));
    QCOMPARE(child<QLineEdit>(dlg, "hwdecEdit")->text(), QStringLiteral("custom-hwdec"));
    QVERIFY(!child<QLineEdit>(dlg, "hwdecEdit")->isHidden());
    QCOMPARE(child<QComboBox>(dlg, "voBox")->currentData().toString(), QStringLiteral("other"));
    QCOMPARE(child<QLineEdit>(dlg, "voEdit")->text(), QStringLiteral("custom-vo"));
    QVERIFY(!child<QLineEdit>(dlg, "voEdit")->isHidden());
    QVERIFY(!child<QCheckBox>(dlg, "desktopShowSwitch")->isChecked());
    QVERIFY(child<QCheckBox>(dlg, "topSwitch")->isChecked());
    QVERIFY(child<QCheckBox>(dlg, "eventSwitch")->isChecked());
    QCOMPARE(child<QLabel>(dlg, "label_name")->text(), QStringLiteral("DDE"));
    QCOMPARE(child<QSlider>(dlg, "desktop_transparency")->value(), 75);
    QCOMPARE(child<QSlider>(dlg, "back_transparency")->value(), 42);
    QCOMPARE(child<QLabel>(dlg, "label_desktopValue")->text(), QStringLiteral("75%"));
    QCOMPARE(child<QLabel>(dlg, "label_backValue")->text(), QStringLiteral("42%"));
    QCOMPARE(child<QComboBox>(dlg, "fontBox")->currentText(), QStringLiteral("white"));
    QCOMPARE(child<QComboBox>(dlg, "langbox")->currentText(), QStringLiteral("English"));
    QVERIFY(child<QCheckBox>(dlg, "check_deepin")->isChecked());
    QCOMPARE(child<QComboBox>(dlg, "comboxVideoPlugin")->currentIndex(), 0);
    QCOMPARE(child<QComboBox>(dlg, "themeBox")->currentIndex(), 1);
    QCOMPARE(child<QLineEdit>(dlg, "DefaultPath1Edit")->text(), QStringLiteral("/tmp/a.mp4"));
    QCOMPARE(child<QLineEdit>(dlg, "DefaultPath2Edit")->text(), QStringLiteral("/tmp/b.mp4"));

    // 标准 hwdec/vo 回填时自定义输入框隐藏
    data.hwdec = "vaapi";
    data.vo = "opengl";
    dlg.setData(data);
    QCOMPARE(child<QComboBox>(dlg, "hwdecBox")->currentText(), QStringLiteral("vaapi"));
    QVERIFY(child<QLineEdit>(dlg, "hwdecEdit")->isHidden());
    QCOMPARE(child<QComboBox>(dlg, "voBox")->currentText(), QStringLiteral("opengl"));
    QVERIFY(child<QLineEdit>(dlg, "voEdit")->isHidden());

    // 空 vo 对应 voBox 空文本项
    data.vo.clear();
    dlg.setData(data);
    QCOMPARE(child<QComboBox>(dlg, "voBox")->currentText(), QString());

    // 从标准参数切回自定义参数：自定义输入框必须重新显示（否则看不到已保存的自定义值）
    data.hwdec = "custom-hwdec";
    data.vo = "custom-vo";
    dlg.setData(data);
    QVERIFY(!child<QLineEdit>(dlg, "hwdecEdit")->isHidden());
    QVERIFY(!child<QLineEdit>(dlg, "voEdit")->isHidden());
    QCOMPARE(child<QLineEdit>(dlg, "hwdecEdit")->text(), QStringLiteral("custom-hwdec"));
    QCOMPARE(child<QLineEdit>(dlg, "voEdit")->text(), QStringLiteral("custom-vo"));
}

void TstMoreSetting::okButtonPersistsAllSettings()
{
    dApp->m_moreData.isTop = false; // 让置顶开关发生 false -> true 的真实变化
    MoreSetting dlg(nullptr, true);
    QSignalSpy topSpy(dApp, &Application::sigWallpaperTopChanged);
    QSignalSpy eventSpy(dApp, &Application::sigWallpaperEventChanged);
    QSignalSpy saveSpy(dApp, &Application::moreSettingSave);
    QSignalSpy mediaSpy(dApp, &Application::sigSetMeidaType);
    QSignalSpy fpsSpy(dApp, &Application::setMpvValue);
    QSignalSpy backSpy(&dlg, &MoreSetting::backRequested);

    child<QComboBox>(dlg, "autoBox")->setCurrentIndex(1); // pause
    child<QComboBox>(dlg, "fpsbox")->setCurrentText(QStringLiteral("30"));
    child<QComboBox>(dlg, "hwdecBox")->setCurrentText(QStringLiteral("other"));
    child<QLineEdit>(dlg, "hwdecEdit")->setText(QStringLiteral("my-hwdec"));
    child<QComboBox>(dlg, "voBox")->setCurrentText(QStringLiteral("other"));
    child<QLineEdit>(dlg, "voEdit")->setText(QStringLiteral("my-vo"));
    child<QCheckBox>(dlg, "desktopShowSwitch")->setChecked(false);
    child<QCheckBox>(dlg, "topSwitch")->setChecked(true);
    child<QCheckBox>(dlg, "eventSwitch")->setChecked(true);
    child<QComboBox>(dlg, "fontBox")->setCurrentText(QStringLiteral("white"));
    child<QComboBox>(dlg, "langbox")->setCurrentText(QStringLiteral("English"));
    child<QComboBox>(dlg, "themeBox")->setCurrentIndex(1); // white
    child<QLineEdit>(dlg, "DefaultPath1Edit")->setText(QStringLiteral("/videos/1.mp4"));
    child<QLineEdit>(dlg, "DefaultPath2Edit")->setText(QStringLiteral("/videos/2.mp4"));
    child<QCheckBox>(dlg, "check_deepin")->setChecked(true);
    child<QComboBox>(dlg, "comboxVideoPlugin")->setCurrentIndex(1);

    child<QPushButton>(dlg, "okBtn")->click();

    QCOMPARE(dApp->m_moreData.isAuto, 1);
    QCOMPARE(dApp->m_moreData.fps, 30);
    QCOMPARE(dApp->m_moreData.hwdec, QStringLiteral("my-hwdec"));
    QCOMPARE(dApp->m_moreData.vo, QStringLiteral("my-vo"));
    QVERIFY(!dApp->m_moreData.isShowDesktopIcon);
    QVERIFY(dApp->m_moreData.isTop);
    QVERIFY(dApp->m_moreData.isEventPenetration);
    QCOMPARE(dApp->m_moreData.fontColor, QStringLiteral("white"));
    QCOMPARE(dApp->m_moreData.language, QStringLiteral("en"));
    QCOMPARE(dApp->m_moreData.theme, QStringLiteral("white"));
    QCOMPARE(dApp->m_moreData.defaultPath1, QStringLiteral("/videos/1.mp4"));
    QCOMPARE(dApp->m_moreData.defaultPath2, QStringLiteral("/videos/2.mp4"));
    QVERIFY(dApp->m_isDDE23);

    QCOMPARE(IniManager::instance()->value("WallPaper/theme").toString(), QStringLiteral("white"));
    QCOMPARE(IniManager::instance()->value("WallPaper/defaultPath1").toString(), QStringLiteral("/videos/1.mp4"));
    QCOMPARE(IniManager::instance()->value("WallPaper/defaultPath2").toString(), QStringLiteral("/videos/2.mp4"));
    QCOMPARE(IniManager::instance()->value("Media/CurrentPlugin").toInt(), 1);

    QCOMPARE(topSpy.count(), 1);
    QCOMPARE(topSpy.value(0).at(0).toBool(), true);
    QCOMPARE(eventSpy.count(), 1);
    QCOMPARE(eventSpy.value(0).at(0).toBool(), true);
    QCOMPARE(saveSpy.count(), 1);
    QCOMPARE(mediaSpy.count(), 1);
    QCOMPARE(mediaSpy.value(0).at(0).toInt(), 1);
    QVERIFY(fpsSpy.count() >= 1);
    QCOMPARE(fpsSpy.last().at(0).toString(), QStringLiteral("fps"));
    QCOMPARE(fpsSpy.last().at(1).toString(), QStringLiteral("30"));
    QCOMPARE(backSpy.count(), 1);
    QCOMPARE(g_specialDesktopCalls, 1);

    // 再次点击「确定」且设置未变化：不应重复广播置顶/穿透/播放器切换信号
    child<QPushButton>(dlg, "okBtn")->click();
    QCOMPARE(topSpy.count(), 1);
    QCOMPARE(eventSpy.count(), 1);
    QCOMPARE(mediaSpy.count(), 1);
    QCOMPARE(saveSpy.count(), 2);

    // 默认 fps 时下发 "0" 给 mpv
    child<QComboBox>(dlg, "fpsbox")->setCurrentIndex(0);
    child<QPushButton>(dlg, "okBtn")->click();
    QCOMPARE(fpsSpy.last().at(0).toString(), QStringLiteral("fps"));
    QCOMPARE(fpsSpy.last().at(1).toString(), QStringLiteral("0"));
    QCOMPARE(dApp->m_moreData.fps, 0);
}

void TstMoreSetting::transparencySliders()
{
    MoreSetting dlg(nullptr, true);
    QSlider *desk = child<QSlider>(dlg, "desktop_transparency");
    QSlider *back = child<QSlider>(dlg, "back_transparency");
    QVERIFY(desk && back);
    QCOMPARE(desk->minimum(), 0);
    QCOMPARE(desk->maximum(), 100);

    desk->setValue(75);
    QCOMPARE(child<QLabel>(dlg, "label_desktopValue")->text(), QStringLiteral("75%"));
    QCOMPARE(IniManager::instance()->value("WallPaper/DesktopTransparency").toString(), QStringLiteral("0.75"));
    QCOMPARE(dApp->m_moreData.m_DesktopTransparency, 0.75);
    QCOMPARE(g_lastPidOpacity, 0.75);

    back->setValue(42);
    QCOMPARE(child<QLabel>(dlg, "label_backValue")->text(), QStringLiteral("42%"));
    QCOMPARE(IniManager::instance()->value("WallPaper/WallpaperTransparency").toString(), QStringLiteral("0.42"));
    QCOMPARE(dApp->m_moreData.m_WallpaperTransparency, 0.42);
    QCOMPARE(g_lastMeOpacity, 0.42);
}

void TstMoreSetting::hwdecAndVoOtherVisibility()
{
    MoreSetting dlg(nullptr, true);
    QComboBox *hwdec = child<QComboBox>(dlg, "hwdecBox");
    QLineEdit *hwdecEdit = child<QLineEdit>(dlg, "hwdecEdit");
    QComboBox *vo = child<QComboBox>(dlg, "voBox");
    QLineEdit *voEdit = child<QLineEdit>(dlg, "voEdit");

    // 新建页面时两个自定义输入框默认可见，选择非 other 选项后隐藏
    QVERIFY(!hwdecEdit->isHidden());
    QVERIFY(!voEdit->isHidden());
    hwdec->setCurrentText(QStringLiteral("other"));
    emit hwdec->activated(hwdec->currentIndex());
    QVERIFY(!hwdecEdit->isHidden());
    hwdec->setCurrentText(QStringLiteral("auto-safe"));
    emit hwdec->activated(hwdec->currentIndex());
    QVERIFY(hwdecEdit->isHidden());

    vo->setCurrentText(QStringLiteral("other"));
    QVERIFY(!voEdit->isHidden());
    vo->setCurrentText(QStringLiteral("libmpv"));
    QVERIFY(voEdit->isHidden());
}

void TstMoreSetting::videoPluginVisibilityAndSignal()
{
    MoreSetting dlg(nullptr, true);
    QComboBox *plugin = child<QComboBox>(dlg, "comboxVideoPlugin");
    QSignalSpy mediaSpy(dApp, &Application::sigSetMeidaType);

    // 默认 libmpv：显示 fps/hwdec/vo 控件
    QVERIFY(!child<QComboBox>(dlg, "fpsbox")->isHidden());
    QVERIFY(!child<QComboBox>(dlg, "hwdecBox")->isHidden());
    QVERIFY(!child<QComboBox>(dlg, "voBox")->isHidden());

    plugin->setCurrentIndex(1);
    QVERIFY(child<QComboBox>(dlg, "fpsbox")->isHidden());
    QVERIFY(child<QComboBox>(dlg, "hwdecBox")->isHidden());
    QVERIFY(child<QComboBox>(dlg, "voBox")->isHidden());
    QVERIFY(child<QLineEdit>(dlg, "hwdecEdit")->isHidden());
    QVERIFY(child<QLineEdit>(dlg, "voEdit")->isHidden());

    child<QPushButton>(dlg, "okBtn")->click();
    QCOMPARE(IniManager::instance()->value("Media/CurrentPlugin").toInt(), 1);
    QCOMPARE(mediaSpy.count(), 1);
    QCOMPARE(mediaSpy.value(0).at(0).toInt(), 1);

    plugin->setCurrentIndex(0);
    QVERIFY(!child<QComboBox>(dlg, "fpsbox")->isHidden());
    child<QPushButton>(dlg, "okBtn")->click();
    QCOMPARE(IniManager::instance()->value("Media/CurrentPlugin").toInt(), 0);
    QCOMPARE(mediaSpy.count(), 2);
    QCOMPARE(mediaSpy.value(1).at(0).toInt(), 0);
}

void TstMoreSetting::cancelAndCloseBehavior()
{
    MoreSetting dlg(nullptr, true);
    QSignalSpy backSpy(&dlg, &MoreSetting::backRequested);
    QSignalSpy saveSpy(dApp, &Application::moreSettingSave);

    child<QLineEdit>(dlg, "DefaultPath1Edit")->setText(QStringLiteral("/should/not/save.mp4"));
    child<QPushButton>(dlg, "cancelBtn")->click();
    QCOMPARE(backSpy.count(), 1);
    QCOMPARE(saveSpy.count(), 0);
    QVERIFY(!IniManager::instance()->contains("WallPaper/defaultPath1"));
    QVERIFY(!IniManager::instance()->contains("Media/CurrentPlugin"));

    child<QPushButton>(dlg, "moreClose")->click();
    QCOMPARE(backSpy.count(), 2);
    QCOMPARE(saveSpy.count(), 0);

    // 非嵌入模式点击取消不发出 backRequested
    MoreSetting standalone(nullptr, false);
    QSignalSpy standaloneBack(&standalone, &MoreSetting::backRequested);
    child<QPushButton>(standalone, "cancelBtn")->click();
    QCOMPARE(standaloneBack.count(), 0);
    QCOMPARE(saveSpy.count(), 0);
}

void TstMoreSetting::playbackPolicyDefaults()
{
    MoreSetting dlg(nullptr, true);
    PlaybackPolicyPanel *panel = child<PlaybackPolicyPanel>(dlg, "playbackPolicyPanel");
    QVERIFY(panel);

    QCheckBox *fs = child<QCheckBox>(*panel, "policyFullscreenCheck");
    QCheckBox *apps = child<QCheckBox>(*panel, "policyAppsOnlyCheck");
    QRadioButton *off = child<QRadioButton>(*panel, "policyModeOff");
    QRadioButton *fps30 = child<QRadioButton>(*panel, "policyModeFps30");
    QRadioButton *fps15 = child<QRadioButton>(*panel, "policyModeFps15");
    QRadioButton *pause = child<QRadioButton>(*panel, "policyModePause");
    QCheckBox *low = child<QCheckBox>(*panel, "policyLowBatteryCheck");
    QSpinBox *spin = child<QSpinBox>(*panel, "policyLowBatterySpin");
    QCheckBox *lock = child<QCheckBox>(*panel, "policyLockCheck");
    QCheckBox *sleep = child<QCheckBox>(*panel, "policySleepCheck");
    QLabel *pillFs = child<QLabel>(*panel, "policyPillFullscreen");
    QLabel *pillBat = child<QLabel>(*panel, "policyPillBattery");
    QLabel *pillLock = child<QLabel>(*panel, "policyPillLock");
    QFrame *batteryCard = child<QFrame>(*panel, "policyCardBattery");
    QVERIFY(fs && apps && off && fps30 && fps15 && pause && low && spin
            && lock && sleep && pillFs && pillBat && pillLock && batteryCard);

    // 默认值：全屏自动暂停开、仅指定应用关、电池 30fps、低电量暂停关(15%)、锁屏/休眠开
    QVERIFY(fs->isChecked());
    QVERIFY(!apps->isChecked());
    QVERIFY(!off->isChecked());
    QVERIFY(fps30->isChecked());
    QVERIFY(!fps15->isChecked());
    QVERIFY(!pause->isChecked());
    QVERIFY(!low->isChecked());
    QCOMPARE(spin->value(), 15);
    QCOMPARE(spin->minimum(), 5);
    QCOMPARE(spin->maximum(), 50);
    QVERIFY(!spin->isEnabled());
    QVERIFY(lock->isChecked());
    QVERIFY(sleep->isChecked());

    // 测试桩无 PresenceService：全屏后端不支持、无电池 → 卡片置灰并给出原因
    QVERIFY(!batteryCard->isEnabled());
    QCOMPARE(pillFs->text(), QStringLiteral("已启用 · 当前会话不支持自动检测"));
    QCOMPARE(pillFs->property("state").toString(), QStringLiteral("warn"));
    QCOMPARE(pillBat->text(), QStringLiteral("未检测到电池，此功能不可用"));
    QCOMPARE(pillBat->property("state").toString(), QStringLiteral("muted"));
    QCOMPARE(pillLock->text(), QStringLiteral("已启用 · 锁屏时暂停 · 休眠时停止并恢复"));
    QCOMPARE(pillLock->property("state").toString(), QStringLiteral("ok"));
}

void TstMoreSetting::playbackPolicyWritesAndReloads()
{
    MoreSetting dlg(nullptr, true);
    PlaybackPolicyPanel *panel = child<PlaybackPolicyPanel>(dlg, "playbackPolicyPanel");
    QVERIFY(panel);
    QCheckBox *fs = child<QCheckBox>(*panel, "policyFullscreenCheck");
    QCheckBox *apps = child<QCheckBox>(*panel, "policyAppsOnlyCheck");
    QRadioButton *off = child<QRadioButton>(*panel, "policyModeOff");
    QRadioButton *fps30 = child<QRadioButton>(*panel, "policyModeFps30");
    QRadioButton *fps15 = child<QRadioButton>(*panel, "policyModeFps15");
    QRadioButton *pause = child<QRadioButton>(*panel, "policyModePause");
    QCheckBox *low = child<QCheckBox>(*panel, "policyLowBatteryCheck");
    QSpinBox *spin = child<QSpinBox>(*panel, "policyLowBatterySpin");
    QCheckBox *lock = child<QCheckBox>(*panel, "policyLockCheck");
    QCheckBox *sleep = child<QCheckBox>(*panel, "policySleepCheck");
    QLabel *pillFs = child<QLabel>(*panel, "policyPillFullscreen");
    QLabel *pillBat = child<QLabel>(*panel, "policyPillBattery");
    QLabel *pillLock = child<QLabel>(*panel, "policyPillLock");

    PresenceStatus presence;
    presence.fullscreenSupported = true;
    presence.fullscreenBackend = QStringLiteral("X11");
    presence.batteryDetected = true;
    presence.onBattery = true;
    presence.batteryPercent = 38;
    panel->setPresence(presence);
    QVERIFY(child<QFrame>(*panel, "policyCardBattery")->isEnabled());
    QCOMPARE(pillFs->text(), QStringLiteral("已启用 · X11 检测可用"));
    QCOMPARE(pillBat->text(), QStringLiteral("当前：电池供电 38% · 已降至 30 fps"));
    QCOMPARE(pillBat->property("state").toString(), QStringLiteral("warn"));

    QSignalSpy savedSpy(panel, &PlaybackPolicyPanel::settingsSaved);
    QSignalSpy changedSpy(dApp, &Application::playbackSettingsChanged);

    // 全屏自动暂停开关
    fs->setChecked(false);
    QCOMPARE(IniManager::instance()->value("Playback/AutoPauseFullscreen", true).toBool(), false);
    QCOMPARE(savedSpy.count(), 1);
    QCOMPARE(changedSpy.count(), 1);
    QCOMPARE(pillFs->text(), QStringLiteral("已关闭"));
    QCOMPARE(pillFs->property("state").toString(), QStringLiteral("off"));
    QVERIFY(!apps->isEnabled());
    fs->setChecked(true);
    QVERIFY(apps->isEnabled());
    QCOMPARE(changedSpy.count(), 2);

    // 仅指定应用生效
    apps->setChecked(true);
    QCOMPARE(IniManager::instance()->value("Playback/AutoPauseAppsOnly", false).toBool(), true);

    // 电池档位单选项：15 → 暂停 → 关闭 → 30
    fps15->click();
    QVERIFY(fps15->isChecked());
    QCOMPARE(IniManager::instance()->value("Power/BatteryFpsLimit", 30).toInt(), 15);
    QCOMPARE(IniManager::instance()->value("Power/PauseOnBattery", false).toBool(), false);
    pause->click();
    QVERIFY(pause->isChecked());
    QCOMPARE(IniManager::instance()->value("Power/PauseOnBattery", false).toBool(), true);
    QCOMPARE(IniManager::instance()->value("Power/BatteryFpsLimit", 30).toInt(), 0);
    QCOMPARE(pillBat->text(), QStringLiteral("当前：电池供电 38% · 已暂停播放"));
    off->click();
    QVERIFY(off->isChecked());
    QCOMPARE(IniManager::instance()->value("Power/PauseOnBattery", true).toBool(), false);
    QCOMPARE(IniManager::instance()->value("Power/BatteryFpsLimit", 30).toInt(), 0);
    QCOMPARE(pillBat->text(), QStringLiteral("已关闭"));
    fps30->click();
    QVERIFY(fps30->isChecked());
    QCOMPARE(IniManager::instance()->value("Power/BatteryFpsLimit", 0).toInt(), 30);

    // 低电量暂停 + 阈值步进
    low->setChecked(true);
    QCOMPARE(IniManager::instance()->value("Power/LowBatteryPause", false).toBool(), true);
    QVERIFY(spin->isEnabled());
    spin->setValue(40);
    QCOMPARE(IniManager::instance()->value("Power/LowBatteryThreshold", 15).toInt(), 40);
    QCOMPARE(pillBat->text(), QStringLiteral("当前：电池供电 38% · 低电量已暂停"));
    spin->setValue(10);
    QCOMPARE(IniManager::instance()->value("Power/LowBatteryThreshold", 15).toInt(), 10);
    QCOMPARE(pillBat->text(), QStringLiteral("当前：电池供电 38% · 已降至 30 fps"));
    spin->setValue(99); // 上限钳制 50
    QCOMPARE(spin->value(), 50);
    spin->setValue(10);
    low->setChecked(false);
    QVERIFY(!spin->isEnabled());
    QCOMPARE(IniManager::instance()->value("Power/LowBatteryPause", true).toBool(), false);

    // 锁屏与休眠
    lock->setChecked(false);
    QCOMPARE(IniManager::instance()->value("Session/PauseOnLock", true).toBool(), false);
    QCOMPARE(pillLock->text(), QStringLiteral("已启用 · 休眠时停止并恢复"));
    sleep->setChecked(false);
    QCOMPARE(IniManager::instance()->value("Session/PauseOnSleep", true).toBool(), false);
    QCOMPARE(pillLock->text(), QStringLiteral("已关闭"));
    QCOMPARE(pillLock->property("state").toString(), QStringLiteral("off"));

    // 重新打开页面：从配置文件回填上次保存的结果
    MoreSetting dlg2(nullptr, true);
    PlaybackPolicyPanel *panel2 = child<PlaybackPolicyPanel>(dlg2, "playbackPolicyPanel");
    QVERIFY(child<QCheckBox>(*panel2, "policyFullscreenCheck")->isChecked());
    QVERIFY(child<QCheckBox>(*panel2, "policyAppsOnlyCheck")->isChecked());
    QVERIFY(child<QRadioButton>(*panel2, "policyModeFps30")->isChecked());
    QVERIFY(!child<QCheckBox>(*panel2, "policyLowBatteryCheck")->isChecked());
    QCOMPARE(child<QSpinBox>(*panel2, "policyLowBatterySpin")->value(), 10);
    QVERIFY(!child<QCheckBox>(*panel2, "policyLockCheck")->isChecked());
    QVERIFY(!child<QCheckBox>(*panel2, "policySleepCheck")->isChecked());
}

void TstMoreSetting::playbackPolicyPillsFollowPresence()
{
    MoreSetting dlg(nullptr, true);
    PlaybackPolicyPanel *panel = child<PlaybackPolicyPanel>(dlg, "playbackPolicyPanel");
    QVERIFY(panel);
    QCheckBox *fs = child<QCheckBox>(*panel, "policyFullscreenCheck");
    QCheckBox *apps = child<QCheckBox>(*panel, "policyAppsOnlyCheck");
    QCheckBox *low = child<QCheckBox>(*panel, "policyLowBatteryCheck");
    QLabel *pillFs = child<QLabel>(*panel, "policyPillFullscreen");
    QLabel *pillBat = child<QLabel>(*panel, "policyPillBattery");
    QLabel *pillLock = child<QLabel>(*panel, "policyPillLock");

    PresenceStatus p;
    p.fullscreenSupported = true;
    p.fullscreenBackend = QStringLiteral("X11");
    p.fullscreenActive = true;
    p.fullscreenApp = QStringLiteral("Steam");
    p.batteryDetected = true;
    p.onBattery = true;
    p.batteryPercent = 38;
    p.locked = true;
    panel->setPresence(p);

    QCOMPARE(pillFs->text(), QStringLiteral("正在暂停 · 全屏应用：Steam"));
    QCOMPARE(pillFs->property("state").toString(), QStringLiteral("warn"));
    QCOMPARE(pillBat->text(), QStringLiteral("当前：电池供电 38% · 已降至 30 fps"));
    QCOMPARE(pillLock->text(), QStringLiteral("已暂停 · 屏幕已锁定"));
    QCOMPARE(pillLock->property("state").toString(), QStringLiteral("warn"));

    // 仅指定应用生效：全屏应用不在名单 → 不暂停
    apps->setChecked(true);
    p.fullscreenApp = QStringLiteral("firefox");
    panel->setPresence(p);
    QCOMPARE(pillFs->text(), QStringLiteral("已启用 · 检测到全屏应用：firefox（不在名单，未暂停）"));
    QCOMPARE(pillFs->property("state").toString(), QStringLiteral("ok"));

    // 关闭策略：即使全屏进行中也显示已关闭
    fs->setChecked(false);
    QCOMPARE(pillFs->text(), QStringLiteral("已关闭"));

    // 低电量 + 插电恢复
    low->setChecked(true);
    p.batteryPercent = 10;
    panel->setPresence(p);
    QCOMPARE(pillBat->text(), QStringLiteral("当前：电池供电 10% · 低电量已暂停"));
    p.onBattery = false;
    p.batteryPercent = 85;
    panel->setPresence(p);
    QCOMPARE(pillBat->text(), QStringLiteral("已启用 · 当前插电中"));
    QCOMPARE(pillBat->property("state").toString(), QStringLiteral("ok"));

    // 无电池设备：卡片置灰
    PresenceStatus noBat;
    noBat.fullscreenSupported = true;
    noBat.fullscreenBackend = QStringLiteral("X11");
    panel->setPresence(noBat);
    QVERIFY(!child<QFrame>(*panel, "policyCardBattery")->isEnabled());
    QCOMPARE(pillBat->text(), QStringLiteral("未检测到电池，此功能不可用"));
    QCOMPARE(pillBat->property("state").toString(), QStringLiteral("muted"));
}

void TstMoreSetting::backupCardPresentAndReloadsPolicy()
{
    IniManager::instance()->setValue("Playback/AutoPauseFullscreen", false);
    IniManager::instance()->sync();

    MoreSetting dlg(nullptr, true);
    BackupPanel *backup = child<BackupPanel>(dlg, "backupPanel");
    QVERIFY(backup);
    PlaybackPolicyPanel *policy = dlg.findChild<PlaybackPolicyPanel *>("playbackPolicyPanel");
    QVERIFY(policy);
    QCheckBox *fs = child<QCheckBox>(*policy, "policyFullscreenCheck");
    QVERIFY(fs);
    QVERIFY(!fs->isChecked());

    QMap<QString, QString> incoming;
    incoming.insert(QStringLiteral("Playback/AutoPauseFullscreen"), QStringLiteral("true"));
    const QByteArray bytes = BackupCodec::buildBackup(
                incoming, BackupCodec::GroupPlayback,
                QDateTime::currentDateTime().toString(Qt::ISODate), QStringLiteral("2.1.7"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath(QStringLiteral("policy.fanta.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(bytes);
    f.close();

    QSignalSpy applied(backup, &BackupPanel::settingsApplied);
    QVERIFY(backup->beginImportFromFile(path));
    QCOMPARE(backup->currentPage(), BackupPanel::Page::Import);
    child<QPushButton>(*backup, "btnImportConfirm")->click();
    QCOMPARE(backup->currentPage(), BackupPanel::Page::Done);
    QCOMPARE(applied.count(), 1);
    QVERIFY(fs->isChecked());
}

int main(int argc, char **argv)
{
    Application app(argc, argv);
    TstMoreSetting tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "tst_moresetting.moc"
