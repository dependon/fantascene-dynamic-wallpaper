#include <QtTest>
#include <QCoreApplication>
#include <QSignalSpy>
#include <QStringList>
#include "playbackcontroller.h"
#include "playbacksettings.h"
#include "ini/inimanager.h"

class FakeRenderer : public PlaybackRenderer
{
public:
    QStringList log;
    bool fpsOk = true;
    bool reloadOk = true;
    bool seekOk = true;
    double positionValue = 42.5;
    int reloadCalls = 0;
    int reloadCallsWithHwdecDisabled = 0;

    void play() override { log << QStringLiteral("play"); }
    void pause() override { log << QStringLiteral("pause"); }
    void stop() override { log << QStringLiteral("stop"); }
    bool setFpsLimit(int fps) override
    {
        log << QStringLiteral("fps:%1").arg(fps);
        return fpsOk;
    }
    double position() const override { return positionValue; }
    bool reload(bool disableHardwareDecoding) override
    {
        ++reloadCalls;
        if (disableHardwareDecoding)
            ++reloadCallsWithHwdecDisabled;
        log << QStringLiteral("reload:%1").arg(disableHardwareDecoding ? 1 : 0);
        return reloadOk;
    }
    bool seek(double seconds) override
    {
        log << QStringLiteral("seek:%1").arg(seconds);
        return seekOk;
    }
    void showStaticFallback(const QString &path) override
    {
        log << QStringLiteral("static:") + path;
    }
    void clearStaticFallback() override { log << QStringLiteral("clearStatic"); }

    int count(const QString &entry) const { return log.count(entry); }
};

struct Fixture {
    FakeRenderer renderer;
    PlaybackController controller{ &renderer };
    qint64 fakeNow = 0;

    Fixture()
    {
        controller.setTimeSource([this]() { return fakeNow; });
        controller.setWakeResumeDelayMs(0);
    }
};

class TestPlaybackController : public QObject
{
    Q_OBJECT

private:
    static PlaybackSettings basicSettings()
    {
        PlaybackSettings s;
        s.fullscreenEnterDelayMs = 400;
        s.fullscreenExitDelayMs = 1200;
        return s;
    }

private slots:
    void initialStateIsStopped()
    {
        Fixture f;
        QVERIFY(f.renderer.log.isEmpty());
        QCOMPARE(f.controller.state(), PlaybackState::Stopped);
        QCOMPARE(f.controller.pauseReason(), PauseReason::None);
        QCOMPARE(f.controller.stateKey(), QStringLiteral("stopped"));
    }

    void requestPlayStartsPlayback()
    {
        Fixture f;
        f.controller.requestPlay();
        QCOMPARE(f.renderer.log, QStringList() << "play");
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
        QCOMPARE(f.controller.stateKey(), QStringLiteral("playing"));
    }

    void requestPauseIsManual()
    {
        Fixture f;
        f.controller.requestPlay();
        f.renderer.log.clear();
        f.controller.requestPause();
        QCOMPARE(f.renderer.log, QStringList() << "pause");
        QCOMPARE(f.controller.state(), PlaybackState::Paused);
        QCOMPARE(f.controller.pauseReason(), PauseReason::User);
        QCOMPARE(f.controller.stateKey(), QStringLiteral("paused:user"));

        f.renderer.log.clear();
        f.controller.evaluateNow();
        f.controller.evaluateNow();
        QVERIFY(f.renderer.log.isEmpty());

        f.controller.requestPlay();
        QCOMPARE(f.renderer.log, QStringList() << "play");
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
    }

    void requestStopStopsOnce()
    {
        Fixture f;
        f.controller.requestPlay();
        f.renderer.log.clear();
        f.controller.requestStop();
        QCOMPARE(f.renderer.log, QStringList() << "stop");
        QCOMPARE(f.controller.state(), PlaybackState::Stopped);
        f.controller.evaluateNow();
        QCOMPARE(f.renderer.log, QStringList() << "stop");
    }

