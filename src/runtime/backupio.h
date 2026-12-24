/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#ifndef BACKUPIO_H
#define BACKUPIO_H

#include <QByteArray>
#include <QDateTime>
#include <QMap>
#include <QString>

/**
 * 配置备份的文件层：备份文件命名/复制/清理、整份 INI 读写。
 * 不修改 IniManager 内存状态，撤回/写入由调用方通过 IniManager 完成。
 */
namespace BackupIo {

constexpr int KeepBackups = 5;

/** 默认导出目录：~/Downloads（不存在时退回主目录）。 */
QString defaultExportDir();

/** config.ini.bak-YYYYMMDD-HHMMSS 的完整路径（与 config.ini 同目录）。 */
QString backupPathFor(const QString &configPath, const QDateTime &localNow);

/** 读取当前 config.ini 并写入一份自动备份；config 尚不存在时写空快照。 */
bool writeBackup(const QString &configPath, const QDateTime &localNow,
                 QString *backupPath = nullptr, QString *error = nullptr);

/** 只清理符合 config.ini.bak-YYYYMMDD-HHMMSS 命名的旧备份，保留最新 keep 份。返回删除数量。 */
int pruneBackups(const QString &configPath, int keep = KeepBackups);

/** 读取并解析整份 INI 为 key → string 映射。 */
bool readSettingsFile(const QString &path, QMap<QString, QString> *values,
                      QString *error = nullptr);

/** 读取整份文件并限制最大字节数（用于导入卡片给出明确错误）。 */
QByteArray readBytes(const QString &path, qint64 maxBytes, QString *error = nullptr);

/** 写入整份文件（覆盖），失败时给出错误文本。 */
bool writeBytes(const QString &path, const QByteArray &data, QString *error = nullptr);

} // namespace BackupIo

#endif // BACKUPIO_H
