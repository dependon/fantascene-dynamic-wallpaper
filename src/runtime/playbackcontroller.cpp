/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#include "playbackcontroller.h"
#include "presenceparse.h"

PlaybackController::PlaybackController(PlaybackRenderer *renderer, QObject *parent)
    : QObject(parent)
    , m_renderer(renderer)
{
    m_elapsed.start();
    m_policy.setStopped(true);
    m_fullscreenAppName.clear();

    m_debounceTimer.setSingleShot(true);
    m_retryTimer.setSingleShot(true);
    m_wakeDelayTimer.setSingleShot(true);
    m_watchdogTimer.setSingleShot(true);
    connect(&m_debounceTimer, &QTimer::timeout, this, &PlaybackController::evaluateNow);
    connect(&m_retryTimer, &QTimer::timeout, this, &PlaybackController::retryDecode);
    connect(&m_wakeDelayTimer, &QTimer::timeout, this, [this]() {
        if (m_phase == Phase::Waking)
            startWakeAttempt(false);
    });
    connect(&m_watchdogTimer, &QTimer::timeout, this, &PlaybackController::handleWakeFailure);

    m_lastEmittedState = state();
    m_lastEmittedReason = pauseReason();
    m_everEmitted = false;
}

PlaybackController::~PlaybackController() = default;

qint64 PlaybackController::now() const
{
    if (m_timeSource)
        return m_timeSource();
    return m_elapsed.elapsed();
}

void PlaybackController::setTimeSource(const std::function<qint64()> &source)
{
    m_timeSource = source;
}

void PlaybackController::setWakeResumeDelayMs(int ms)
{
    m_wakeResumeDelayMs = qMax(0, ms);
}

void PlaybackController::setDecodeRetryDelays(const QVector<int> &delays)
{
    m_decodeRetryDelays = delays;
}

void PlaybackController::setSettings(const PlaybackSettings &settings)
{
    const PlaybackSettings normalized = normalizedSettings(settings);
    m_policy.setSettings(normalized);
    if (m_staticFallback && !normalized.staticFallback) {
        clearStaticState(true);
    }
    evaluateNow();
}

void PlaybackController::setFilePath(const QString &path)
{
    if (m_filePath == path)
        return;
    m_filePath = path;
    m_retryTimer.stop();
    clearStaticState(m_staticFallback || m_decodeFailed);
    m_decodeAttempts = 0;
    m_hasSavedDecodePosition = false;
    m_decodeFailed = false;
    m_playingApplied = false;
    m_appliedFps = 0;
    m_fpsUnsupported = false;
    m_fpsWarned = false;
    m_statusHint.clear();
    evaluateNow();
}

void PlaybackController::clearStaticState(bool clearOverlay)
{
    if (m_staticFallback) {
        m_staticFallback = false;
        m_staticFallbackNotified = false;
        if (clearOverlay && m_renderer)
            m_renderer->clearStaticFallback();
        Q_EMIT staticFallbackChanged(false, QString());
    }
}

// ---------------------------------------------------------------------------
// 桌面事实输入
// ---------------------------------------------------------------------------
void PlaybackController::setFullscreen(bool active, const QString &appName)
{
    m_fullscreenActiveInput = active;
    m_fullscreenAppName = active ? appName : QString();
    const bool matched = (!active) || (!m_policy.settings().autoPauseAppsOnly)
            || PresenceParse::appMatchesAutoPauseList(appName);
    m_policy.setFullscreenRaw(active, matched, now());
    evaluateNow();
}

void PlaybackController::setLocked(bool locked)
{
    m_policy.setLocked(locked);
    evaluateNow();
}

