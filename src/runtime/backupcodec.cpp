/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#include "backupcodec.h"
#include "multiscreen/screenconfig.h"
#include "playbackpolicy.h"

#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSet>
#include <QSharedPointer>

namespace BackupCodec {

namespace {

const QString kFormat = QStringLiteral("fantascene-backup");

const QStringList &displayPrefixes()
{
    static const QStringList p = {
        QStringLiteral("TimeDisplay/"), QStringLiteral("CpuDisplay/"),
        QStringLiteral("MemoryDisplay/"), QStringLiteral("NetworkDisplay/"),
        QStringLiteral("AudioDisplay/"),
        QStringLiteral("MonitorStyle/"), QStringLiteral("Layout/"),
        QStringLiteral("Effects/"), QStringLiteral("Render/"),
        QStringLiteral("Transition/")
    };
    return p;
}

const QStringList &playbackPrefixes()
{
    static const QStringList p = {
        QStringLiteral("Playback/"), QStringLiteral("Power/"), QStringLiteral("Session/")
    };
    return p;
}

const QStringList &generalPrefixes()
{
    static const QStringList p = {
        QStringLiteral("MoreSetting/"), QStringLiteral("Theme/"),
        QStringLiteral("WallPaper/"), QStringLiteral("Wallpaper/"),
        QStringLiteral("Media/"), QStringLiteral("Download/"), QStringLiteral("App/"),
        QStringLiteral("Slideshow/")
    };
    return p;
}

const QStringList &pathKeys()
{
    static const QStringList p = {
        QStringLiteral("WallPaper/ScreenProfiles"),
        QStringLiteral("WallPaper/defaultPath1"), QStringLiteral("WallPaper/defaultPath2"),
        QStringLiteral("Movie/localPath"), QStringLiteral("Movie/playlistPath"),
        QStringLiteral("WallPaper/wallpaperEnginePath")
    };
    return p;
}

bool hasPrefix(const QString &key, const QStringList &prefixes)
{
    for (const QString &p : prefixes) {
        if (key.startsWith(p))
            return true;
    }
    return false;
}

QString canonicalBytes(const QJsonObject &rootWithoutChecksum)
{
    return QString::fromUtf8(QJsonDocument(rootWithoutChecksum).toJson(QJsonDocument::Compact));
}

QString sha256Prefixed(const QByteArray &bytes)
{
    const QByteArray digest = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
    return QStringLiteral("sha256:") + QString::fromLatin1(digest.toHex());
}

bool parseBoolStrict(const QString &value, bool fallback, bool *clamped)
{
    const QString v = value.trimmed().toLower();
    if (v == QLatin1String("true") || v == QLatin1String("1") || v == QLatin1String("yes"))
        return true;
    if (v == QLatin1String("false") || v == QLatin1String("0") || v == QLatin1String("no"))
        return false;
    if (clamped)
        *clamped = true;
    return fallback;
}

} // namespace

bool isSensitiveKey(const QString &key)
{
    static const QStringList blockedPrefixes = {
        QStringLiteral("Upload/"), QStringLiteral("Online/"), QStringLiteral("Hub/")
    };
    for (const QString &p : blockedPrefixes) {
        if (key.startsWith(p, Qt::CaseInsensitive))
            return true;
    }
    static const QStringList blockedWords = {
        QStringLiteral("password"), QStringLiteral("passwd"), QStringLiteral("token"),
        QStringLiteral("secret"), QStringLiteral("cookie"), QStringLiteral("auth"),
        QStringLiteral("credential"), QStringLiteral("apikey")
    };
    const QString lower = key.toLower();
    for (const QString &w : blockedWords) {
        if (lower.contains(w))
            return true;
    }
    return false;
}

int groupForKey(const QString &key)
{
    if (pathKeys().contains(key))
        return GroupPaths;
    if (hasPrefix(key, displayPrefixes()))
        return GroupDisplay;
    if (hasPrefix(key, playbackPrefixes()))
        return GroupPlayback;
    if (hasPrefix(key, generalPrefixes()))
        return GroupGeneral;
    return 0;
}

bool isWhitelistedKey(const QString &key, Groups groups)
{
    const int g = groupForKey(key);
    return g != 0 && (groups & g) != 0;
}

bool isExportableKey(const QString &key, Groups groups)
{
    return isWhitelistedKey(key, groups) && !isSensitiveKey(key);
}

QMap<QString, QString> collectExportable(const QMap<QString, QString> &allSettings, Groups groups)
{
    QMap<QString, QString> out;
    for (auto it = allSettings.constBegin(); it != allSettings.constEnd(); ++it) {
        if (isExportableKey(it.key(), groups))
            out.insert(it.key(), it.value());
    }
    return out;
}

QString sanitizeValue(const QString &key, const QString &value, bool *clamped)
{
    if (clamped)
        *clamped = false;
    auto markClamped = [clamped]() { if (clamped) *clamped = true; };

    // 多屏 v2 配置：严格 JSON 结构/大小/字段校验，损坏值直接丢弃而非带入备份
    if (key == QStringLiteral("WallPaper/ScreenProfiles")) {
        ScreenConfig parsed;
        if (ScreenConfigStore::parse(value.toUtf8(), &parsed))
            return QString::fromUtf8(ScreenConfigStore::serialize(parsed));
        markClamped();
        return QString();
    }

    // 锚点字符串
    if (key.endsWith(QLatin1String("/Anchor"))) {
        const QString v = value.trimmed().toLower();
        static const QStringList valid = { "tl", "tc", "tr", "ml", "mc", "mr", "bl", "bc", "br" };
        if (valid.contains(v))
            return v;
        markClamped();
        return QStringLiteral("tl");
    }

    // 布尔开关
    static const QSet<QString> boolKeys = {
        QStringLiteral("Playback/AutoPauseFullscreen"),
        QStringLiteral("Playback/AutoPauseAppsOnly"),
        QStringLiteral("Playback/StaticFallback"),
        QStringLiteral("Power/LowBatteryPause"),
        QStringLiteral("Power/PauseOnBattery"),
        QStringLiteral("Session/PauseOnLock"),
        QStringLiteral("Session/PauseOnSleep"),
        QStringLiteral("Session/ResumeFadeIn"),
        QStringLiteral("Layout/SnapToGrid"),
        QStringLiteral("MonitorStyle/CardEnabled"),
        QStringLiteral("TimeDisplay/CardEnabled"),
        QStringLiteral("CpuDisplay/CardEnabled"),
        QStringLiteral("MemoryDisplay/CardEnabled"),
        QStringLiteral("NetworkDisplay/CardEnabled"),
        QStringLiteral("AudioDisplay/CardEnabled"),
        QStringLiteral("AudioDisplay/Visible"),
        QStringLiteral("Slideshow/Enabled")
    };
    if (boolKeys.contains(key)) {
        const bool fallback = !key.endsWith(QLatin1String("/CardEnabled"))
                && key != QLatin1String("Playback/AutoPauseAppsOnly")
                && key != QLatin1String("Power/LowBatteryPause")
                && key != QLatin1String("Power/PauseOnBattery")
                && key != QLatin1String("Slideshow/Enabled");
        const QString lv = value.trimmed().toLower();
        const bool v = parseBoolStrict(value, fallback, clamped);
        return v ? QStringLiteral("true") : QStringLiteral("false");
    }

    if (key == QLatin1String("Power/BatteryFpsLimit")) {
        bool ok = false;
        const int raw = value.trimmed().toInt(&ok);
        const int norm = normalizeFpsLimit(ok ? raw : 30);
        if (!ok || norm != raw)
            markClamped();
        return QString::number(norm);
    }

    // 整数范围表：key → (min, max, fallback)
    struct IntRule { const char *key; int min; int max; int fallback; };
    static const IntRule intRules[] = {
        { "Playback/FullscreenEnterDelayMs", 0, 2000, 400 },
        { "Playback/FullscreenExitDelayMs", 0, 5000, 1200 },
        { "Playback/ResumeWatchdogMs", 200, 30000, 3000 },
        { "Power/LowBatteryThreshold", 5, 50, 15 },
        { "Layout/Version", 1, 2, 2 },
        { "Layout/SafeMargin", 0, 200, 24 },
        { "Effects/Brightness", -100, 100, 0 },
        { "Effects/Contrast", -100, 100, 0 },
        { "Effects/Saturation", -100, 100, 0 },
        { "Effects/Gamma", -100, 100, 0 },
        { "Effects/Sharpen", 0, 100, 0 },
        { "Effects/Blur", 0, 100, 0 },
        { "Effects/Dim", 0, 100, 0 },
        { "Render/FillMode", 0, 3, 1 },
        { "Transition/Type", 0, 2, 1 },
        { "Transition/DurationMs", 100, 2000, 300 },
        { "Slideshow/IntervalSec", 5, 3600, 60 },
        { "Slideshow/Order", 0, 1, 0 }
    };
    for (const IntRule &rule : intRules) {
        if (key == QLatin1String(rule.key)) {
            bool ok = false;
            const int raw = value.trimmed().toInt(&ok);
            const int v = ok ? qBound(rule.min, raw, rule.max) : rule.fallback;
            if (!ok || v != raw)
                markClamped();
            return QString::number(v);
        }
    }

    if (key == QLatin1String("Layout/GridSize")) {
        bool ok = false;
        const int raw = value.trimmed().toInt(&ok);
        int v = 8;
        if (ok) {
            if (raw <= 4)
                v = 4;
            else if (raw <= 8)
                v = 8;
            else
                v = 16;
        }
        if (!ok || v != raw)
            markClamped();
        return QString::number(v);
    }

    // 四控件偏移：*/OffsetX、*/OffsetY
    if (key.startsWith(QLatin1String("TimeDisplay/"))
            || key.startsWith(QLatin1String("CpuDisplay/"))
            || key.startsWith(QLatin1String("MemoryDisplay/"))
            || key.startsWith(QLatin1String("NetworkDisplay/"))
            || key.startsWith(QLatin1String("AudioDisplay/"))) {
        if (key.endsWith(QLatin1String("/OffsetX")) || key.endsWith(QLatin1String("/OffsetY"))) {
            bool ok = false;
            const int raw = value.trimmed().toInt(&ok);
            const int v = ok ? qBound(-MaxOffset, raw, MaxOffset) : 0;
            if (!ok || v != raw)
                markClamped();
            return QString::number(v);
        }
        if (key.endsWith(QLatin1String("/X")) || key.endsWith(QLatin1String("/Y"))) {
            bool ok = false;
            const int raw = value.trimmed().toInt(&ok);
            const int v = ok ? qBound(-MaxOffset, raw, MaxOffset) : 0;
            if (!ok || v != raw)
                markClamped();
            return QString::number(v);
        }
    }
    return value;
}

QByteArray buildBackup(const QMap<QString, QString> &allSettings, Groups groups,
                       const QString &createdAtIso, const QString &appVersion,
                       const QString &profile)
{
    const QMap<QString, QString> filtered = collectExportable(allSettings, groups);
    QJsonObject settingsObj;
    for (auto it = filtered.constBegin(); it != filtered.constEnd(); ++it)
        settingsObj.insert(it.key(), it.value());

    QJsonObject root;
    root.insert(QStringLiteral("format"), kFormat);
    root.insert(QStringLiteral("version"), CurrentVersion);
    root.insert(QStringLiteral("createdAt"), createdAtIso);
    root.insert(QStringLiteral("appVersion"), appVersion);
    root.insert(QStringLiteral("profile"), profile);
    root.insert(QStringLiteral("settings"), settingsObj);

    const QString checksum = sha256Prefixed(QJsonDocument(root).toJson(QJsonDocument::Compact));
    root.insert(QStringLiteral("checksum"), checksum);
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

ParsedBackup parseBackup(const QByteArray &data)
{
    ParsedBackup result;
    if (data.size() > MaxBytes) {
        result.error = ParseError::TooLarge;
        return result;
    }
    if (data.trimmed().isEmpty()) {
        result.error = ParseError::InvalidJson;
        return result;
    }
    QJsonParseError jsonError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &jsonError);
    if (jsonError.error != QJsonParseError::NoError) {
        result.error = ParseError::InvalidJson;
        return result;
    }
    if (!doc.isObject()) {
        result.error = ParseError::NotObject;
        return result;
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != kFormat) {
        result.error = ParseError::WrongFormat;
        return result;
    }
    const QJsonValue versionVal = root.value(QStringLiteral("version"));
    if (!versionVal.isDouble()) {
        result.error = ParseError::UnsupportedVersion;
        return result;
    }
    const int version = versionVal.toInt(-1);
    if (version < 1 || version > CurrentVersion) {
        result.error = ParseError::UnsupportedVersion;
        return result;
    }
    if (!root.value(QStringLiteral("settings")).isObject()) {
        result.error = ParseError::MissingSettings;
        return result;
    }

    const QString given = root.value(QStringLiteral("checksum")).toString();
    QJsonObject withoutChecksum = root;
    withoutChecksum.remove(QStringLiteral("checksum"));
    const QString expected = sha256Prefixed(QJsonDocument(withoutChecksum).toJson(QJsonDocument::Compact));
    if (given.isEmpty() || given.compare(expected, Qt::CaseInsensitive) != 0) {
        result.error = ParseError::ChecksumMismatch;
        return result;
    }

    const QJsonObject settingsObj = root.value(QStringLiteral("settings")).toObject();
    QMap<QString, QString> settings;
    for (auto it = settingsObj.constBegin(); it != settingsObj.constEnd(); ++it) {
        if (!it.value().isString()) {
            result.error = ParseError::BadValue;
            return result;
        }
        settings.insert(it.key(), it.value().toString());
    }

    result.ok = true;
    result.error = ParseError::None;
    result.version = version;
    result.createdAt = root.value(QStringLiteral("createdAt")).toString();
    result.appVersion = root.value(QStringLiteral("appVersion")).toString();
    result.profile = root.value(QStringLiteral("profile")).toString();
    result.settings = settings;
    return result;
}

QString parseErrorText(ParseError error)
{
    switch (error) {
    case ParseError::None: return QString();
    case ParseError::TooLarge: return QStringLiteral("文件超过 512 KB 上限");
    case ParseError::InvalidJson: return QStringLiteral("文件不是合法的 JSON");
    case ParseError::NotObject: return QStringLiteral("文件内容不是对象");
    case ParseError::WrongFormat: return QStringLiteral("不是星火壁纸备份文件");
    case ParseError::UnsupportedVersion: return QStringLiteral("备份文件版本不受支持");
    case ParseError::MissingSettings: return QStringLiteral("缺少 settings 字段");
    case ParseError::BadValue: return QStringLiteral("设置值必须是字符串");
    case ParseError::ChecksumMismatch: return QStringLiteral("文件校验失败，可能已被修改或损坏");
    }
    return QStringLiteral("未知错误");
}

DiffResult diffSettings(const QMap<QString, QString> &current,
                        const QMap<QString, QString> &incoming,
                        Groups groups)
{
    DiffResult result;
    for (auto it = incoming.constBegin(); it != incoming.constEnd(); ++it) {
        const QString &key = it.key();
        if (!isExportableKey(key, groups)) {
            DiffEntry e;
            e.key = key;
            e.oldValue = current.value(key);
            e.newValue = it.value();
            e.kind = DiffEntry::Ignored;
            result.entries.append(e);
            ++result.ignored;
            continue;
        }
        bool clamped = false;
        const QString sanitized = sanitizeValue(key, it.value(), &clamped);
        DiffEntry e;
        e.key = key;
        e.oldValue = current.value(key);
        e.newValue = sanitized;
        e.clamped = clamped;
        if (clamped)
            ++result.fixed;
        if (!current.contains(key)) {
            e.kind = DiffEntry::Added;
            ++result.added;
        } else if (current.value(key) == sanitized) {
            e.kind = DiffEntry::Unchanged;
            ++result.unchanged;
        } else {
            e.kind = DiffEntry::Modified;
            ++result.modified;
        }
        result.entries.append(e);
    }
    return result;
}

ApplyResult applyIncoming(const QMap<QString, QString> &current,
                          const QMap<QString, QString> &incoming,
                          Groups groups, bool replace)
{
    ApplyResult result;
    result.settings = current;
    if (replace) {
        for (auto it = result.settings.begin(); it != result.settings.end();) {
            if (isExportableKey(it.key(), groups))
                it = result.settings.erase(it);
            else
                ++it;
        }
    }

    QStringList keys = incoming.keys();
    keys.sort();
    for (const QString &key : keys) {
        if (!isExportableKey(key, groups))
            continue;
        if (key == QStringLiteral("WallPaper/ScreenProfiles")
                && !ScreenConfigStore::validateBackupValue(key, incoming.value(key))) {
            continue; // 损坏的多屏配置不覆盖现有正确配置
        }
        const QString value = sanitizeValue(key, incoming.value(key));
        if (!result.settings.contains(key)) {
            ++result.added;
        } else if (result.settings.value(key) != value) {
            ++result.modified;
        } else {
            // 值相同仍写入（Replace 场景下 Key 刚刚被清掉会走 added 分支）
            continue;
        }
        result.settings.insert(key, value);
        result.writtenKeys.append(key);
    }
    return result;
}

QString suggestedExportFileName(const QDateTime &localNow)
{
    return QStringLiteral("fantascene-%1.fanta.json")
            .arg(localNow.toString(QStringLiteral("yyyyMMdd-HHmm")));
}

QString backupFileName(const QDateTime &localNow)
{
    return QStringLiteral("config.ini.bak-%1")
            .arg(localNow.toString(QStringLiteral("yyyyMMdd-HHmmss")));
}

} // namespace BackupCodec