    void fullscreenPausesAfterDebounceAndResumes()
    {
        Fixture f;
        f.controller.requestPlay();
        f.renderer.log.clear();

        f.fakeNow = 1000;
        f.controller.setFullscreen(true, QStringLiteral("Steam"));
        QVERIFY(!f.renderer.log.contains("pause"));
        QCOMPARE(f.controller.state(), PlaybackState::Playing);

        f.fakeNow = 1399;
        f.controller.evaluateNow();
        QVERIFY(!f.renderer.log.contains("pause"));

        f.fakeNow = 1400;
        f.controller.evaluateNow();
        QVERIFY(f.renderer.log.contains("pause"));
        QCOMPARE(f.controller.state(), PlaybackState::Paused);
        QCOMPARE(f.controller.pauseReason(), PauseReason::Fullscreen);
        QVERIFY(f.controller.fullscreenPaused());

        f.renderer.log.clear();
        f.fakeNow = 5000;
        f.controller.setFullscreen(false, QString());
        f.fakeNow = 6199;
        f.controller.evaluateNow();
        QVERIFY(!f.renderer.log.contains("play"));
        QCOMPARE(f.controller.state(), PlaybackState::Paused);

        f.fakeNow = 6200;
        f.controller.evaluateNow();
        QVERIFY(f.renderer.log.contains("play"));
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
        QVERIFY(!f.controller.fullscreenPaused());
    }

    void manualPauseNotOverriddenByFullscreen()
    {
        Fixture f;
        f.controller.requestPlay();
        f.controller.requestPause();
        f.renderer.log.clear();

        f.fakeNow = 1000;
        f.controller.setFullscreen(true, QStringLiteral("Zoom"));
        f.fakeNow = 1400;
        f.controller.evaluateNow();
        QCOMPARE(f.controller.state(), PlaybackState::Paused);
        QCOMPARE(f.controller.pauseReason(), PauseReason::User);

        f.fakeNow = 1500;
        f.controller.setFullscreen(false, QString());
        f.fakeNow = 3000;
        f.controller.evaluateNow();
        QVERIFY(!f.renderer.log.contains("play"));
        QCOMPARE(f.controller.pauseReason(), PauseReason::User);
    }

    void forcePlayWhileFullscreenOnlyThisTime()
    {
        Fixture f;
        f.controller.requestPlay();
        QVERIFY(f.controller.fullscreenPaused() == false);
        f.fakeNow = 0;
        f.controller.setFullscreen(true, QStringLiteral("Steam"));
        f.fakeNow = 400;
        f.controller.evaluateNow();
        QCOMPARE(f.controller.pauseReason(), PauseReason::Fullscreen);
        QVERIFY(f.controller.fullscreenPaused());

        f.renderer.log.clear();
        f.controller.requestPlay();
        QVERIFY(f.renderer.log.contains("play"));
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
        QVERIFY(!f.controller.fullscreenPaused());

        f.renderer.log.clear();
        f.fakeNow = 1000;
        f.controller.setFullscreen(false, QString());
        f.fakeNow = 2200;
        f.controller.evaluateNow();
        QCOMPARE(f.controller.state(), PlaybackState::Playing);

        // 再次进入全屏 → 重新自动暂停
        f.fakeNow = 3000;
        f.controller.setFullscreen(true, QStringLiteral("Steam"));
        f.fakeNow = 3400;
        f.controller.evaluateNow();
        QCOMPARE(f.controller.pauseReason(), PauseReason::Fullscreen);
        QVERIFY(f.renderer.log.contains("pause"));
    }

    void duplicateStatesDoNotRepeatRendererCalls()
    {
        Fixture f;
        f.controller.requestPlay();
        QCOMPARE(f.renderer.count("play"), 1);
        for (int i = 0; i < 5; ++i)
            f.controller.evaluateNow();
        QCOMPARE(f.renderer.count("play"), 1);

        f.controller.requestPause();
        QCOMPARE(f.renderer.count("pause"), 1);
        for (int i = 0; i < 5; ++i)
            f.controller.evaluateNow();
        QCOMPARE(f.renderer.count("pause"), 1);
    }

