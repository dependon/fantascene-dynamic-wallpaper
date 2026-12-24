/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#ifndef PLAYBACKPOLICY_H
#define PLAYBACKPOLICY_H

#include <QString>
#include <QtGlobal>

/**
 * 播放策略状态机：输入桌面事实（全屏/锁屏/休眠/电池/手动操作/设置）→ 输出播放决策。
 * 纯逻辑，零平台依赖；时间由调用方传入，便于单测防抖边界。
 */
enum class PauseReason {
    None = 0,
    Suspended,
    Locked,
    User,
    Fullscreen,
    LowBattery,
    DecodeError
};

enum class PlaybackState {
    Stopped = 0,
    Playing,
    Paused,
    StaticFallback
};

struct PlaybackSettings {
    bool autoPauseFullscreen = true;
    int fullscreenEnterDelayMs = 400;
    int fullscreenExitDelayMs = 1200;
    bool autoPauseAppsOnly = false;
    int batteryFpsLimit = 30;
    bool lowBatteryPause = false;
    int lowBatteryThreshold = 15;
    bool pauseOnBattery = false;
    bool pauseOnLock = true;
    bool pauseOnSleep = true;
    bool resumeFadeIn = true;
    int resumeWatchdogMs = 3000;
    bool staticFallback = true;
};

struct PlaybackInput {
    bool fullscreenRaw = false;
    bool fullscreenAppMatched = true;
    bool locked = false;
    bool suspended = false;
    bool onBattery = false;
    bool hasBattery = false;
    int batteryPercent = -1;
    bool userPaused = false;
    bool stopped = false;
};

struct PlaybackOutput {
    bool shouldPlay = true;
    PauseReason reason = PauseReason::None;
    int fpsLimit = 0; // 0 = 不限制
    bool fullscreenEffective = false;

    bool operator==(const PlaybackOutput &o) const
    {
        return shouldPlay == o.shouldPlay && reason == o.reason
                && fpsLimit == o.fpsLimit && fullscreenEffective == o.fullscreenEffective;
    }
    bool operator!=(const PlaybackOutput &o) const { return !(*this == o); }
};

/** 帧率上限归一：0 关闭；其余吸附到 15/24/30 三档（越界钳制）。 */
int normalizeFpsLimit(int value);
/** 低电量阈值归一：5–50。 */
int normalizeLowBatteryThreshold(int value);
/** 把任意外部读到的设置归一成合法范围。 */
PlaybackSettings normalizedSettings(const PlaybackSettings &settings);
QString pauseReasonKey(PauseReason reason);

class PlaybackPolicy
{
public:
    explicit PlaybackPolicy(const PlaybackSettings &settings = PlaybackSettings());

    PlaybackSettings settings() const { return m_settings; }
    void setSettings(const PlaybackSettings &settings);

    /** 全屏原始状态变化（appMatched 仅当 autoPauseAppsOnly 时有意义）。 */
    void setFullscreenRaw(bool active, bool appMatched, qint64 nowMs);
    void setLocked(bool locked);
    void setSuspended(bool suspended);
    void setBattery(bool onBattery, bool hasBattery, int percent);
    void setUserPaused(bool paused);
    void setForcePlayWhileFullscreen(bool force, qint64 nowMs);
    void setStopped(bool stopped);
    bool isStopped() const { return m_stopped; }

    /** 推进防抖定时并计算决策。 */
    PlaybackOutput evaluate(qint64 nowMs);
    /** 不推进时间，只读当前决策快照。 */
    PlaybackOutput output() const;

    bool fullscreenEffective() const { return m_effectiveFullscreen; }
    bool forcePlayWhileFullscreen() const { return m_forcePlayWhileFullscreen; }
    /** 防抖等待中的截止时间；没有等待中的切换返回 -1。 */
    qint64 pendingDeadline() const;

    QString describe() const;

private:
    PlaybackSettings m_settings;
    bool m_rawFullscreen = false;
    bool m_appMatched = true;
    bool m_effectiveFullscreen = false;
    bool m_pendingActive = false;
    bool m_pendingTarget = false;
    qint64 m_pendingSince = 0;
    bool m_forcePlayWhileFullscreen = false;

    bool m_locked = false;
    bool m_suspended = false;
    bool m_onBattery = false;
    bool m_hasBattery = false;
    int m_batteryPercent = -1;
    bool m_userPaused = false;
    bool m_stopped = false;

    bool fullscreenEnabled() const;
    bool desiredFullscreen() const;
};

#endif // PLAYBACKPOLICY_H
