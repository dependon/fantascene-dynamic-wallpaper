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
#ifndef SCREENCONFIG_H
#define SCREENCONFIG_H

#include "displayplanner.h"
#include "screentopology.h"

#include <QByteArray>
#include <QHash>
#include <QRect>
#include <QString>
#include <QVariant>
#include <QVector>

struct ScreenProfile
{
    QString key;          // 稳定 ScreenId
    int tier = 3;         // 1/2/3
    QString lastName;     // 上次连接器名，用于重绑定
    QRect lastGeometry;   // 上次几何，用于同型号多屏消歧
    QString source;       // 壁纸路径/URL
    int fillMode = 0;
    double aspect = 1.0;
    bool muted = false;
    int volumePercent = 0;
};

struct ScreenConfig
{
    int version = 2;
    DisplayMode mode = DisplayMode::Copy;
    QString defaultSource;
    QString secondarySource; // 兼容旧版「非主屏共享一路源」（IsPath2）
    QString audioScreen = QStringLiteral("primary");
    QString fullScreenPolicy = QStringLiteral("any");
    QString widgetScreens = QStringLiteral("primary");
    int maxConcurrentVideoDecoders = 4;
    int maxConcurrentWebPages = 2;
    QVector<ScreenProfile> screens;
};

/** 旧版 ini 键集合，用于一次性迁移。 */
struct LegacyScreenSettings
{
    QString mode;
    QString currentPath;
    QString currentPath2;
    bool isPath2 = false;
    QString defaultPath1;
    QString defaultPath2;
    QRect manualRect;
};

class ScreenConfigStore
{
public:
    static const int kMaxBytes = 256 * 1024;
    static const int kMaxScreens = 32;
    static const int kMaxStringLength = 4096;

    static bool parse(const QByteArray &json, ScreenConfig *out, QString *error = nullptr);
    static QByteArray serialize(const ScreenConfig &config);

    /** 从旧键迁移；IsPath2=true 且有副屏源时升级为 PerScreen。 */
    static ScreenConfig migrateLegacy(const LegacyScreenSettings &legacy);

    /** 双写：返回应继续写入旧 ini 的键值，保证旧备份/脚本兼容。 */
    static QHash<QString, QVariant> legacyKeys(const ScreenConfig &config);

    /** 提取已保存的屏幕绑定用于重绑定。 */
    static QVector<ScreenIdentity::SavedBinding> savedBindings(const ScreenConfig &config);

    /** 根据当前拓扑重绑定 profile.key；未命中项保留，待屏幕插回恢复。 */
    static ScreenConfig rebindConfig(const ScreenConfig &config,
                                     const ScreenTopologySnapshot &topology);

    /** 按 config 与当前拓扑计算每屏源（profile 优先，其次旧副屏组源，最后默认源）。 */
    static QHash<QString, QString> sourcesFor(const ScreenConfig &config,
                                              const ScreenTopologySnapshot &topology);

    /** 备份文件 value 校验：仅放行的 ScreenProfiles 键走严格 JSON 校验。 */
    static bool validateBackupValue(const QString &key, const QString &value);
};

#endif // SCREENCONFIG_H