void PlaybackController::setSleeping(bool sleeping)
{
    if (m_sleepingInput == sleeping)
        return;
    m_sleepingInput = sleeping;

    if (sleeping) {
        if (!m_policy.settings().pauseOnSleep) {
            evaluateNow();
            return;
        }
        // 记录进度后暂停并停止解码，释放 GPU/VA 资源
        const double pos = m_renderer ? m_renderer->position() : -1.0;
        m_hasSavedWakePosition = pos >= 0.0;
        m_savedWakePosition = pos >= 0.0 ? pos : 0.0;
        m_wakeAttempt = 0;
        m_retryTimer.stop();
        m_wakeDelayTimer.stop();
        m_watchdogTimer.stop();
        m_debounceTimer.stop();
        clearStaticState(true);
        m_phase = Phase::Sleeping;
        m_policy.setSuspended(true);
        if (m_renderer) {
            m_renderer->pause();
            m_renderer->stop();
        }
        m_playingApplied = false;
        emitStateIfChanged();
        return;
    }

    m_policy.setSuspended(false);
    if (m_phase == Phase::Sleeping) {
        beginWakeRecovery();
    } else {
        evaluateNow();
    }
}

void PlaybackController::setBattery(bool onBattery, bool hasBattery, int percent)
{
    m_policy.setBattery(onBattery, hasBattery, percent);
    evaluateNow();
}

// ---------------------------------------------------------------------------
// 用户手动操作
// ---------------------------------------------------------------------------
void PlaybackController::requestPlay()
{
    clearStaticState(m_staticFallback || m_decodeFailed);
    m_retryTimer.stop();
    m_decodeFailed = false;
    m_decodeAttempts = 0;
    m_hasSavedDecodePosition = false;

    m_policy.setStopped(false);
    m_policy.setUserPaused(false);
    if (m_policy.fullscreenEffective())
        m_policy.setForcePlayWhileFullscreen(true, now());
    evaluateNow();
    // 即使策略输出本来就是 playing（例如刚换壁纸），手动播放也必须真正落到渲染器
    if (m_phase == Phase::Normal && state() == PlaybackState::Playing && !m_playingApplied) {
        m_renderer->play();
        m_playingApplied = true;
    }
}

void PlaybackController::requestPause()
{
    m_policy.setUserPaused(true);
    evaluateNow();
}

void PlaybackController::requestStop()
{
    m_policy.setStopped(true);
    m_policy.setUserPaused(false);
    m_retryTimer.stop();
    m_wakeDelayTimer.stop();
    m_watchdogTimer.stop();
    clearStaticState(true);
    if (m_phase == Phase::Normal && m_renderer) {
        m_renderer->stop();
        m_playingApplied = false;
    }
    evaluateNow();
}

void PlaybackController::requestToggle()
{
    if (state() == PlaybackState::Playing)
        requestPause();
    else
        requestPlay();
}

// ---------------------------------------------------------------------------
// 渲染器事件
// ---------------------------------------------------------------------------
void PlaybackController::onFrameRendered()
{
    if (m_phase == Phase::Waking) {
        m_watchdogTimer.stop();
        m_phase = Phase::Normal;
        m_playingApplied = true;
        m_hasSavedWakePosition = false;
        m_decodeFailed = false;
        m_decodeAttempts = 0;
        m_wakeAttempt = 0;
        emitStateIfChanged();
        if (m_policy.settings().resumeFadeIn)
            Q_EMIT resumeFadeInRequested();
        return;
    }
    if (m_phase == Phase::Normal) {
        m_decodeAttempts = 0;
        if (m_decodeFailed) {
            m_decodeFailed = false;
            emitStateIfChanged();
        }
    }
}

void PlaybackController::onDecodeError()
{
    if (m_phase == Phase::Waking) {
        handleWakeFailure();
        return;
    }
    if (m_phase != Phase::Normal || m_staticFallback || m_decodeFailed)
        return;
    if (m_filePath.isEmpty())
        return;

    const double pos = m_renderer ? m_renderer->position() : -1.0;
    m_hasSavedDecodePosition = pos >= 0.0;
    m_savedDecodePosition = pos >= 0.0 ? pos : 0.0;
    handleDecodeFailure();
}

