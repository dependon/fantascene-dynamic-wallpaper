/*
 * tst_policystatus - 播放策略状态胶囊纯函数单元测试
 *
 * 覆盖：三张卡片（全屏自动暂停 / 电池省电 / 锁屏与休眠）的胶囊文案与色调，
 *       含关闭、后端不支持、全屏应用名单、插电/电池/低电量、锁屏/休眠等分支。
 */
#include <QtTest>
#include "runtime/policystatus.h"
#include "runtime/presencestatus.h"
#include "runtime/playbackpolicy.h"

using PolicyStatus::Pill;
using PolicyStatus::Tone;

static QString toneOf(const Pill &pill)
{
    return PolicyStatus::toneName(pill.tone);
}

class TstPolicyStatus : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void toneNames();
    void fullscreenPill_data();
    void fullscreenPill();
    void batteryPill_data();
    void batteryPill();
    void lockSleepPill_data();
    void lockSleepPill();
};

void TstPolicyStatus::toneNames()
{
    QCOMPARE(PolicyStatus::toneName(Tone::Ok), QStringLiteral("ok"));
    QCOMPARE(PolicyStatus::toneName(Tone::Warn), QStringLiteral("warn"));
    QCOMPARE(PolicyStatus::toneName(Tone::Off), QStringLiteral("off"));
    QCOMPARE(PolicyStatus::toneName(Tone::Muted), QStringLiteral("muted"));
}

void TstPolicyStatus::fullscreenPill_data()
{
    QTest::addColumn<bool>("enabled");
    QTest::addColumn<bool>("supported");
    QTest::addColumn<bool>("active");
    QTest::addColumn<QString>("app");
    QTest::addColumn<bool>("appsOnly");
    QTest::addColumn<QString>("backend");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("tone");

    QTest::newRow("disabled") << false << true << true << "Steam" << false << "X11"
                              << QStringLiteral("已关闭") << "off";
    QTest::newRow("unsupported") << true << false << false << "" << false << ""
                                 << QStringLiteral("已启用 · 当前会话不支持自动检测") << "warn";
    QTest::newRow("idle-x11") << true << true << false << "" << false << "X11"
                              << QStringLiteral("已启用 · X11 检测可用") << "ok";
    QTest::newRow("idle-default-backend") << true << true << false << "" << false << ""
                                          << QStringLiteral("已启用 · X11 检测可用") << "ok";
    QTest::newRow("pausing-with-app") << true << true << true << "Steam" << false << "X11"
                                      << QStringLiteral("正在暂停 · 全屏应用：Steam") << "warn";
    QTest::newRow("pausing-unknown-app") << true << true << true << "" << false << "X11"
                                         << QStringLiteral("正在暂停 · 全屏应用：未知应用") << "warn";
    QTest::newRow("apps-only-match") << true << true << true << "腾讯会议" << true << "X11"
                                     << QStringLiteral("正在暂停 · 全屏应用：腾讯会议") << "warn";
    QTest::newRow("apps-only-mismatch") << true << true << true << "firefox" << true << "X11"
                                        << QStringLiteral("已启用 · 检测到全屏应用：firefox（不在名单，未暂停）")
                                        << "ok";
}

void TstPolicyStatus::fullscreenPill()
{
    QFETCH(bool, enabled);
    QFETCH(bool, supported);
    QFETCH(bool, active);
    QFETCH(QString, app);
    QFETCH(bool, appsOnly);
    QFETCH(QString, backend);
    QFETCH(QString, text);
    QFETCH(QString, tone);

    PlaybackSettings settings;
    settings.autoPauseFullscreen = enabled;
    settings.autoPauseAppsOnly = appsOnly;

    PresenceStatus presence;
    presence.fullscreenSupported = supported;
    presence.fullscreenBackend = backend;
    presence.fullscreenActive = active;
    presence.fullscreenApp = app;

    const Pill pill = PolicyStatus::fullscreenPill(settings, presence);
    QCOMPARE(pill.text, text);
    QCOMPARE(toneOf(pill), tone);
}

