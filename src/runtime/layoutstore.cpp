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
#include "layoutstore.h"
#include "../ini/inimanager.h"

#include <QCoreApplication>
#include <QtGlobal>

namespace LayoutStore {

QString prefixFor(LayoutGeometry::WidgetKind kind)
{
    switch (kind) {
    case LayoutGeometry::WidgetKind::Time:
        return QStringLiteral("TimeDisplay");
    case LayoutGeometry::WidgetKind::Cpu:
        return QStringLiteral("CpuDisplay");
    case LayoutGeometry::WidgetKind::Memory:
        return QStringLiteral("MemoryDisplay");
    case LayoutGeometry::WidgetKind::Network:
        return QStringLiteral("NetworkDisplay");
    case LayoutGeometry::WidgetKind::AudioVisualizer:
        return QStringLiteral("AudioDisplay");
    }
    return QStringLiteral("TimeDisplay");
}

QString displayName(LayoutGeometry::WidgetKind kind)
{
    switch (kind) {
    case LayoutGeometry::WidgetKind::Time:
        return QCoreApplication::translate("LayoutStore", "时间");
    case LayoutGeometry::WidgetKind::Cpu:
        return QCoreApplication::translate("LayoutStore", "CPU");
    case LayoutGeometry::WidgetKind::Memory:
        return QCoreApplication::translate("LayoutStore", "内存");
    case LayoutGeometry::WidgetKind::Network:
        return QCoreApplication::translate("LayoutStore", "网速");
    case LayoutGeometry::WidgetKind::AudioVisualizer:
        return QCoreApplication::translate("LayoutStore", "音频");
    }
    return QString();
}

LayoutGeometry::LayoutSettings loadSettings()
{
    IniManager *ini = IniManager::instance();
    LayoutGeometry::LayoutSettings s;
    s.snapToGrid = ini->value("Layout/SnapToGrid", true).toBool();
    int grid = ini->value("Layout/GridSize", 8).toInt();
    if (grid != 4 && grid != 8 && grid != 16)
        grid = 8;
    s.gridSize = grid;
    s.safeMargin = qBound(0, ini->value("Layout/SafeMargin", 24).toInt(), 200);
    return s;
}

void saveSettings(const LayoutGeometry::LayoutSettings &settings)
{
    IniManager *ini = IniManager::instance();
    LayoutGeometry::LayoutSettings s = settings;
    if (s.gridSize != 4 && s.gridSize != 8 && s.gridSize != 16)
        s.gridSize = 8;
    s.safeMargin = qBound(0, s.safeMargin, 200);
    ini->setValue("Layout/Version", 2);
    ini->setValue("Layout/SnapToGrid", s.snapToGrid);
    ini->setValue("Layout/GridSize", s.gridSize);
    ini->setValue("Layout/SafeMargin", s.safeMargin);
    ini->sync();
}

LayoutGeometry::Place loadPlace(LayoutGeometry::WidgetKind kind)
{
    IniManager *ini = IniManager::instance();
    const QString prefix = prefixFor(kind);
    const QString anchorStr = ini->value(prefix + "/Anchor").toString();
    if (!LayoutGeometry::isValidAnchorString(anchorStr)) {
        const int legacyX = ini->value(prefix + "/X", 0).toInt();
        const int legacyY = ini->value(prefix + "/Y", 0).toInt();
        return LayoutGeometry::migrateLegacy(legacyX, legacyY, kind);
    }
    LayoutGeometry::Place p;
    p.anchor = LayoutGeometry::anchorFromString(anchorStr);
    p.offsetX = qBound(-10000, ini->value(prefix + "/OffsetX", 0).toInt(), 10000);
    p.offsetY = qBound(-10000, ini->value(prefix + "/OffsetY", 0).toInt(), 10000);
    return p;
}

void savePlace(LayoutGeometry::WidgetKind kind, const LayoutGeometry::Place &place,
               const QPoint &legacyTopLeft)
{
    IniManager *ini = IniManager::instance();
    const QString prefix = prefixFor(kind);
    ini->setValue(prefix + "/Anchor", LayoutGeometry::anchorToString(place.anchor));
    ini->setValue(prefix + "/OffsetX", place.offsetX);
    ini->setValue(prefix + "/OffsetY", place.offsetY);
    ini->setValue(prefix + "/X", legacyTopLeft.x());
    ini->setValue(prefix + "/Y", legacyTopLeft.y());
    ini->setValue("Layout/Version", 2);
    ini->sync();
}

QSize defaultSize(LayoutGeometry::WidgetKind kind)
{
    switch (kind) {
    case LayoutGeometry::WidgetKind::Time: {
        const int fontSize = IniManager::instance()->value("TimeDisplay/FontSize", 25).toInt();
        const double scale = qBound(0.6, fontSize / 25.0, 2.5);
        return QSize(qRound(460 * scale), qRound(108 * scale));
    }
    case LayoutGeometry::WidgetKind::Cpu:
        return QSize(224, 144);
    case LayoutGeometry::WidgetKind::Memory:
        return QSize(224, 144);
    case LayoutGeometry::WidgetKind::Network:
        return QSize(460, 112);
    case LayoutGeometry::WidgetKind::AudioVisualizer:
        return QSize(560, 160);
    }
    return QSize(224, 144);
}

QSize storedSize(LayoutGeometry::WidgetKind kind)
{
    IniManager *ini = IniManager::instance();
    const QString prefix = prefixFor(kind);
    const int w = ini->value(prefix + "/Width", 0).toInt();
    const int h = ini->value(prefix + "/Height", 0).toInt();
    if (w > 0 && h > 0)
        return QSize(w, h);
    return defaultSize(kind);
}

bool storedVisible(LayoutGeometry::WidgetKind kind)
{
    return IniManager::instance()->value(prefixFor(kind) + "/Visible", false).toBool();
}

QRect resolveOnScreen(LayoutGeometry::WidgetKind kind, const QSize &widgetSize, const QRect &screen)
{
    const LayoutGeometry::LayoutSettings s = loadSettings();
    const LayoutGeometry::Place p = loadPlace(kind);
    return LayoutGeometry::resolveRect(p, screen, widgetSize, s.safeMargin);
}

} // namespace LayoutStore
