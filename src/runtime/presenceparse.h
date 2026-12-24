/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#ifndef PRESENCEPARSE_H
#define PRESENCEPARSE_H

#include <QString>
#include <QStringList>
#include <QVariantMap>

/**
 * 桌面探测的纯解析函数：不触碰 xcb / DBus / 真实文件系统（除传入目录），便于单测。
 */
namespace PresenceParse {

struct BatteryReadings {
    bool found = false;      // 是否存在电池
    bool onBattery = false;  // 是否正在用电池供电
    bool charging = false;
    int percent = -1;        // -1 表示未知

    bool operator==(const BatteryReadings &o) const
    {
        return found == o.found && onBattery == o.onBattery
                && charging == o.charging && percent == o.percent;
    }
    bool operator!=(const BatteryReadings &o) const { return !(*this == o); }
};

struct FullscreenWindowInfo {
    bool fullscreen = false; // 生效的全屏状态（已排除自身与桌面/停靠窗口）
    bool excluded = false;
    bool own = false;
    QString appName;
};

enum class FullscreenBackend {
    X11,
    KWinScript,
    Unsupported
};

bool hasFullscreenState(const QStringList &states);
bool isExcludedWindowType(const QStringList &types);
FullscreenWindowInfo evaluateFullscreenWindow(bool hasFullscreenState,
                                              bool isOwnWindow,
                                              const QStringList &windowTypes,
                                              const QString &appName);

/** 应用显示名：优先 WM_CLASS，其次进程名；去掉 .desktop 与路径。 */
QString displayNameForApp(const QString &wmClass, const QString &comm);

/** 默认"仅名单内应用"关键字（小写匹配）：腾讯会议 / Zoom / 飞书 / Teams / OBS / Steam。 */
QStringList defaultAutoPauseKeywords();
/** 大小写不敏感地匹配默认列表或用户额外列表（关键字或显示名子串）。 */
bool appMatchesAutoPauseList(const QString &appName, const QStringList &extraKeywords = QStringList());

/** 解析 /sys/class/power_supply 目录（支持多电池、跳过非系统电池与坏数据）。 */
BatteryReadings parsePowerSupplyDir(const QString &rootDir);

/** 解析 UPower DisplayDevice 属性。state: 1 充电 / 2 放电 / 4 满电（0 未知）。 */
BatteryReadings parseUPowerDisplay(bool isPresent, bool onBattery, double percentage, int state);

/** 解析会话属性中的 Locked 字段。 */
bool parseLockedProperty(const QVariantMap &properties, bool fallback);

/** 运行时探测后端的优先级选择（X11 优先；Wayland 仅 KWin 脚本可用时启用，否则明确不支持）。 */
FullscreenBackend chooseFullscreenBackend(const QString &sessionType,
                                          const QString &platformName,
                                          bool x11DisplayPresent,
                                          bool kwinScriptAvailable,
                                          const QString &desktop);
QString backendDisplayName(FullscreenBackend backend);

} // namespace PresenceParse

#endif // PRESENCEPARSE_H