    void batteryFpsAppliedAndRestored()
    {
        Fixture f;
        f.controller.requestPlay();
        QSignalSpy fpsSpy(&f.controller, &PlaybackController::fpsLimitChanged);
        f.controller.setBattery(true, true, 80);
        QVERIFY(f.renderer.log.contains("fps:30"));
        QCOMPARE(f.controller.fpsLimit(), 30);
        QCOMPARE(f.controller.state(), PlaybackState::Playing);

        f.renderer.log.clear();
        f.controller.setBattery(true, true, 75);
        f.controller.evaluateNow();
        QVERIFY(!f.renderer.log.contains("fps:30"));
        QCOMPARE(f.renderer.count("fps:30"), 0);

        f.controller.setBattery(false, true, 90);
        QVERIFY(f.renderer.log.contains("fps:0"));
        QCOMPARE(f.controller.fpsLimit(), 0);
        QCOMPARE(fpsSpy.count(), 2);
        QCOMPARE(fpsSpy.at(0).at(0).toInt(), 30);
        QCOMPARE(fpsSpy.at(1).at(0).toInt(), 0);
    }

    void fpsRejectedWarnsOnlyOnce()
    {
        Fixture f;
        f.renderer.fpsOk = false;
        QStringList messages;
        connect(&f.controller, &PlaybackController::statusMessage, this,
                [&messages](const QString &m) { messages << m; });
        f.controller.requestPlay();
        f.controller.setBattery(true, true, 80);
        QVERIFY(f.renderer.log.contains("fps:30"));
        QCOMPARE(messages.size(), 1);
        QVERIFY(messages.first().contains(QStringLiteral("不支持降帧")));
        QVERIFY(f.controller.fpsFilterUnsupported());

        const int calls = f.renderer.count("fps:30");
        for (int i = 0; i < 4; ++i)
            f.controller.evaluateNow();
        QCOMPARE(f.renderer.count("fps:30"), calls);
        QCOMPARE(messages.size(), 1);

        // 插电取消滤镜，再拔电：会再尝试一次但不再重复提示
        f.controller.setBattery(false, true, 80);
        QVERIFY(f.renderer.log.contains("fps:0"));
        QVERIFY(!f.controller.fpsFilterUnsupported());
        f.controller.setBattery(true, true, 70);
        QCOMPARE(f.renderer.count("fps:30"), calls + 1);
        QCOMPARE(messages.size(), 1);
    }

    void lowBatteryPauseAndManualPriority()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        s.lowBatteryPause = true;
        s.lowBatteryThreshold = 15;
        s.batteryFpsLimit = 30;
        f.controller.setSettings(s);
        f.controller.requestPlay();

        f.controller.setBattery(true, true, 15);
        QCOMPARE(f.controller.state(), PlaybackState::Paused);
        QCOMPARE(f.controller.pauseReason(), PauseReason::LowBattery);
        QVERIFY(f.renderer.log.contains("pause"));
        QVERIFY(f.renderer.log.contains("fps:30"));

        f.renderer.log.clear();
        f.controller.setBattery(false, true, 20);
        QVERIFY(f.renderer.log.contains("play"));
        QCOMPARE(f.controller.state(), PlaybackState::Playing);

