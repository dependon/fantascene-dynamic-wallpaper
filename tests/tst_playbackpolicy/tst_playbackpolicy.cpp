#include <QtTest>
#include <QCoreApplication>
#include "playbackpolicy.h"

class TestPlaybackPolicy : public QObject
{
    Q_OBJECT

private:
    static PlaybackSettings fastSettings()
    {
        PlaybackSettings s;
        s.fullscreenEnterDelayMs = 400;
        s.fullscreenExitDelayMs = 1200;
        return s;
    }

    // 让全屏进入立即生效的辅助：0 延迟配置
    static PlaybackSettings zeroDelaySettings()
    {
        PlaybackSettings s = fastSettings();
        s.fullscreenEnterDelayMs = 0;
        s.fullscreenExitDelayMs = 0;
        return s;
    }

private slots:
    void defaultsPlayWhenNothingHappens()
    {
        PlaybackPolicy p;
        const PlaybackOutput out = p.evaluate(0);
        QVERIFY(out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::None);
        QCOMPARE(out.fpsLimit, 0);
        QVERIFY(!out.fullscreenEffective);
        QCOMPARE(p.pendingDeadline(), qint64(-1));
    }

    void reasonPrioritySuspendedFirst()
    {
        PlaybackPolicy p(zeroDelaySettings());
        p.setSuspended(true);
        p.setLocked(true);
        p.setUserPaused(true);
        p.setFullscreenRaw(true, true, 0);
        p.setBattery(true, true, 5);
        p.evaluate(10);
        QCOMPARE(p.output().reason, PauseReason::Suspended);
        QVERIFY(!p.output().shouldPlay);
    }

    void reasonPriorityLockedBeforeUser()
    {
        PlaybackPolicy p(zeroDelaySettings());
        p.setLocked(true);
        p.setUserPaused(true);
        p.evaluate(0);
        QCOMPARE(p.output().reason, PauseReason::Locked);
        // 取消锁屏后回落到 User，而不是自动恢复播放
        p.setLocked(false);
        QCOMPARE(p.evaluate(1).reason, PauseReason::User);
        QVERIFY(!p.output().shouldPlay);
    }

    void reasonPriorityUserBeforeFullscreen()
    {
        PlaybackPolicy p(zeroDelaySettings());
        p.setUserPaused(true);
        p.setFullscreenRaw(true, true, 0);
        p.evaluate(0);
        QCOMPARE(p.output().reason, PauseReason::User);
    }

    void reasonPriorityFullscreenBeforeLowBattery()
    {
        PlaybackSettings s = zeroDelaySettings();
        s.pauseOnBattery = true;
        PlaybackPolicy p(s);
        p.setBattery(true, true, 10);
        p.setFullscreenRaw(true, true, 0);
        p.evaluate(0);
        QCOMPARE(p.output().reason, PauseReason::Fullscreen);
        p.setFullscreenRaw(false, true, 0);
        p.evaluate(0);
        QCOMPARE(p.output().reason, PauseReason::LowBattery);
    }

