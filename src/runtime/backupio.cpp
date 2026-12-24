/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#include "backupio.h"
#include "backupcodec.h"

#include <algorithm>
#include <functional>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

namespace BackupIo {

namespace {

QString trText(const char *text)
{
    return QCoreApplication::translate("BackupIo", text);
}

} // namespace

QString defaultExportDir()
{
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (!downloads.isEmpty() && QDir(downloads).exists())
        return QDir::cleanPath(downloads);
    const QString home = QDir::homePath();
    if (!home.isEmpty())
        return QDir::cleanPath(home);
    return QDir::currentPath();
}

QString backupPathFor(const QString &configPath, const QDateTime &localNow)
{
    const QFileInfo info(configPath);
    return info.absoluteDir().filePath(BackupCodec::backupFileName(localNow));
}

bool writeBytes(const QString &path, const QByteArray &data, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = trText("无法写入文件：") + file.errorString();
        return false;
    }
    const qint64 written = file.write(data);
    if (written != data.size() || !file.flush()) {
        if (error)
            *error = trText("写入文件失败（磁盘空间不足或目录不可写）");
        file.close();
        return false;
    }
    file.close();
    return true;
}

bool writeBackup(const QString &configPath, const QDateTime &localNow,
                 QString *backupPath, QString *error)
{
    if (configPath.trimmed().isEmpty()) {
        if (error)
            *error = trText("找不到配置文件位置");
        return false;
    }
    const QFileInfo configInfo(configPath);
    if (!configInfo.absoluteDir().exists()) {
        if (error)
            *error = trText("配置目录不存在");
        return false;
    }

    QByteArray snapshot;
    if (configInfo.exists()) {
        QFile file(configPath);
        if (!file.open(QIODevice::ReadOnly)) {
            if (error)
                *error = trText("无法读取当前配置：") + file.errorString();
            return false;
        }
        snapshot = file.readAll();
        file.close();
    }

    const QString target = backupPathFor(configPath, localNow);
    if (!writeBytes(target, snapshot, error))
        return false;
    if (backupPath)
        *backupPath = target;
    return true;
}

int pruneBackups(const QString &configPath, int keep)
{
    if (keep < 0)
        keep = 0;
    const QFileInfo info(configPath);
    QDir dir = info.absoluteDir();
    const QString base = info.fileName();
    if (base.isEmpty() || !dir.exists())
        return 0;

    const QRegularExpression pattern(
                QLatin1String("^") + QRegularExpression::escape(base)
                + QLatin1String("\\.bak-\\d{8}-\\d{6}$"));
    const QStringList files = dir.entryList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
    QStringList backups;
    for (const QString &name : files) {
        if (pattern.match(name).hasMatch())
            backups.append(name);
    }
    // 备份名带本地时间 yyyyMMdd-HHmmss，字典序倒序即最新在前
    std::sort(backups.begin(), backups.end(), std::greater<QString>());
    int removed = 0;
    for (int i = keep; i < backups.size(); ++i) {
        if (dir.remove(backups.at(i)))
            ++removed;
    }
    return removed;
}

bool readSettingsFile(const QString &path, QMap<QString, QString> *values, QString *error)
{
    if (!values)
        return false;
    values->clear();
    if (!QFileInfo::exists(path)) {
        if (error)
            *error = trText("配置文件不存在");
        return false;
    }
    QSettings settings(path, QSettings::IniFormat);
    if (settings.status() != QSettings::NoError) {
        if (error)
            *error = trText("配置文件格式损坏");
        return false;
    }
    const QStringList keys = settings.allKeys();
    for (const QString &key : keys)
        values->insert(key, settings.value(key).toString());
    return true;
}

QByteArray readBytes(const QString &path, qint64 maxBytes, QString *error)
{
    QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        if (error)
            *error = trText("找不到所选文件");
        return QByteArray();
    }
    if (maxBytes >= 0 && info.size() > maxBytes) {
        if (error)
            *error = trText("文件超过 512 KB 上限");
        return QByteArray();
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = trText("无法读取文件：") + file.errorString();
        return QByteArray();
    }
    const QByteArray data = file.read(maxBytes >= 0 ? maxBytes + 1 : 0);
    file.close();
    if (maxBytes >= 0 && data.size() > maxBytes) {
        if (error)
            *error = trText("文件超过 512 KB 上限");
        return QByteArray();
    }
    return data;
}

} // namespace BackupIo