        // 手动暂停后插电/断电不自动播放
        f.controller.requestPause();
        f.renderer.log.clear();
        f.controller.setBattery(true, true, 10);
        f.controller.setBattery(false, true, 50);
        QVERIFY(!f.renderer.log.contains("play"));
        QCOMPARE(f.controller.pauseReason(), PauseReason::User);
    }

    void lockPausesAndUnlockResumes()
    {
        Fixture f;
        f.controller.requestPlay();
        f.renderer.log.clear();
        f.controller.setLocked(true);
        QCOMPARE(f.controller.state(), PlaybackState::Paused);
        QCOMPARE(f.controller.pauseReason(), PauseReason::Locked);
        QVERIFY(f.renderer.log.contains("pause"));
        f.renderer.log.clear();
        f.controller.setLocked(false);
        QVERIFY(f.renderer.log.contains("play"));
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
    }

    void appsOnlyFullscreenRequiresMatch()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        s.autoPauseAppsOnly = true;
        f.controller.setSettings(s);
        f.controller.requestPlay();

        f.fakeNow = 0;
        f.controller.setFullscreen(true, QStringLiteral("firefox"));
        f.fakeNow = 400;
        f.controller.evaluateNow();
        QCOMPARE(f.controller.state(), PlaybackState::Playing);

        f.fakeNow = 500;
        f.controller.setFullscreen(true, QStringLiteral("Zoom"));
        f.fakeNow = 899;
        f.controller.evaluateNow();
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
        f.fakeNow = 900;
        f.controller.evaluateNow();
        QCOMPARE(f.controller.pauseReason(), PauseReason::Fullscreen);
    }

    void settingsDisableFullscreenResumesImmediately()
    {
        Fixture f;
        f.controller.requestPlay();
        f.fakeNow = 0;
        f.controller.setFullscreen(true, QStringLiteral("Steam"));
        f.fakeNow = 400;
        f.controller.evaluateNow();
        QCOMPARE(f.controller.state(), PlaybackState::Paused);

        f.renderer.log.clear();
        PlaybackSettings s = basicSettings();
        s.autoPauseFullscreen = false;
        f.controller.setSettings(s);
        QVERIFY(f.renderer.log.contains("play"));
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
    }

    void sleepStopsDecoderAndWakeRecovers()
    {
        Fixture f;
        f.controller.setFilePath(QStringLiteral("/tmp/test.mp4"));
        f.controller.requestPlay();
        f.renderer.positionValue = 42.5;
        f.renderer.log.clear();

        f.controller.setSleeping(true);
        QVERIFY(f.renderer.log.contains("pause"));
        QVERIFY(f.renderer.log.contains("stop"));
        QCOMPARE(f.controller.state(), PlaybackState::Paused);
        QCOMPARE(f.controller.pauseReason(), PauseReason::Suspended);
        QCOMPARE(f.controller.stateKey(), QStringLiteral("paused:suspended"));

        f.renderer.log.clear();
        QSignalSpy fadeSpy(&f.controller, &PlaybackController::resumeFadeInRequested);
        f.controller.setSleeping(false);
        QVERIFY(f.renderer.log.contains("reload:0"));
        QVERIFY(f.renderer.log.contains("seek:42.5"));
        QVERIFY(f.renderer.log.contains("play"));
        QVERIFY(f.controller.resumeRecovering());
        QCOMPARE(f.controller.state(), PlaybackState::Paused);

        f.controller.onFrameRendered();
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
        QVERIFY(!f.controller.resumeRecovering());
        QCOMPARE(fadeSpy.count(), 1);
    }

    void sleepResumeWithoutFadeIn()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        s.resumeFadeIn = false;
        s.resumeWatchdogMs = 300;
        f.controller.setSettings(s);
        f.controller.requestPlay();
        f.controller.setSleeping(true);
        f.controller.setSleeping(false);
        QSignalSpy fadeSpy(&f.controller, &PlaybackController::resumeFadeInRequested);
        f.controller.onFrameRendered();
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
        QTest::qWait(350);
        QCOMPARE(fadeSpy.count(), 0);
    }

    void sleepDisabledKeepsPlaying()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        s.pauseOnSleep = false;
        f.controller.setSettings(s);
        f.controller.requestPlay();
        f.renderer.log.clear();
        f.controller.setSleeping(true);
        QVERIFY(!f.renderer.log.contains("stop"));
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
        f.controller.setSleeping(false);
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
    }

    void wakeWatchdogRetriesWithoutHwdecThenStaticFallback()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        s.resumeWatchdogMs = 200;
        s.staticFallback = true;
        f.controller.setSettings(s);
        f.controller.setFilePath(QStringLiteral("/tmp/wake.mp4"));
        f.controller.requestPlay();
        f.renderer.positionValue = 12.25;
        f.controller.setSleeping(true);
        f.renderer.log.clear();

        QSignalSpy staticSpy(&f.controller, &PlaybackController::staticFallbackChanged);
        QStringList messages;
        connect(&f.controller, &PlaybackController::statusMessage, this,
                [&messages](const QString &m) { messages << m; });

        f.controller.setSleeping(false);
        QCOMPARE(f.renderer.count("reload:0"), 1);
        QTRY_VERIFY_WITH_TIMEOUT(f.controller.state() == PlaybackState::StaticFallback, 3000);

        QCOMPARE(f.renderer.count("reload:0"), 1);
        QCOMPARE(f.renderer.count("reload:1"), 1);
        QCOMPARE(f.renderer.count("static:/tmp/wake.mp4"), 1);
        QCOMPARE(f.renderer.count("seek:12.25"), 2);
        QCOMPARE(f.renderer.count("play"), 2);
        QCOMPARE(f.controller.stateKey(), QStringLiteral("static"));
        QCOMPARE(f.controller.pauseReason(), PauseReason::DecodeError);
        QCOMPARE(staticSpy.count(), 1);
        QCOMPARE(messages.size(), 1);
    }

    void wakeRecoveredBeforeTimeoutNoHardwareRetry()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        s.resumeWatchdogMs = 250;
        f.controller.setSettings(s);
        f.controller.setFilePath(QStringLiteral("/tmp/wake.mp4"));
        f.controller.requestPlay();
        f.controller.setSleeping(true);
        f.renderer.log.clear();
        f.controller.setSleeping(false);
        QCOMPARE(f.renderer.count("reload:0"), 1);
        f.controller.onFrameRendered();
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
        QTest::qWait(350);
        QCOMPARE(f.renderer.count("reload:1"), 0);
        QVERIFY(!f.renderer.log.contains("static:/tmp/wake.mp4"));
    }

    void decodeErrorRetriesThenFallsBackOnlyOnce()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        s.staticFallback = true;
        f.controller.setSettings(s);
        f.controller.setDecodeRetryDelays({ 0, 0, 0 });
        f.controller.setFilePath(QStringLiteral("/tmp/bad.mp4"));
        f.controller.requestPlay();
        f.renderer.log.clear();
        QStringList messages;
        connect(&f.controller, &PlaybackController::statusMessage, this,
                [&messages](const QString &m) { messages << m; });
        QSignalSpy staticSpy(&f.controller, &PlaybackController::staticFallbackChanged);

        for (int i = 0; i < 4; ++i) {
            f.controller.onDecodeError();
            if (i < 3)
                QCOMPARE(f.controller.state(), PlaybackState::Playing);
        }
        QCOMPARE(f.renderer.count("reload:0"), 3);
        QCOMPARE(f.renderer.count("static:/tmp/bad.mp4"), 1);
        QCOMPARE(f.controller.state(), PlaybackState::StaticFallback);
        QCOMPARE(f.controller.pauseReason(), PauseReason::DecodeError);
        QCOMPARE(messages.size(), 1);
        QCOMPARE(staticSpy.count(), 1);

        // 静态兜底后重复错误不再重试、不再刷提示
        f.renderer.log.clear();
        f.controller.onDecodeError();
        f.controller.onDecodeError();
        QVERIFY(f.renderer.log.isEmpty());
        QCOMPARE(messages.size(), 1);
        QCOMPARE(staticSpy.count(), 1);
    }

    void decodeFailureFallsBackImmediatelyWhenReloadFails()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        s.staticFallback = true;
        f.controller.setSettings(s);
        f.controller.setDecodeRetryDelays({ 0, 0, 0 });
        f.renderer.reloadOk = false;
        f.controller.setFilePath(QStringLiteral("/tmp/bad.mp4"));
        f.controller.requestPlay();
        f.renderer.log.clear();
        f.controller.onDecodeError();
        QCOMPARE(f.renderer.reloadCalls, 3);
        QCOMPARE(f.renderer.reloadCallsWithHwdecDisabled, 0);
        QCOMPARE(f.renderer.count("static:/tmp/bad.mp4"), 1);
        QCOMPARE(f.controller.state(), PlaybackState::StaticFallback);
    }

    void staticFallbackDisabledMarksDecodeError()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        s.staticFallback = false;
        f.controller.setSettings(s);
        f.controller.setDecodeRetryDelays({ 0 });
        f.controller.setFilePath(QStringLiteral("/tmp/bad.mp4"));
        f.controller.requestPlay();
        f.renderer.log.clear();

        f.controller.onDecodeError();
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
        f.controller.onDecodeError();
        QCOMPARE(f.controller.state(), PlaybackState::Paused);
        QCOMPARE(f.controller.pauseReason(), PauseReason::DecodeError);
        QCOMPARE(f.controller.stateKey(), QStringLiteral("paused:decodeerror"));
        QVERIFY(!f.renderer.log.contains("static:/tmp/bad.mp4"));
        QCOMPARE(f.renderer.reloadCalls, 1);
        // 失败态下不重复触发重试
        f.controller.onDecodeError();
        QCOMPARE(f.renderer.reloadCalls, 1);
    }

    void requestPlayClearsStaticFallback()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        s.staticFallback = true;
        f.controller.setSettings(s);
        f.controller.setDecodeRetryDelays({ 0 });
        f.controller.setFilePath(QStringLiteral("/tmp/bad.mp4"));
        f.controller.requestPlay();
        f.renderer.reloadOk = false;
        f.controller.onDecodeError();
        f.controller.onDecodeError();
        QCOMPARE(f.controller.state(), PlaybackState::StaticFallback);

        f.renderer.log.clear();
        QSignalSpy staticSpy(&f.controller, &PlaybackController::staticFallbackChanged);
        f.controller.requestPlay();
        QVERIFY(f.renderer.log.contains("clearStatic"));
        QVERIFY(f.renderer.log.contains("play"));
        QVERIFY(!f.controller.staticFallbackActive());
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
        QCOMPARE(staticSpy.count(), 1);
        QCOMPARE(staticSpy.at(0).at(0).toBool(), false);
    }

    void sourceChangeClearsStaticFallback()
    {
        Fixture f;
        PlaybackSettings s = basicSettings();
        f.controller.setSettings(s);
        f.controller.setDecodeRetryDelays({ 0 });
        f.controller.setFilePath(QStringLiteral("/tmp/bad.mp4"));
        f.controller.requestPlay();
        f.renderer.reloadOk = false;
        f.controller.onDecodeError();
        f.controller.onDecodeError();
        QCOMPARE(f.controller.state(), PlaybackState::StaticFallback);

        f.renderer.log.clear();
        f.renderer.reloadOk = true;
        f.controller.setFilePath(QStringLiteral("/tmp/good.mp4"));
        QVERIFY(f.renderer.log.contains("clearStatic"));
        QVERIFY(!f.controller.staticFallbackActive());
        QVERIFY(!f.controller.fpsFilterUnsupported());
        QCOMPARE(f.controller.state(), PlaybackState::Playing);
    }

    void stateKeyAndReasonStrings()
    {
        Fixture f;
        f.controller.requestPlay();
        QCOMPARE(f.controller.stateKey(), QStringLiteral("playing"));
        f.controller.requestPause();
        QCOMPARE(f.controller.stateKey(), QStringLiteral("paused:user"));
        f.controller.requestStop();
        QCOMPARE(f.controller.stateKey(), QStringLiteral("stopped"));
        QCOMPARE(f.controller.pauseReason(), PauseReason::None);
    }

    void settingsStoreDefaultsAndRoundTrip()
    {
        IniManager *ini = IniManager::instance();
        ini->clear();

        PlaybackSettings def = PlaybackSettingsStore::load();
        QVERIFY(def.autoPauseFullscreen);
        QCOMPARE(def.fullscreenEnterDelayMs, 400);
        QCOMPARE(def.fullscreenExitDelayMs, 1200);
        QVERIFY(!def.autoPauseAppsOnly);
        QCOMPARE(def.resumeWatchdogMs, 3000);
        QVERIFY(def.staticFallback);
        QCOMPARE(def.batteryFpsLimit, 30);
        QVERIFY(!def.lowBatteryPause);
        QCOMPARE(def.lowBatteryThreshold, 15);
        QVERIFY(!def.pauseOnBattery);
        QVERIFY(def.pauseOnLock);
        QVERIFY(def.pauseOnSleep);
        QVERIFY(def.resumeFadeIn);

        // 越界配置读取时自动归一
        ini->setValue("Power/BatteryFpsLimit", 999);
        ini->setValue("Playback/FullscreenEnterDelayMs", 99999);
        ini->setValue("Power/LowBatteryThreshold", 999);
        ini->setValue("Playback/ResumeWatchdogMs", 1);
        ini->setValue("Session/PauseOnLock", false);
        PlaybackSettings loaded = PlaybackSettingsStore::load();
        QCOMPARE(loaded.batteryFpsLimit, 30);
        QCOMPARE(loaded.fullscreenEnterDelayMs, 2000);
        QCOMPARE(loaded.lowBatteryThreshold, 50);
        QCOMPARE(loaded.resumeWatchdogMs, 200);
        QVERIFY(!loaded.pauseOnLock);

        PlaybackSettings custom;
        custom.autoPauseFullscreen = false;
        custom.fullscreenEnterDelayMs = 250;
        custom.fullscreenExitDelayMs = 2500;
        custom.autoPauseAppsOnly = true;
        custom.resumeWatchdogMs = 4500;
        custom.staticFallback = false;
        custom.batteryFpsLimit = 15;
        custom.lowBatteryPause = true;
        custom.lowBatteryThreshold = 25;
        custom.pauseOnBattery = true;
        custom.pauseOnLock = false;
        custom.pauseOnSleep = false;
        custom.resumeFadeIn = false;
        PlaybackSettingsStore::save(custom);
        const PlaybackSettings reread = PlaybackSettingsStore::load();
        QCOMPARE(reread.autoPauseFullscreen, custom.autoPauseFullscreen);
        QCOMPARE(reread.fullscreenEnterDelayMs, custom.fullscreenEnterDelayMs);
        QCOMPARE(reread.fullscreenExitDelayMs, custom.fullscreenExitDelayMs);
        QCOMPARE(reread.autoPauseAppsOnly, custom.autoPauseAppsOnly);
        QCOMPARE(reread.resumeWatchdogMs, custom.resumeWatchdogMs);
        QCOMPARE(reread.staticFallback, custom.staticFallback);
        QCOMPARE(reread.batteryFpsLimit, custom.batteryFpsLimit);
        QCOMPARE(reread.lowBatteryPause, custom.lowBatteryPause);
        QCOMPARE(reread.lowBatteryThreshold, custom.lowBatteryThreshold);
        QCOMPARE(reread.pauseOnBattery, custom.pauseOnBattery);
        QCOMPARE(reread.pauseOnLock, custom.pauseOnLock);
        QCOMPARE(reread.pauseOnSleep, custom.pauseOnSleep);
        QCOMPARE(reread.resumeFadeIn, custom.resumeFadeIn);
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestPlaybackController tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_playbackcontroller.moc"