void PlaybackController::handleDecodeFailure()
{
    m_playingApplied = false;
    m_decodeFailed = true;
    if (m_renderer)
        m_renderer->pause();

    const bool wantStatic = m_policy.settings().staticFallback;
    if (m_decodeAttempts >= m_decodeRetryDelays.size()) {
        if (wantStatic) {
            enterStaticFallback();
        } else {
            emitStateIfChanged();
        }
        return;
    }
    const int delay = m_decodeRetryDelays.at(m_decodeAttempts);
    ++m_decodeAttempts;
    if (delay <= 0) {
        retryDecode();
    } else {
        m_retryTimer.start(delay);
        emitStateIfChanged();
    }
}

void PlaybackController::retryDecode()
{
    if (m_phase != Phase::Normal || m_staticFallback)
        return;
    if (!m_renderer)
        return;
    m_decodeFailed = false;
    m_playingApplied = false;
    const bool ok = m_renderer->reload(false);
    if (!ok) {
        handleDecodeFailure();
        return;
    }
    if (m_hasSavedDecodePosition)
        m_renderer->seek(m_savedDecodePosition);
    m_renderer->play();
    m_playingApplied = true;
    m_appliedFps = 0;
    applyFps(m_policy.output().fpsLimit);
    emitStateIfChanged();
}

void PlaybackController::enterStaticFallback()
{
    m_retryTimer.stop();
    m_decodeFailed = false;
    m_playingApplied = false;
    m_staticFallback = true;
    if (m_renderer) {
        m_renderer->pause();
        m_renderer->showStaticFallback(m_filePath);
    }
    Q_EMIT staticFallbackChanged(true, m_filePath);
    if (!m_staticFallbackNotified) {
        m_staticFallbackNotified = true;
        m_statusHint = QStringLiteral("无法播放当前壁纸，已切换为静态显示");
        Q_EMIT statusMessage(m_statusHint);
    }
    emitStateIfChanged();
}

// ---------------------------------------------------------------------------
// 休眠唤醒恢复
// ---------------------------------------------------------------------------
void PlaybackController::beginWakeRecovery()
{
    m_phase = Phase::Waking;
    m_wakeAttempt = 0;
    m_watchdogTimer.stop();
    m_decodeFailed = false;
    clearStaticState(true);
    emitStateIfChanged();
    if (m_wakeResumeDelayMs <= 0) {
        startWakeAttempt(false);
    } else {
        m_wakeDelayTimer.start(m_wakeResumeDelayMs);
    }
}

void PlaybackController::startWakeAttempt(bool disableHardwareDecoding)
{
    if (m_phase != Phase::Waking || !m_renderer)
        return;
    if (!m_renderer->reload(disableHardwareDecoding)) {
        handleWakeFailure();
        return;
    }
    if (m_hasSavedWakePosition)
        m_renderer->seek(m_savedWakePosition);
    m_renderer->play();
    m_playingApplied = true;
    m_appliedFps = 0;
    applyFps(m_policy.output().fpsLimit);
    m_watchdogTimer.start(qMax(1, m_policy.settings().resumeWatchdogMs));
}

void PlaybackController::handleWakeFailure()
{
    if (m_phase != Phase::Waking)
        return;
    m_watchdogTimer.stop();
    if (m_wakeAttempt == 0) {
        // 第一次失败：去硬解重载一次
        m_wakeAttempt = 1;
        startWakeAttempt(true);
        return;
    }
    // 仍失败：回落到静态首帧或标记解码失败
    m_playingApplied = false;
    m_phase = Phase::Normal;
    if (m_policy.settings().staticFallback) {
        enterStaticFallback();
    } else {
        m_decodeFailed = true;
        emitStateIfChanged();
    }
}

