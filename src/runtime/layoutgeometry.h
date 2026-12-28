/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#ifndef LAYOUTGEOMETRY_H
#define LAYOUTGEOMETRY_H

#include <QPoint>
#include <QRect>
#include <QSize>
#include <QString>
#include <QVector>

/**
 * 控件布局纯几何：九宫格锚点 + 偏移、旧 X/Y 迁移、吸附与钳制。
 * 不依赖任何窗口系统，可单独做单元测试。
 */
namespace LayoutGeometry {

enum class Anchor {
    TopLeft,
    TopCenter,
    TopRight,
    MiddleLeft,
    MiddleCenter,
    MiddleRight,
    BottomLeft,
    BottomCenter,
    BottomRight
};

enum class WidgetKind {
    Time,
    Cpu,
    Memory,
    Network,
    AudioVisualizer
};

struct Place {
    Anchor anchor;
    int offsetX;
    int offsetY;

    // 显式构造函数：Qt5 下测试工程仍按 C++11 编译，带默认成员初始化的聚合体
    // 在 C++11 里不能用花括号聚合初始化。
    Place() : anchor(Anchor::TopLeft), offsetX(0), offsetY(0) {}
    Place(Anchor a, int x, int y) : anchor(a), offsetX(x), offsetY(y) {}

    bool operator==(const Place &other) const
    {
        return anchor == other.anchor && offsetX == other.offsetX && offsetY == other.offsetY;
    }
    bool operator!=(const Place &other) const { return !(*this == other); }
};

struct LayoutSettings {
    bool snapToGrid = true;
    int gridSize = 8;
    int safeMargin = 24;
};

struct SnapOptions {
    bool enabled = true;
    int gridSize = 8;
    int safeMargin = 24;
    int magnetThreshold = 6;
    bool magnetToScreen = true;
    bool magnetToOtherWidgets = true;
};

/** 合法锚点字符串：tl/tc/tr/ml/mc/mr/bl/bc/br（大小写不敏感）。 */
Anchor anchorFromString(const QString &text, Anchor fallback = Anchor::TopLeft);
QString anchorToString(Anchor anchor);
/** 中文展示名：左上 / 上中 / 右上 / 左中 / 居中 / 右中 / 左下 / 下中 / 右下。 */
QString anchorDisplayName(Anchor anchor);
bool isValidAnchorString(const QString &text);

/** 默认布局（恢复默认时使用）：时间/网速右下，CPU/内存左上。 */
Place defaultPlace(WidgetKind kind);

/** 锚点+偏移解析为未钳制的左上角坐标。 */
QPoint resolveTopLeft(const Place &place, const QRect &screen, const QSize &widgetSize);

/** 锚点+偏移解析为最终矩形：解析后钳制在 screen 的安全边距内。 */
QRect resolveRect(const Place &place, const QRect &screen, const QSize &widgetSize, int safeMargin);

/** 未钳制解析结果是否超出安全区（会触发钳制）。 */
bool isClamped(const Place &place, const QRect &screen, const QSize &widgetSize, int safeMargin);

/** 反向：按控件中心落在屏幕九宫格哪个区域判定锚点，并反算偏移，使 resolveTopLeft 还原原左上角。 */
Place rectToAnchor(const QRect &rect, const QRect &screen);

/** 指定锚点并反算偏移，使控件保持在 rect 的左上角不动（切换锚点不改位置）。 */
Place placeForAnchor(Anchor anchor, const QRect &rect, const QRect &screen);

/** 旧配置迁移：X/Y 均为 0 时使用默认布局，否则按左上锚点+旧坐标。 */
Place migrateLegacy(int legacyX, int legacyY, WidgetKind kind);

/** 解析后写回旧键 X/Y 的值（取钳制后的左上角）。 */
QPoint legacyPosition(const Place &place, const QRect &screen, const QSize &widgetSize, int safeMargin);

/** 把矩形钳制到屏幕内并保留安全边距。 */
QRect clampRect(const QRect &rect, const QRect &screen, int margin);

/**
 * 松手吸附：先做磁性吸附（屏幕安全边距/中线/其他控件边，阈值内），再按网格对齐，
 * 最后再做一次安全区钳制。
 */
QRect snapRect(const QRect &rect, const QRect &screen, const SnapOptions &options,
               const QVector<QRect> &otherWidgets = QVector<QRect>());

/** 位置摘要：「右下 · 距右 48 · 距底 96」「居中 · 水平居中 · 垂直居中」。 */
QString describePlace(const Place &place);

/** 内嵌页面大区域窗口尺寸：按屏幕可用区域约 90% 扩展，不小于 minimum。 */
QSize largeWindowSize(const QRect &available, const QSize &minimum);

} // namespace LayoutGeometry

#endif // LAYOUTGEOMETRY_H
