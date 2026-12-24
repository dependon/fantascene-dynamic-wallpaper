/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "policystatus.h"
#include "presenceparse.h"

#include <QCoreApplication>

namespace PolicyStatus {

static QString trText(const char *text)
{
    return QCoreApplication::translate("PolicyStatus", text);
}

QString toneName(Tone tone)
{
    switch (tone) {
    case Tone::Ok:
        return QStringLiteral("ok");
    case Tone::Warn:
        return QStringLiteral("warn");
    case Tone::Off:
        return QStringLiteral("off");
    case Tone::Muted:
        return QStringLiteral("muted");
    }
    return QStringLiteral("off");
}

Pill fullscreenPill(const PlaybackSettings &settings, const PresenceStatus &presence)
{
    if (!settings.autoPauseFullscreen)
        return Pill(trText("已关闭"), Tone::Off);

    if (!presence.fullscreenSupported)
        return Pill(trText("已启用 · 当前会话不支持自动检测"), Tone::Warn);

    if (presence.fullscreenActive) {
        const QString app = presence.fullscreenApp.isEmpty()
                ? trText("未知应用")
                : presence.fullscreenApp;
        if (settings.autoPauseAppsOnly
                && !PresenceParse::appMatchesAutoPauseList(presence.fullscreenApp)) {
            return Pill(trText("已启用 · 检测到全屏应用：%1（不在名单，未暂停）").arg(app), Tone::Ok);
        }
        return Pill(trText("正在暂停 · 全屏应用：%1").arg(app), Tone::Warn);
    }

    const QString backend = presence.fullscreenBackend.isEmpty()
            ? QStringLiteral("X11")
            : presence.fullscreenBackend;
    return Pill(trText("已启用 · %1 检测可用").arg(backend), Tone::Ok);
}

Pill batteryPill(const PlaybackSettings &settings, const PresenceStatus &presence)
{
    if (!presence.batteryDetected)
        return Pill(trText("未检测到电池，此功能不可用"), Tone::Muted);

    const bool disabled = !settings.pauseOnBattery && settings.batteryFpsLimit == 0;
    if (disabled)
        return Pill(trText("已关闭"), Tone::Off);

    if (!presence.onBattery)
        return Pill(trText("已启用 · 当前插电中"), Tone::Ok);

    const QString power = presence.batteryPercent >= 0
            ? trText("电池供电 %1%").arg(presence.batteryPercent)
            : trText("电池供电");

    if (settings.pauseOnBattery)
        return Pill(trText("当前：%1 · 已暂停播放").arg(power), Tone::Warn);

    if (settings.lowBatteryPause
            && presence.batteryPercent >= 0
            && presence.batteryPercent <= settings.lowBatteryThreshold) {
        return Pill(trText("当前：%1 · 低电量已暂停").arg(power), Tone::Warn);
    }

    return Pill(trText("当前：%1 · 已降至 %2 fps").arg(power).arg(settings.batteryFpsLimit), Tone::Warn);
}

Pill lockSleepPill(const PlaybackSettings &settings, const PresenceStatus &presence)
{
    if (!settings.pauseOnLock && !settings.pauseOnSleep)
        return Pill(trText("已关闭"), Tone::Off);

    if (settings.pauseOnLock && presence.locked)
        return Pill(trText("已暂停 · 屏幕已锁定"), Tone::Warn);

    if (settings.pauseOnSleep && presence.sleeping)
        return Pill(trText("已暂停 · 系统休眠中"), Tone::Warn);

    if (settings.pauseOnLock && settings.pauseOnSleep)
        return Pill(trText("已启用 · 锁屏时暂停 · 休眠时停止并恢复"), Tone::Ok);

    if (settings.pauseOnLock)
        return Pill(trText("已启用 · 锁屏时暂停"), Tone::Ok);

    return Pill(trText("已启用 · 休眠时停止并恢复"), Tone::Ok);
}

} // namespace PolicyStatus
