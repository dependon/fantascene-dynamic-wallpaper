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
#ifndef LAYOUTSTORE_H
#define LAYOUTSTORE_H

#include "layoutgeometry.h"

/**
 * 布局配置读写：把 LayoutGeometry 的锚点模型落到 config.ini。
 * 读：优先 Anchor/OffsetX/OffsetY；缺失时按旧 X/Y 迁移（写回同时保留旧键，降级不丢位置）。
 */
namespace LayoutStore {

QString prefixFor(LayoutGeometry::WidgetKind kind);
QString displayName(LayoutGeometry::WidgetKind kind);

LayoutGeometry::LayoutSettings loadSettings();
void saveSettings(const LayoutGeometry::LayoutSettings &settings);

LayoutGeometry::Place loadPlace(LayoutGeometry::WidgetKind kind);
/** 写回锚点/偏移；legacyTopLeft 为解析后的左上角，同时写入旧 X/Y 兼容键。 */
void savePlace(LayoutGeometry::WidgetKind kind, const LayoutGeometry::Place &place,
               const QPoint &legacyTopLeft);

/** 控件当前尺寸：优先读取配置的 Width/Height，缺失时按各控件默认规则计算。 */
QSize storedSize(LayoutGeometry::WidgetKind kind);
QSize defaultSize(LayoutGeometry::WidgetKind kind);
bool storedVisible(LayoutGeometry::WidgetKind kind);

/** 读取配置并按锚点解析出控件矩形。 */
QRect resolveOnScreen(LayoutGeometry::WidgetKind kind, const QSize &widgetSize, const QRect &screen);

} // namespace LayoutStore

#endif // LAYOUTSTORE_H
