/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#ifndef PRESENCESERVICE_H
#define PRESENCESERVICE_H

#include <QObject>
#include <QString>
#include "presenceparse.h"

class X11FullscreenProbe;
class UPowerProbe;
class SysfsBatteryProbe;
class LogindProbe;

/**
 * 平台探测聚合：X11 全屏窗口、UPower/ sysfs 电池、logind 锁屏/休眠。
 * 只做"采集 + 发信号"，不做播放决策；后端不可用时安静降级并通过 getter 暴露能力。
 */
class PresenceService : public QObject
{
    Q_OBJECT
public:
    explicit PresenceService(QObject *parent = nullptr);
    ~PresenceService() override;

    /** 启动探测（可重复调用，幂等）。 */
    void start();

    bool fullscreenSupported() const;
    QString fullscreenBackendName() const;
    bool fullscreenActive() const { return m_fullscreenActive; }
    QString fullscreenAppName() const { return m_fullscreenAppName; }

    bool locked() const { return m_locked; }
    bool sleeping() const { return m_sleeping; }
    bool logindAvailable() const;

    /** 外部（如 deepin SessionManager 属性变化）上报的锁屏状态，与 logind 去重。 */
    void reportLockedFromDesktop(bool locked);

    bool batteryDetected() const { return m_batteryDetected; }
    bool onBattery() const { return m_onBattery; }
    int batteryPercent() const { return m_batteryPercent; }

Q_SIGNALS:
    void fullscreenChanged(bool active, const QString &appName);
    void lockChanged(bool locked);
    void sleepChanged(bool sleeping);
    void batteryChanged(bool onBattery, bool hasBattery, int percent);
    void availabilityChanged();

private Q_SLOTS:
    void onFullscreenChanged(bool active, const QString &appName);
    void onLockChanged(bool locked);
    void onSleepChanged(bool sleeping);
    void onBatteryChanged(bool onBattery, bool hasBattery, int percent);
    void onUPowerUnavailable();

private:
    void startSysfsFallback();

    bool m_started = false;
    PresenceParse::FullscreenBackend m_backend = PresenceParse::FullscreenBackend::Unsupported;
    X11FullscreenProbe *m_x11 = nullptr;
    UPowerProbe *m_upower = nullptr;
    SysfsBatteryProbe *m_sysfs = nullptr;
    LogindProbe *m_logind = nullptr;

    bool m_fullscreenActive = false;
    QString m_fullscreenAppName;
    bool m_locked = false;
    bool m_sleeping = false;
    bool m_batteryKnown = false;
    bool m_batteryDetected = false;
    bool m_onBattery = false;
    int m_batteryPercent = -1;
};

#endif // PRESENCESERVICE_H