void TstPolicyStatus::batteryPill_data()
{
    QTest::addColumn<int>("fps");
    QTest::addColumn<bool>("pauseOnBattery");
    QTest::addColumn<bool>("lowPause");
    QTest::addColumn<int>("threshold");
    QTest::addColumn<bool>("detected");
    QTest::addColumn<bool>("onBattery");
    QTest::addColumn<int>("percent");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("tone");

    QTest::newRow("no-battery") << 30 << false << false << 15 << false << false << -1
                                << QStringLiteral("未检测到电池，此功能不可用") << "muted";
    QTest::newRow("disabled") << 0 << false << false << 15 << true << true << 38
                              << QStringLiteral("已关闭") << "off";
    QTest::newRow("on-ac") << 30 << false << false << 15 << true << false << 80
                           << QStringLiteral("已启用 · 当前插电中") << "ok";
    QTest::newRow("on-battery-30") << 30 << false << false << 15 << true << true << 38
                                   << QStringLiteral("当前：电池供电 38% · 已降至 30 fps") << "warn";
    QTest::newRow("on-battery-15") << 15 << false << false << 15 << true << true << 38
                                   << QStringLiteral("当前：电池供电 38% · 已降至 15 fps") << "warn";
    QTest::newRow("on-battery-unknown-percent") << 30 << false << false << 15 << true << true << -1
                                                << QStringLiteral("当前：电池供电 · 已降至 30 fps") << "warn";
    QTest::newRow("pause-on-battery") << 0 << true << false << 15 << true << true << 38
                                      << QStringLiteral("当前：电池供电 38% · 已暂停播放") << "warn";
    QTest::newRow("pause-on-battery-ac") << 0 << true << false << 15 << true << false << 80
                                         << QStringLiteral("已启用 · 当前插电中") << "ok";
    QTest::newRow("low-battery-pause") << 30 << false << true << 15 << true << true << 12
                                       << QStringLiteral("当前：电池供电 12% · 低电量已暂停") << "warn";
    QTest::newRow("low-battery-boundary") << 30 << false << true << 15 << true << true << 15
                                          << QStringLiteral("当前：电池供电 15% · 低电量已暂停") << "warn";
    QTest::newRow("low-battery-above") << 30 << false << true << 15 << true << true << 16
                                       << QStringLiteral("当前：电池供电 16% · 已降至 30 fps") << "warn";
    QTest::newRow("low-battery-disabled") << 30 << false << false << 15 << true << true << 5
                                          << QStringLiteral("当前：电池供电 5% · 已降至 30 fps") << "warn";
    QTest::newRow("low-battery-unknown-percent") << 30 << false << true << 15 << true << true << -1
                                                 << QStringLiteral("当前：电池供电 · 已降至 30 fps") << "warn";
    QTest::newRow("pause-with-fps-normalized") << 30 << true << false << 15 << true << true << 38
                                               << QStringLiteral("当前：电池供电 38% · 已暂停播放") << "warn";
}

void TstPolicyStatus::batteryPill()
{
    QFETCH(int, fps);
    QFETCH(bool, pauseOnBattery);
    QFETCH(bool, lowPause);
    QFETCH(int, threshold);
    QFETCH(bool, detected);
    QFETCH(bool, onBattery);
    QFETCH(int, percent);
    QFETCH(QString, text);
    QFETCH(QString, tone);

    PlaybackSettings settings;
    settings.batteryFpsLimit = fps;
    settings.pauseOnBattery = pauseOnBattery;
    settings.lowBatteryPause = lowPause;
    settings.lowBatteryThreshold = threshold;

    PresenceStatus presence;
    presence.batteryDetected = detected;
    presence.onBattery = onBattery;
    presence.batteryPercent = percent;

    const Pill pill = PolicyStatus::batteryPill(settings, presence);
    QCOMPARE(pill.text, text);
    QCOMPARE(toneOf(pill), tone);
}

void TstPolicyStatus::lockSleepPill_data()
{
    QTest::addColumn<bool>("pauseOnLock");
    QTest::addColumn<bool>("pauseOnSleep");
    QTest::addColumn<bool>("locked");
    QTest::addColumn<bool>("sleeping");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("tone");

    QTest::newRow("disabled") << false << false << true << true
                              << QStringLiteral("已关闭") << "off";
    QTest::newRow("both-idle") << true << true << false << false
                               << QStringLiteral("已启用 · 锁屏时暂停 · 休眠时停止并恢复") << "ok";
    QTest::newRow("locked") << true << true << true << false
                            << QStringLiteral("已暂停 · 屏幕已锁定") << "warn";
    QTest::newRow("sleeping") << true << true << false << true
                              << QStringLiteral("已暂停 · 系统休眠中") << "warn";
    QTest::newRow("locked-wins-over-sleep") << true << true << true << true
                                            << QStringLiteral("已暂停 · 屏幕已锁定") << "warn";
    QTest::newRow("lock-only") << true << false << false << true
                               << QStringLiteral("已启用 · 锁屏时暂停") << "ok";
    QTest::newRow("lock-only-sleeping-ignored") << true << false << false << true
                                                << QStringLiteral("已启用 · 锁屏时暂停") << "ok";
    QTest::newRow("sleep-only") << false << true << true << false
                                << QStringLiteral("已启用 · 休眠时停止并恢复") << "ok";
    QTest::newRow("sleep-only-locked-ignored") << false << true << true << false
                                               << QStringLiteral("已启用 · 休眠时停止并恢复") << "ok";
    QTest::newRow("sleep-only-sleeping") << false << true << true << true
                                         << QStringLiteral("已暂停 · 系统休眠中") << "warn";
}

void TstPolicyStatus::lockSleepPill()
{
    QFETCH(bool, pauseOnLock);
    QFETCH(bool, pauseOnSleep);
    QFETCH(bool, locked);
    QFETCH(bool, sleeping);
    QFETCH(QString, text);
    QFETCH(QString, tone);

    PlaybackSettings settings;
    settings.pauseOnLock = pauseOnLock;
    settings.pauseOnSleep = pauseOnSleep;

    PresenceStatus presence;
    presence.locked = locked;
    presence.sleeping = sleeping;

    const Pill pill = PolicyStatus::lockSleepPill(settings, presence);
    QCOMPARE(pill.text, text);
    QCOMPARE(toneOf(pill), tone);
}

QTEST_GUILESS_MAIN(TstPolicyStatus)
#include "tst_policystatus.moc"
