/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#ifndef BACKUPCODEC_H
#define BACKUPCODEC_H

#include <QByteArray>
#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

/**
 * 配置备份的纯逻辑：白名单/敏感过滤、JSON 生成解析、SHA-256 校验、差异、合并/替换。
 * 不读写文件、不发网络请求、不执行任何值。
 */
namespace BackupCodec {

constexpr int CurrentVersion = 1;
constexpr int MaxBytes = 512 * 1024;
constexpr int MaxOffset = 10000;

enum GroupFlag {
    GroupDisplay = 1 << 0,
    GroupPlayback = 1 << 1,
    GroupGeneral = 1 << 2,
    GroupPaths = 1 << 3,
    GroupAll = GroupDisplay | GroupPlayback | GroupGeneral | GroupPaths
};
using Groups = int;

enum class ParseError {
    None = 0,
    TooLarge,
    InvalidJson,
    NotObject,
    WrongFormat,
    UnsupportedVersion,
    MissingSettings,
    BadValue,
    ChecksumMismatch
};

struct ParsedBackup {
    bool ok = false;
    ParseError error = ParseError::None;
    QMap<QString, QString> settings;
    QString createdAt;
    QString appVersion;
    QString profile;
    int version = 0;
};

struct DiffEntry {
    enum Kind { Modified, Added, Unchanged, Ignored };
    QString key;
    QString oldValue;
    QString newValue;
    Kind kind = Unchanged;
    bool clamped = false; // 值越界已被修正
};

struct DiffResult {
    QVector<DiffEntry> entries;
    int modified = 0;
    int added = 0;
    int unchanged = 0;
    int ignored = 0;
    int fixed = 0;
};

struct ApplyResult {
    QMap<QString, QString> settings;
    QStringList writtenKeys;
    int modified = 0;
    int added = 0;
};

/** 敏感键判断（账号/密码/令牌/上传等永不导出）。 */
bool isSensitiveKey(const QString &key);
/** 是否属于所选分组的白名单（未排除敏感键）。 */
bool isWhitelistedKey(const QString &key, Groups groups);
/** 最终可导出/可导入判断：白名单内且不敏感。 */
bool isExportableKey(const QString &key, Groups groups);
/** 返回键所属第一个匹配的分组；未知返回 0。 */
int groupForKey(const QString &key);

/** 从全量配置中筛出可导出项。 */
QMap<QString, QString> collectExportable(const QMap<QString, QString> &allSettings, Groups groups);

/** 校验并修正单个值；clamped 非空时输出是否发生修正。 */
QString sanitizeValue(const QString &key, const QString &value, bool *clamped = nullptr);

/** 生成 .fanta.json 文本（含 checksum）。 */
QByteArray buildBackup(const QMap<QString, QString> &allSettings, Groups groups,
                       const QString &createdAtIso, const QString &appVersion,
                       const QString &profile = QStringLiteral("custom"));

/** 解析并校验备份文本。 */
ParsedBackup parseBackup(const QByteArray &data);
QString parseErrorText(ParseError error);

/** 对比当前配置与导入项（仅统计白名单内键，其余计入 ignored）。 */
DiffResult diffSettings(const QMap<QString, QString> &current,
                        const QMap<QString, QString> &incoming,
                        Groups groups);

/**
 * 计算导入后的配置：
 * Merge：只写入 incoming 中可导出键；
 * Replace：先清空所选分组可导出范围内的当前键（恢复默认），再写入 incoming。
 * 敏感键与范围外键永远不动。
 */
ApplyResult applyIncoming(const QMap<QString, QString> &current,
                          const QMap<QString, QString> &incoming,
                          Groups groups, bool replace);

QString suggestedExportFileName(const QDateTime &localNow);
QString backupFileName(const QDateTime &localNow);

} // namespace BackupCodec

#endif // BACKUPCODEC_H
