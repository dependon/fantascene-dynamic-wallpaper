/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#include "presenceparse.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QVector>
#include <QtGlobal>

namespace PresenceParse {

namespace {

QString readTrimmedFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(f.readAll()).trimmed();
}

} // namespace

bool hasFullscreenState(const QStringList &states)
{
    return states.contains(QStringLiteral("_NET_WM_STATE_FULLSCREEN"));
}

bool isExcludedWindowType(const QStringList &types)
{
    return types.contains(QStringLiteral("_NET_WM_WINDOW_TYPE_DESKTOP"))
            || types.contains(QStringLiteral("_NET_WM_WINDOW_TYPE_DOCK"));
}

FullscreenWindowInfo evaluateFullscreenWindow(bool hasFullscreen,
                                              bool isOwnWindow,
                                              const QStringList &windowTypes,
                                              const QString &appName)
{
    FullscreenWindowInfo info;
    info.own = isOwnWindow;
    info.excluded = isExcludedWindowType(windowTypes);
    info.appName = appName;
    info.fullscreen = hasFullscreen && !isOwnWindow && !info.excluded;
    return info;
}

QString displayNameForApp(const QString &wmClass, const QString &comm)
{
    QString name = wmClass.trimmed();
    if (name.isEmpty())
        name = comm.trimmed();
    // 去掉 NUL 分隔的残留（WM_CLASS 为 instance\0class）
    const int nul = name.indexOf(QChar(0));
    if (nul >= 0)
        name = name.left(nul).trimmed();
    if (name.endsWith(QLatin1String(".desktop"), Qt::CaseInsensitive))
        name.chop(8);
    if (name.contains(QLatin1Char('/')))
        name = name.section(QLatin1Char('/'), -1);
    return name;
}

QStringList defaultAutoPauseKeywords()
{
    return {
        QStringLiteral("wemeet"), QStringLiteral("tencent meeting"), QStringLiteral("腾讯会议"),
        QStringLiteral("zoom"),
        QStringLiteral("feishu"), QStringLiteral("lark"), QStringLiteral("飞书"),
        QStringLiteral("teams"),
        QStringLiteral("obs"),
        QStringLiteral("steam")
    };
}

bool appMatchesAutoPauseList(const QString &appName, const QStringList &extraKeywords)
{
    const QString name = appName.trimmed().toLower();
    if (name.isEmpty())
        return false;
    QStringList keywords = defaultAutoPauseKeywords();
    keywords.append(extraKeywords);
    for (const QString &raw : keywords) {
        const QString k = raw.trimmed().toLower();
        if (k.isEmpty())
            continue;
        if (name.contains(k))
            return true;
    }
    return false;
}

BatteryReadings parsePowerSupplyDir(const QString &rootDir)
{
    BatteryReadings result;
    QDir root(rootDir);
    if (!root.exists())
        return result;

    const QStringList entries = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::System);
    int capSum = 0;
    int capCount = 0;
    bool anyValid = false;
    bool anyDischarging = false;
    bool anyCharging = false;
    int batteryDirs = 0;

    for (const QString &name : entries) {
        const QString lowerName = name.toLower();
        if (!(lowerName.startsWith(QLatin1String("bat")) || lowerName.startsWith(QLatin1String("battery"))))
            continue;

        const QString dir = root.filePath(name);
        const QFileInfo dirInfo(dir);
        if (!dirInfo.isDir() && !dirInfo.exists())
            continue;

        const QString type = readTrimmedFile(dir + QLatin1String("/type"));
        if (!type.isEmpty() && type.compare(QLatin1String("Battery"), Qt::CaseInsensitive) != 0)
            continue;
        const QString scope = readTrimmedFile(dir + QLatin1String("/scope"));
        if (!scope.isEmpty() && scope.compare(QLatin1String("System"), Qt::CaseInsensitive) != 0)
            continue;

        const QString status = readTrimmedFile(dir + QLatin1String("/status")).toLower();
        if (status.isEmpty())
            continue;

        ++batteryDirs;
        anyValid = true;
        if (status == QLatin1String("discharging"))
            anyDischarging = true;
        if (status == QLatin1String("charging") || status == QLatin1String("full"))
            anyCharging = true;

        bool ok = false;
        const int cap = readTrimmedFile(dir + QLatin1String("/capacity")).toInt(&ok);
        if (ok) {
            capSum += qBound(0, cap, 100);
            ++capCount;
        }
    }

    if (!anyValid || batteryDirs == 0)
        return result;

    result.found = true;
    result.onBattery = anyDischarging;
    result.charging = !anyDischarging && anyCharging;
    result.percent = capCount > 0 ? qRound(double(capSum) / double(capCount)) : -1;
    return result;
}

BatteryReadings parseUPowerDisplay(bool isPresent, bool onBattery, double percentage, int state)
{
    BatteryReadings result;
    if (!isPresent)
        return result;
    result.found = true;
    result.onBattery = onBattery;
    result.charging = (state == 1 || state == 5);
    if (percentage >= 0.0 && percentage <= 1000.0)
        result.percent = qBound(0, qRound(percentage), 100);
    else
        result.percent = -1;
    return result;
}

bool parseLockedProperty(const QVariantMap &properties, bool fallback)
{
    if (!properties.contains(QStringLiteral("Locked")))
        return fallback;
    return properties.value(QStringLiteral("Locked")).toBool();
}

FullscreenBackend chooseFullscreenBackend(const QString &sessionType,
                                          const QString &platformName,
                                          bool x11DisplayPresent,
                                          bool kwinScriptAvailable,
                                          const QString &desktop)
{
    const QString st = sessionType.trimmed().toLower();
    const QString pf = platformName.trimmed().toLower();
    if (pf == QLatin1String("xcb") || st == QLatin1String("x11"))
        return FullscreenBackend::X11;
    if (st == QLatin1String("wayland") || pf.contains(QLatin1String("wayland"))) {
        const QString de = desktop.toLower();
        const bool kwinDesktop = de.contains(QLatin1String("kde"))
                || de.contains(QLatin1String("dde"))
                || de.contains(QLatin1String("deepin"))
                || de.contains(QLatin1String("ukui"));
        if (kwinScriptAvailable && kwinDesktop)
            return FullscreenBackend::KWinScript;
        return FullscreenBackend::Unsupported;
    }
    if (x11DisplayPresent)
        return FullscreenBackend::X11;
    return FullscreenBackend::Unsupported;
}

QString backendDisplayName(FullscreenBackend backend)
{
    switch (backend) {
    case FullscreenBackend::X11: return QStringLiteral("X11");
    case FullscreenBackend::KWinScript: return QStringLiteral("KWin");
    case FullscreenBackend::Unsupported: return QStringLiteral("Unsupported");
    }
    return QStringLiteral("Unsupported");
}

} // namespace PresenceParse
