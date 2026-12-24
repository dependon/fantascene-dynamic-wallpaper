/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#ifndef PLAYBACKCONTROLLER_H
#define PLAYBACKCONTROLLER_H

#include <QObject>
#include <QString>
#include <QTimer>
#include <QElapsedTimer>
#include <QVector>
#include <functional>

#include "playbackpolicy.h"

/**
 * 渲染器抽象：由 Wallpaper 里的实际播放器实现，单测使用假渲染器。
 * 所有方法都在主线程调用。
 */
class PlaybackRenderer
{
public:
    virtual ~PlaybackRenderer() = default;
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;
    /** 设置视频帧率上限（0 = 取消）；返回 false 表示当前视频/后端不支持。 */
    virtual bool setFpsLimit(int fps) = 0;
    /** 当前播放位置（秒）；不可用返回 -1。 */
    virtual double position() const = 0;
    /** 重新加载当前壁纸；disableHardwareDecoding=true 表示本次禁用硬解。 */
    virtual bool reload(bool disableHardwareDecoding) = 0;
    virtual bool seek(double seconds) = 0;
    /** 解码彻底失败时显示静态首帧/占位图。 */
    virtual void showStaticFallback(const QString &path) = 0;
    virtual void clearStaticFallback() = 0;
};

/**
 * 播放控制器：把 PlaybackPolicy 的决策落到 PlaybackRenderer，
 * 负责休眠前保存进度/停止解码、唤醒恢复延迟、看门狗、去硬解重试与静态首帧兜底。
 */
class PlaybackController : public QObject
{
    Q_OBJECT
public:
    explicit PlaybackController(PlaybackRenderer *renderer, QObject *parent = nullptr);
    ~PlaybackController() override;

    PlaybackSettings settings() const { return m_policy.settings(); }
    void setSettings(const PlaybackSettings &settings);

    void setFilePath(const QString &path);
    QString filePath() const { return m_filePath; }

    /** 仅测试用：注入虚拟时钟（毫秒）。 */
    void setTimeSource(const std::function<qint64()> &source);
    void setWakeResumeDelayMs(int ms);
    void setDecodeRetryDelays(const QVector<int> &delays);

    // 桌面事实输入
    void setFullscreen(bool active, const QString &appName);
    void setLocked(bool locked);
    void setSleeping(bool sleeping);
    void setBattery(bool onBattery, bool hasBattery, int percent);

    // 用户手动操作（手动优先）
    void requestPlay();
    void requestPause();
    void requestStop();
    void requestToggle();

    // 渲染器事件
    void onFrameRendered();
    void onDecodeError();
    /** 由定时器或测试调用：推进防抖并应用当前决策。 */
    void evaluateNow();

    PlaybackState state() const;
    PauseReason pauseReason() const;
    /** 稳定字符串，供 DBus/UI 使用：playing / paused:<reason> / static / stopped。 */
    QString stateKey() const;
    int fpsLimit() const;
    bool staticFallbackActive() const { return m_staticFallback; }
    bool fpsFilterUnsupported() const { return m_fpsUnsupported; }
    QString statusHint() const { return m_statusHint; }
    bool fullscreenPaused() const;
    bool resumeRecovering() const { return m_phase == Phase::Waking; }

Q_SIGNALS:
    void stateChanged(PlaybackState state, PauseReason reason);
    void fpsLimitChanged(int fps);
    void statusMessage(const QString &message);
    void staticFallbackChanged(bool active, const QString &path);
    void resumeFadeInRequested();

private:
    enum class Phase { Normal, Sleeping, Waking };

    qint64 now() const;
    void applyOutput(const PlaybackOutput &out);
    void applyFps(int limit);
    void scheduleDebounce();
    void emitStateIfChanged();
    void beginWakeRecovery();
    void startWakeAttempt(bool disableHardwareDecoding);
    void handleWakeFailure();
    void handleDecodeFailure();
    void retryDecode();
    void enterStaticFallback();
    void clearStaticState(bool clearOverlay);

    PlaybackRenderer *m_renderer = nullptr;
    PlaybackPolicy m_policy;

    QString m_filePath;
    Phase m_phase = Phase::Normal;
    bool m_sleepingInput = false;
    bool m_playingApplied = false;
    bool m_staticFallback = false;
    bool m_staticFallbackNotified = false;
    bool m_decodeFailed = false;
    int m_decodeAttempts = 0;
    bool m_fpsUnsupported = false;
    bool m_fpsWarned = false;
    int m_appliedFps = 0;
    int m_reportedFps = -1;
    QString m_statusHint;

    bool m_hasSavedWakePosition = false;
    double m_savedWakePosition = 0.0;
    double m_savedDecodePosition = 0.0;
    bool m_hasSavedDecodePosition = false;
    int m_wakeAttempt = 0;
    int m_wakeResumeDelayMs = 1200;
    QVector<int> m_decodeRetryDelays = { 1000, 3000, 8000 };

    QString m_fullscreenAppName;
    bool m_fullscreenActiveInput = false;

    QElapsedTimer m_elapsed;
    std::function<qint64()> m_timeSource;

    QTimer m_debounceTimer;
    QTimer m_retryTimer;
    QTimer m_wakeDelayTimer;
    QTimer m_watchdogTimer;

    PlaybackState m_lastEmittedState = PlaybackState::Stopped;
    PauseReason m_lastEmittedReason = PauseReason::None;
    bool m_everEmitted = false;
};

#endif // PLAYBACKCONTROLLER_H
