/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#include "playbackpolicy.h"

int normalizeFpsLimit(int value)
{
    if (value <= 0)
        return 0;
    if (value <= 19)
        return 15;
    if (value <= 27)
        return 24;
    return 30;
}

int normalizeLowBatteryThreshold(int value)
{
    return qBound(5, value, 50);
}

PlaybackSettings normalizedSettings(const PlaybackSettings &in)
{
    PlaybackSettings s = in;
    s.fullscreenEnterDelayMs = qBound(0, s.fullscreenEnterDelayMs, 2000);
    s.fullscreenExitDelayMs = qBound(0, s.fullscreenExitDelayMs, 5000);
    s.batteryFpsLimit = normalizeFpsLimit(s.batteryFpsLimit);
    s.lowBatteryThreshold = normalizeLowBatteryThreshold(s.lowBatteryThreshold);
    s.resumeWatchdogMs = qBound(200, s.resumeWatchdogMs, 30000);
    return s;
}

QString pauseReasonKey(PauseReason reason)
{
    switch (reason) {
    case PauseReason::None: return QStringLiteral("none");
    case PauseReason::Suspended: return QStringLiteral("suspended");
    case PauseReason::Locked: return QStringLiteral("locked");
    case PauseReason::User: return QStringLiteral("user");
    case PauseReason::Fullscreen: return QStringLiteral("fullscreen");
    case PauseReason::LowBattery: return QStringLiteral("lowbattery");
    }
    return QStringLiteral("none");
}

PlaybackPolicy::PlaybackPolicy(const PlaybackSettings &settings)
    : m_settings(normalizedSettings(settings))
{
}

void PlaybackPolicy::setSettings(const PlaybackSettings &settings)
{
    m_settings = normalizedSettings(settings);
    // 关闭全屏自动暂停或改为仅名单模式时，立即结束已有全屏暂停，不做退出防抖
    if (!m_settings.autoPauseFullscreen
            || (m_settings.autoPauseAppsOnly && !m_appMatched)) {
        m_effectiveFullscreen = false;
        m_pendingActive = false;
        m_forcePlayWhileFullscreen = false;
    } else if (m_effectiveFullscreen && !desiredFullscreen()) {
        m_effectiveFullscreen = false;
        m_pendingActive = false;
        m_forcePlayWhileFullscreen = false;
    } else if (desiredFullscreen() && !m_effectiveFullscreen) {
        // 用户刚打开开关且当前就在全屏：直接生效，不再等 400 ms 防抖
        m_effectiveFullscreen = true;
        m_pendingActive = false;
    }
}

bool PlaybackPolicy::fullscreenEnabled() const
{
    if (!m_settings.autoPauseFullscreen)
        return false;
    if (m_settings.autoPauseAppsOnly && !m_appMatched)
        return false;
    return true;
}

bool PlaybackPolicy::desiredFullscreen() const
{
    return m_rawFullscreen && fullscreenEnabled();
}

void PlaybackPolicy::setFullscreenRaw(bool active, bool appMatched, qint64 nowMs)
{
    if (m_rawFullscreen == active && m_appMatched == appMatched)
        return;
    m_rawFullscreen = active;
    m_appMatched = appMatched;

    const bool desired = desiredFullscreen();
    if (desired == m_effectiveFullscreen) {
        // 状态回到当前生效值：取消等待中的切换（防抖期间来回切不触发）
        m_pendingActive = false;
        return;
    }
    if (m_pendingActive && m_pendingTarget == desired)
        return; // 同一方向的等待继续沿用起始时刻
    m_pendingActive = true;
    m_pendingTarget = desired;
    m_pendingSince = nowMs;
}

void PlaybackPolicy::setLocked(bool locked)
{
    m_locked = locked;
}

void PlaybackPolicy::setSuspended(bool suspended)
{
    m_suspended = suspended;
}

void PlaybackPolicy::setBattery(bool onBattery, bool hasBattery, int percent)
{
    m_onBattery = onBattery;
    m_hasBattery = hasBattery;
    m_batteryPercent = percent;
}

void PlaybackPolicy::setUserPaused(bool paused)
{
    m_userPaused = paused;
}

void PlaybackPolicy::setForcePlayWhileFullscreen(bool force, qint64 nowMs)
{
    Q_UNUSED(nowMs)
    m_forcePlayWhileFullscreen = force;
}

void PlaybackPolicy::setStopped(bool stopped)
{
    m_stopped = stopped;
}

qint64 PlaybackPolicy::pendingDeadline() const
{
    if (!m_pendingActive)
        return -1;
    const int delay = m_pendingTarget ? m_settings.fullscreenEnterDelayMs
                                      : m_settings.fullscreenExitDelayMs;
    return m_pendingSince + delay;
}

PlaybackOutput PlaybackPolicy::evaluate(qint64 nowMs)
{
    const bool wasEffective = m_effectiveFullscreen;
    if (m_pendingActive) {
        const int delay = m_pendingTarget ? m_settings.fullscreenEnterDelayMs
                                          : m_settings.fullscreenExitDelayMs;
        if (nowMs - m_pendingSince >= delay) {
            m_effectiveFullscreen = m_pendingTarget;
            m_pendingActive = false;
        }
    }
    // 离开全屏或刚进入全屏时清除“本次全屏强制播放”标志
    if (!m_effectiveFullscreen || (m_effectiveFullscreen && !wasEffective))
        m_forcePlayWhileFullscreen = false;
    return output();
}

PlaybackOutput PlaybackPolicy::output() const
{
    PlaybackOutput out;
    out.fullscreenEffective = m_effectiveFullscreen;
    out.fpsLimit = (m_hasBattery && m_onBattery && m_settings.batteryFpsLimit > 0)
            ? m_settings.batteryFpsLimit : 0;

    if (m_stopped) {
        out.shouldPlay = false;
        out.reason = PauseReason::None;
        return out;
    }

    PauseReason reason = PauseReason::None;
    if (m_suspended && m_settings.pauseOnSleep) {
        reason = PauseReason::Suspended;
    } else if (m_locked && m_settings.pauseOnLock) {
        reason = PauseReason::Locked;
    } else if (m_userPaused) {
        reason = PauseReason::User;
    } else if (m_effectiveFullscreen && !m_forcePlayWhileFullscreen) {
        reason = PauseReason::Fullscreen;
    } else if (m_hasBattery && m_onBattery
               && (m_settings.pauseOnBattery
                   || (m_settings.lowBatteryPause && m_batteryPercent >= 0
                       && m_batteryPercent <= m_settings.lowBatteryThreshold))) {
        reason = PauseReason::LowBattery;
    }
    out.reason = reason;
    out.shouldPlay = (reason == PauseReason::None);
    return out;
}

QString PlaybackPolicy::describe() const
{
    const PlaybackOutput out = output();
    if (out.shouldPlay)
        return QStringLiteral("playing");
    return QStringLiteral("paused:") + pauseReasonKey(out.reason);
}