    void enterDebounce399And400()
    {
        PlaybackPolicy p(fastSettings());
        p.setFullscreenRaw(true, true, 1000);
        QCOMPARE(p.pendingDeadline(), qint64(1400));
        PlaybackOutput out = p.evaluate(1399);
        QVERIFY(out.shouldPlay);
        QVERIFY(!out.fullscreenEffective);
        out = p.evaluate(1400);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::Fullscreen);
        QVERIFY(out.fullscreenEffective);
    }

    void exitDebounce1199And1200()
    {
        PlaybackPolicy p(fastSettings());
        p.setFullscreenRaw(true, true, 0);
        p.evaluate(400);
        QVERIFY(p.fullscreenEffective());
        p.setFullscreenRaw(false, true, 5000);
        QCOMPARE(p.pendingDeadline(), qint64(6200));
        PlaybackOutput out = p.evaluate(6199);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::Fullscreen);
        out = p.evaluate(6200);
        QVERIFY(out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::None);
        QVERIFY(!out.fullscreenEffective);
    }

    void quickToggleCancelsEnter()
    {
        PlaybackPolicy p(fastSettings());
        p.setFullscreenRaw(true, true, 0);
        p.setFullscreenRaw(false, true, 200);
        const PlaybackOutput out = p.evaluate(2000);
        QVERIFY(out.shouldPlay);
        QVERIFY(!out.fullscreenEffective);
        QCOMPARE(p.pendingDeadline(), qint64(-1));
    }

    void quickToggleCancelsExit()
    {
        PlaybackPolicy p(fastSettings());
        p.setFullscreenRaw(true, true, 0);
        p.evaluate(400);
        QVERIFY(!p.output().shouldPlay);
        p.setFullscreenRaw(false, true, 500);
        p.setFullscreenRaw(true, true, 900);
        QCOMPARE(p.pendingDeadline(), qint64(-1));
        const PlaybackOutput out = p.evaluate(3000);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::Fullscreen);
    }

    void altTabFlickerDoesNotToggle()
    {
        // 模拟 Alt-Tab 连续切 3 次、每次 300 ms 不足 400 ms 进入防抖
        PlaybackPolicy p(fastSettings());
        qint64 t = 0;
        for (int i = 0; i < 3; ++i) {
            p.setFullscreenRaw(true, true, t);
            QVERIFY(p.evaluate(t + 300).shouldPlay);
            p.setFullscreenRaw(false, true, t + 300);
            t += 600;
        }
        QVERIFY(p.evaluate(t).shouldPlay);
        QVERIFY(!p.fullscreenEffective());
    }

    void manualPauseNotResumedByFullscreenExit()
    {
        PlaybackPolicy p(fastSettings());
        p.setUserPaused(true);
        p.setFullscreenRaw(true, true, 0);
        p.evaluate(400);
        p.setFullscreenRaw(false, true, 500);
        const PlaybackOutput out = p.evaluate(2000);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::User);
    }

    void forcePlayWhileFullscreenOnlyThisSession()
    {
        PlaybackPolicy p(fastSettings());
        p.setFullscreenRaw(true, true, 0);
        p.evaluate(400);
        QCOMPARE(p.output().reason, PauseReason::Fullscreen);

        p.setForcePlayWhileFullscreen(true, 401);
        PlaybackOutput out = p.evaluate(401);
        QVERIFY(out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::None);
        QVERIFY(p.fullscreenEffective());

        // 离开全屏 → 标志清零
        p.setFullscreenRaw(false, true, 1000);
        p.evaluate(2200);
        QVERIFY(!p.fullscreenEffective());
        QVERIFY(!p.forcePlayWhileFullscreen());

        // 再次进入全屏 → 重新自动暂停
        p.setFullscreenRaw(true, true, 3000);
        out = p.evaluate(3400);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::Fullscreen);
    }

    void forceFlagClearedWhenEnteringFullscreen()
    {
        PlaybackPolicy p(fastSettings());
        p.setForcePlayWhileFullscreen(true, 0);
        p.evaluate(1);
        QVERIFY(!p.forcePlayWhileFullscreen());
        p.setFullscreenRaw(true, true, 10);
        const PlaybackOutput out = p.evaluate(410);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::Fullscreen);
    }

    void batteryFpsLimitWithoutPause()
    {
        PlaybackSettings s = fastSettings();
        s.batteryFpsLimit = 30;
        PlaybackPolicy p(s);
        p.setBattery(true, true, 80);
        const PlaybackOutput out = p.evaluate(0);
        QVERIFY(out.shouldPlay);
        QCOMPARE(out.fpsLimit, 30);
    }

    void batteryFpsLimitZeroDisables()
    {
        PlaybackSettings s = fastSettings();
        s.batteryFpsLimit = 0;
        PlaybackPolicy p(s);
        p.setBattery(true, true, 80);
        const PlaybackOutput out = p.evaluate(0);
        QVERIFY(out.shouldPlay);
        QCOMPARE(out.fpsLimit, 0);
    }

    void noBatteryIgnoresBatteryRules()
    {
        PlaybackSettings s = fastSettings();
        s.pauseOnBattery = true;
        s.lowBatteryPause = true;
        s.lowBatteryThreshold = 15;
        PlaybackPolicy p(s);
        p.setBattery(true, false, 5);
        const PlaybackOutput out = p.evaluate(0);
        QVERIFY(out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::None);
        QCOMPARE(out.fpsLimit, 0);
    }

    void lowBatteryPausesAtThresholdAndRecovers()
    {
        PlaybackSettings s = fastSettings();
        s.lowBatteryPause = true;
        s.lowBatteryThreshold = 15;
        PlaybackPolicy p(s);
        p.setBattery(true, true, 16);
        PlaybackOutput out = p.evaluate(0);
        QVERIFY(out.shouldPlay);
        QCOMPARE(out.fpsLimit, 30);

        p.setBattery(true, true, 15);
        out = p.evaluate(1);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::LowBattery);

        // 插电即恢复；若用户手动暂停，插电不自动播放
        p.setBattery(false, true, 15);
        QVERIFY(p.evaluate(2).shouldPlay);
        p.setUserPaused(true);
        p.setBattery(true, true, 10);
        p.setBattery(false, true, 30);
        out = p.evaluate(3);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::User);
    }

    void lowBatteryPauseDisabledByDefault()
    {
        PlaybackPolicy p(fastSettings());
        p.setBattery(true, true, 5);
        const PlaybackOutput out = p.evaluate(0);
        QVERIFY(out.shouldPlay);
        QCOMPARE(out.fpsLimit, 30);
    }

    void pauseOnBatteryPausesAndResumesOnAc()
    {
        PlaybackSettings s = fastSettings();
        s.pauseOnBattery = true;
        PlaybackPolicy p(s);
        p.setBattery(true, true, 90);
        PlaybackOutput out = p.evaluate(0);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::LowBattery);
        QCOMPARE(out.fpsLimit, 30);

        p.setBattery(false, true, 95);
        out = p.evaluate(1);
        QVERIFY(out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::None);
        QCOMPARE(out.fpsLimit, 0);
    }

    void lockPauseCanBeDisabled()
    {
        PlaybackSettings s = fastSettings();
        s.pauseOnLock = false;
        PlaybackPolicy p(s);
        p.setLocked(true);
        QVERIFY(p.evaluate(0).shouldPlay);
        QCOMPARE(p.output().reason, PauseReason::None);
    }

    void sleepPauseCanBeDisabled()
    {
        PlaybackSettings s = fastSettings();
        s.pauseOnSleep = false;
        PlaybackPolicy p(s);
        p.setSuspended(true);
        QVERIFY(p.evaluate(0).shouldPlay);
    }

    void lockAndSleepTogetherUsesSleep()
    {
        PlaybackPolicy p(fastSettings());
        p.setLocked(true);
        p.setSuspended(true);
        const PlaybackOutput out = p.evaluate(0);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::Suspended);
        // 唤醒但还没解锁 → 继续按锁屏暂停
        p.setSuspended(false);
        QCOMPARE(p.evaluate(1).reason, PauseReason::Locked);
        p.setLocked(false);
        QVERIFY(p.evaluate(2).shouldPlay);
    }

    void allAutomationDisabled()
    {
        PlaybackSettings s;
        s.autoPauseFullscreen = false;
        s.pauseOnLock = false;
        s.pauseOnSleep = false;
        s.lowBatteryPause = false;
        s.pauseOnBattery = false;
        s.batteryFpsLimit = 0;
        PlaybackPolicy p(s);
        p.setSuspended(true);
        p.setLocked(true);
        p.setBattery(true, true, 1);
        p.setFullscreenRaw(true, true, 0);
        const PlaybackOutput out = p.evaluate(10000);
        QVERIFY(out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::None);
        QCOMPARE(out.fpsLimit, 0);
        QVERIFY(!out.fullscreenEffective);
    }

    void appsOnlyIgnoresUnmatchedWindow()
    {
        PlaybackSettings s = fastSettings();
        s.autoPauseAppsOnly = true;
        PlaybackPolicy p(s);
        p.setFullscreenRaw(true, false, 0);
        PlaybackOutput out = p.evaluate(1000);
        QVERIFY(out.shouldPlay);
        QVERIFY(!out.fullscreenEffective);

        // 同一窗口随后被识别为名单内应用
        p.setFullscreenRaw(true, true, 1100);
        out = p.evaluate(1499);
        QVERIFY(out.shouldPlay);
        out = p.evaluate(1500);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::Fullscreen);
    }

    void settingsOffWhileFullscreenResumesImmediately()
    {
        PlaybackPolicy p(zeroDelaySettings());
        p.setFullscreenRaw(true, true, 0);
        QVERIFY(!p.evaluate(0).shouldPlay);
        PlaybackSettings s = zeroDelaySettings();
        s.autoPauseFullscreen = false;
        p.setSettings(s);
        const PlaybackOutput out = p.evaluate(1);
        QVERIFY(out.shouldPlay);
        QVERIFY(!out.fullscreenEffective);
    }

    void settingsOnWhileFullscreenTakesEffectImmediately()
    {
        PlaybackSettings off = zeroDelaySettings();
        off.autoPauseFullscreen = false;
        PlaybackPolicy p(off);
        p.setFullscreenRaw(true, true, 0);
        QVERIFY(p.evaluate(0).shouldPlay);
        p.setSettings(zeroDelaySettings());
        const PlaybackOutput out = p.evaluate(1);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::Fullscreen);
    }

    void stoppedStateSuppressesPlayback()
    {
        PlaybackPolicy p(fastSettings());
        p.setStopped(true);
        const PlaybackOutput out = p.evaluate(0);
        QVERIFY(!out.shouldPlay);
        QCOMPARE(out.reason, PauseReason::None);
        p.setStopped(false);
        QVERIFY(p.evaluate(1).shouldPlay);
    }

    void normalizationRules()
    {
        QCOMPARE(normalizeFpsLimit(-5), 0);
        QCOMPARE(normalizeFpsLimit(0), 0);
        QCOMPARE(normalizeFpsLimit(1), 15);
        QCOMPARE(normalizeFpsLimit(15), 15);
        QCOMPARE(normalizeFpsLimit(19), 15);
        QCOMPARE(normalizeFpsLimit(20), 24);
        QCOMPARE(normalizeFpsLimit(24), 24);
        QCOMPARE(normalizeFpsLimit(27), 24);
        QCOMPARE(normalizeFpsLimit(28), 30);
        QCOMPARE(normalizeFpsLimit(999), 30);

        QCOMPARE(normalizeLowBatteryThreshold(0), 5);
        QCOMPARE(normalizeLowBatteryThreshold(100), 50);
        QCOMPARE(normalizeLowBatteryThreshold(15), 15);

        PlaybackSettings s;
        s.fullscreenEnterDelayMs = -100;
        s.fullscreenExitDelayMs = 99999;
        s.resumeWatchdogMs = 1;
        s.batteryFpsLimit = 999;
        const PlaybackSettings n = normalizedSettings(s);
        QCOMPARE(n.fullscreenEnterDelayMs, 0);
        QCOMPARE(n.fullscreenExitDelayMs, 5000);
        QCOMPARE(n.resumeWatchdogMs, 200);
        QCOMPARE(n.batteryFpsLimit, 30);
    }

    void pendingDeadlineTracksDebounce()
    {
        PlaybackPolicy p(fastSettings());
        QCOMPARE(p.pendingDeadline(), qint64(-1));
        p.setFullscreenRaw(true, true, 100);
        QCOMPARE(p.pendingDeadline(), qint64(500));
        p.evaluate(500);
        QVERIFY(p.fullscreenEffective());
        QCOMPARE(p.pendingDeadline(), qint64(-1));
        p.setFullscreenRaw(false, true, 700);
        QCOMPARE(p.pendingDeadline(), qint64(1900));
        p.evaluate(1900);
        QCOMPARE(p.pendingDeadline(), qint64(-1));
    }

    void pauseReasonKeys()
    {
        QCOMPARE(pauseReasonKey(PauseReason::None), QStringLiteral("none"));
        QCOMPARE(pauseReasonKey(PauseReason::Suspended), QStringLiteral("suspended"));
        QCOMPARE(pauseReasonKey(PauseReason::Locked), QStringLiteral("locked"));
        QCOMPARE(pauseReasonKey(PauseReason::User), QStringLiteral("user"));
        QCOMPARE(pauseReasonKey(PauseReason::Fullscreen), QStringLiteral("fullscreen"));
        QCOMPARE(pauseReasonKey(PauseReason::LowBattery), QStringLiteral("lowbattery"));
    }

    void outputEquality()
    {
        PlaybackOutput a;
        PlaybackOutput b;
        QVERIFY(a == b);
        b.fpsLimit = 30;
        QVERIFY(a != b);
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestPlaybackPolicy tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_playbackpolicy.moc"
