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
#include "displayplanner.h"
#include "runtime/wallpapertypes.h"

#include <algorithm>

QString displayModeToString(DisplayMode mode)
{
    switch (mode) {
    case DisplayMode::Copy:      return QStringLiteral("Copy");
    case DisplayMode::Extend:    return QStringLiteral("Extend");
    case DisplayMode::PerScreen: return QStringLiteral("PerScreen");
    case DisplayMode::Manual:    return QStringLiteral("Manual");
    }
    return QStringLiteral("Copy");
}

DisplayMode displayModeFromString(const QString &text, DisplayMode fallback)
{
    const QString s = text.trimmed();
    if (s.isEmpty())
        return fallback;
    if (s.compare(QLatin1String("Copy"), Qt::CaseInsensitive) == 0)
        return DisplayMode::Copy;
    if (s.compare(QLatin1String("Extend"), Qt::CaseInsensitive) == 0
            || s.compare(QLatin1String("layout"), Qt::CaseInsensitive) == 0)
        return DisplayMode::Extend;
    if (s.compare(QLatin1String("PerScreen"), Qt::CaseInsensitive) == 0)
        return DisplayMode::PerScreen;
    if (s.compare(QLatin1String("Manual"), Qt::CaseInsensitive) == 0)
        return DisplayMode::Manual;
    return fallback;
}

QRect localRectForScreen(const QRect &globalRect, const QRect &screenGeometry)
{
    return globalRect.translated(-screenGeometry.topLeft());
}

QRect virtualDesktopRect(const QVector<ScreenDescriptor> &screens)
{
    QRect result;
    bool first = true;
    for (const ScreenDescriptor &d : screens) {
        if (first) {
            result = d.geometry;
            first = false;
        } else {
            result = result.united(d.geometry);
        }
    }
    return result;
}

namespace DisplayPlanner {

QString resolveAudioScreenKey(const ScreenTopologySnapshot &topology,
                              const QString &audioScreenKey)
{
    const ScreenDescriptor *primary = topology.primary();
    if (!primary)
        return QString();
    if (audioScreenKey.isEmpty()
            || audioScreenKey.compare(QLatin1String("primary"), Qt::CaseInsensitive) == 0)
        return primary->key;
    return topology.findByKey(audioScreenKey) ? audioScreenKey : primary->key;
}

void applyDecoderBudget(QVector<DisplayPlan> &plans, int maxConcurrentVideoDecoders)
{
    if (maxConcurrentVideoDecoders <= 0)
        return;
    for (DisplayPlan &p : plans)
        p.staticDegraded = false;

    // 主屏优先占用解码预算，超出预算的副屏依次降级为静态首帧
    QVector<int> order;
    for (int i = 0; i < plans.size(); ++i)
        if (plans[i].isPrimary)
            order.append(i);
    for (int i = 0; i < plans.size(); ++i)
        if (!plans[i].isPrimary)
            order.append(i);

    int active = 0;
    for (int idx : order) {
        DisplayPlan &p = plans[idx];
        if (!p.visible || p.source.isEmpty())
            continue;
        const WallpaperMediaKind kind = WallpaperTypes::classifyPath(p.source);
        const bool isDecoderMedia = (kind == WallpaperMediaKind::Video
                                     || kind == WallpaperMediaKind::Apng
                                     || kind == WallpaperMediaKind::AnimatedImage);
        if (!isDecoderMedia)
            continue;
        if (active >= maxConcurrentVideoDecoders) {
            p.staticDegraded = true;
        } else {
            ++active;
        }
    }
}

QVector<DisplayPlan> plan(const PlannerInput &input)
{
    QVector<DisplayPlan> plans;
    const ScreenTopologySnapshot &topo = input.topology;
    if (topo.isEmpty())
        return plans;

    const QString audioKey = resolveAudioScreenKey(topo, input.audioScreenKey);
    const QRect virtualDesktop = virtualDesktopRect(topo.screens);

    QString manualTargetKey = input.manualScreenKey;
    if (manualTargetKey.isEmpty() && topo.primary())
        manualTargetKey = topo.primary()->key;
    if (!topo.findByKey(manualTargetKey) && topo.primary())
        manualTargetKey = topo.primary()->key;

    for (const ScreenDescriptor &d : topo.screens) {
        DisplayPlan p;
        p.screenKey = d.key;
        p.screenName = d.name;
        p.screenGeometry = d.geometry;
        p.localViewport = QRect(0, 0, d.geometry.width(), d.geometry.height());
        p.isPrimary = d.isPrimary;
        p.muted = (d.key != audioKey);
        p.visible = true;

        switch (input.mode) {
        case DisplayMode::Copy:
            p.source = input.defaultSource;
            break;
        case DisplayMode::Extend:
            p.source = input.defaultSource;
            p.sourceRect = d.geometry.translated(-virtualDesktop.topLeft());
            break;
        case DisplayMode::PerScreen:
            p.source = input.perScreenSources.value(d.key, input.defaultSource);
            break;
        case DisplayMode::Manual:
            p.source = input.defaultSource;
            if (d.key == manualTargetKey) {
                p.localViewport = localRectForScreen(input.manualRect, d.geometry);
            } else {
                // 旧行为：手动模式下其他屏无独立媒体
                p.visible = false;
            }
            break;
        }
        plans.append(p);
    }

    applyDecoderBudget(plans, input.maxConcurrentVideoDecoders);
    return plans;
}

} // namespace DisplayPlanner