// ---------------------------------------------------------------------------
// 应用策略输出
// ---------------------------------------------------------------------------
void PlaybackController::evaluateNow()
{
    const PlaybackOutput out = m_policy.evaluate(now());
    if (m_phase == Phase::Normal)
        applyOutput(out);
    scheduleDebounce();
    emitStateIfChanged();
}

void PlaybackController::applyOutput(const PlaybackOutput &out)
{
    if (!m_renderer)
        return;

    const bool wantPlay = (m_phase == Phase::Normal)
            && !m_policy.isStopped() && !m_staticFallback && !m_decodeFailed
            && out.shouldPlay;

    if (wantPlay && !m_playingApplied) {
        m_renderer->play();
        m_playingApplied = true;
    } else if (!wantPlay && m_playingApplied) {
        m_renderer->pause();
        m_playingApplied = false;
    }

    if (!m_staticFallback)
        applyFps(out.fpsLimit);
}

void PlaybackController::applyFps(int limit)
{
    if (!m_renderer)
        return;
    if (limit == m_appliedFps)
        return;
    const bool ok = m_renderer->setFpsLimit(limit);
    m_appliedFps = limit;
    if (m_reportedFps != limit) {
        m_reportedFps = limit;
        Q_EMIT fpsLimitChanged(limit);
    }
    if (limit > 0 && !ok) {
        m_fpsUnsupported = true;
        if (!m_fpsWarned) {
            m_fpsWarned = true;
            m_statusHint = QStringLiteral("当前视频不支持降帧，已跳过");
            Q_EMIT statusMessage(m_statusHint);
        }
    } else if (limit == 0) {
        m_fpsUnsupported = false;
    }
}

void PlaybackController::scheduleDebounce()
{
    const qint64 deadline = m_policy.pendingDeadline();
    if (deadline < 0) {
        m_debounceTimer.stop();
        return;
    }
    const qint64 remaining = qMax<qint64>(0, deadline - now());
    m_debounceTimer.start(int(qMin<qint64>(remaining, 60000)));
}

void PlaybackController::emitStateIfChanged()
{
    const PlaybackState s = state();
    const PauseReason r = pauseReason();
    if (m_everEmitted && m_lastEmittedState == s && m_lastEmittedReason == r)
        return;
    m_lastEmittedState = s;
    m_lastEmittedReason = r;
    m_everEmitted = true;
    Q_EMIT stateChanged(s, r);
}

PlaybackState PlaybackController::state() const
{
    if (m_staticFallback)
        return PlaybackState::StaticFallback;
    if (m_phase == Phase::Sleeping || m_phase == Phase::Waking)
        return PlaybackState::Paused;
    if (m_policy.isStopped())
        return PlaybackState::Stopped;
    if (m_decodeFailed)
        return PlaybackState::Paused;
    return m_policy.output().shouldPlay ? PlaybackState::Playing : PlaybackState::Paused;
}

PauseReason PlaybackController::pauseReason() const
{
    if (m_staticFallback || m_decodeFailed)
        return PauseReason::DecodeError;
    if (m_phase == Phase::Sleeping || m_phase == Phase::Waking)
        return PauseReason::Suspended;
    return m_policy.output().reason;
}

QString PlaybackController::stateKey() const
{
    switch (state()) {
    case PlaybackState::Stopped:
        return QStringLiteral("stopped");
    case PlaybackState::StaticFallback:
        return QStringLiteral("static");
    case PlaybackState::Playing:
        return QStringLiteral("playing");
    case PlaybackState::Paused:
        return QStringLiteral("paused:") + pauseReasonKey(pauseReason());
    }
    return QStringLiteral("stopped");
}

int PlaybackController::fpsLimit() const
{
    return m_policy.output().fpsLimit;
}

bool PlaybackController::fullscreenPaused() const
{
    return m_policy.fullscreenEffective()
            && !m_policy.forcePlayWhileFullscreen()
            && pauseReason() == PauseReason::Fullscreen;
}
