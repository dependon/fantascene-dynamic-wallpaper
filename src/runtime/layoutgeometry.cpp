/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#include "layoutgeometry.h"

#include <QtGlobal>
#include <QStringList>
#include <cmath>

namespace LayoutGeometry {

namespace {

int horizontalRegion(Anchor a)
{
    switch (a) {
    case Anchor::TopLeft:
    case Anchor::MiddleLeft:
    case Anchor::BottomLeft:
        return 0;
    case Anchor::TopCenter:
    case Anchor::MiddleCenter:
    case Anchor::BottomCenter:
        return 1;
    default:
        return 2;
    }
}

int verticalRegion(Anchor a)
{
    switch (a) {
    case Anchor::TopLeft:
    case Anchor::TopCenter:
    case Anchor::TopRight:
        return 0;
    case Anchor::MiddleLeft:
    case Anchor::MiddleCenter:
    case Anchor::MiddleRight:
        return 1;
    default:
        return 2;
    }
}

Anchor anchorFromRegions(int h, int v)
{
    static const Anchor table[3][3] = {
        { Anchor::TopLeft, Anchor::TopCenter, Anchor::TopRight },
        { Anchor::MiddleLeft, Anchor::MiddleCenter, Anchor::MiddleRight },
        { Anchor::BottomLeft, Anchor::BottomCenter, Anchor::BottomRight }
    };
    return table[qBound(0, v, 2)][qBound(0, h, 2)];
}

} // namespace

bool isValidAnchorString(const QString &text)
{
    static const char *const kNames[] = { "tl", "tc", "tr", "ml", "mc", "mr", "bl", "bc", "br" };
    const QString t = text.trimmed().toLower();
    for (const char *n : kNames) {
        if (t == QLatin1String(n))
            return true;
    }
    return false;
}

Anchor anchorFromString(const QString &text, Anchor fallback)
{
    const QString t = text.trimmed().toLower();
    if (t == QLatin1String("tl")) return Anchor::TopLeft;
    if (t == QLatin1String("tc")) return Anchor::TopCenter;
    if (t == QLatin1String("tr")) return Anchor::TopRight;
    if (t == QLatin1String("ml")) return Anchor::MiddleLeft;
    if (t == QLatin1String("mc")) return Anchor::MiddleCenter;
    if (t == QLatin1String("mr")) return Anchor::MiddleRight;
    if (t == QLatin1String("bl")) return Anchor::BottomLeft;
    if (t == QLatin1String("bc")) return Anchor::BottomCenter;
    if (t == QLatin1String("br")) return Anchor::BottomRight;
    return fallback;
}

QString anchorToString(Anchor anchor)
{
    switch (anchor) {
    case Anchor::TopLeft: return QStringLiteral("tl");
    case Anchor::TopCenter: return QStringLiteral("tc");
    case Anchor::TopRight: return QStringLiteral("tr");
    case Anchor::MiddleLeft: return QStringLiteral("ml");
    case Anchor::MiddleCenter: return QStringLiteral("mc");
    case Anchor::MiddleRight: return QStringLiteral("mr");
    case Anchor::BottomLeft: return QStringLiteral("bl");
    case Anchor::BottomCenter: return QStringLiteral("bc");
    case Anchor::BottomRight: return QStringLiteral("br");
    }
    return QStringLiteral("tl");
}

QString anchorDisplayName(Anchor anchor)
{
    switch (anchor) {
    case Anchor::TopLeft: return QStringLiteral("左上");
    case Anchor::TopCenter: return QStringLiteral("上中");
    case Anchor::TopRight: return QStringLiteral("右上");
    case Anchor::MiddleLeft: return QStringLiteral("左中");
    case Anchor::MiddleCenter: return QStringLiteral("居中");
    case Anchor::MiddleRight: return QStringLiteral("右中");
    case Anchor::BottomLeft: return QStringLiteral("左下");
    case Anchor::BottomCenter: return QStringLiteral("下中");
    case Anchor::BottomRight: return QStringLiteral("右下");
    }
    return QStringLiteral("左上");
}

Place defaultPlace(WidgetKind kind)
{
    switch (kind) {
    case WidgetKind::Time:
        return { Anchor::BottomRight, 50, 100 };
    case WidgetKind::Network:
        return { Anchor::BottomRight, 50, 220 };
    case WidgetKind::Cpu:
        return { Anchor::TopLeft, 40, 40 };
    case WidgetKind::Memory:
        return { Anchor::TopLeft, 40, 300 };
    case WidgetKind::AudioVisualizer:
        return { Anchor::BottomCenter, 0, 48 };
    }
    return { Anchor::TopLeft, 40, 40 };
}

QPoint resolveTopLeft(const Place &place, const QRect &screen, const QSize &widgetSize)
{
    const int h = horizontalRegion(place.anchor);
    const int v = verticalRegion(place.anchor);
    int x = screen.x();
    int y = screen.y();
    if (h == 0) {
        x = screen.x() + place.offsetX;
    } else if (h == 1) {
        x = screen.x() + (screen.width() - widgetSize.width()) / 2 + place.offsetX;
    } else {
        x = screen.x() + screen.width() - widgetSize.width() - place.offsetX;
    }
    if (v == 0) {
        y = screen.y() + place.offsetY;
    } else if (v == 1) {
        y = screen.y() + (screen.height() - widgetSize.height()) / 2 + place.offsetY;
    } else {
        y = screen.y() + screen.height() - widgetSize.height() - place.offsetY;
    }
    return QPoint(x, y);
}

QRect clampRect(const QRect &rect, const QRect &screen, int margin)
{
    if (!screen.isValid() || screen.isEmpty())
        return rect;
    const int m = qMax(0, margin);
    const int minX = screen.x() + m;
    const int minY = screen.y() + m;
    const int maxX = screen.x() + screen.width() - m - rect.width();
    const int maxY = screen.y() + screen.height() - m - rect.height();
    int x = rect.x();
    int y = rect.y();
    if (maxX < minX) {
        // 控件比安全区还宽：贴屏幕左边，但保护屏幕本身
        x = qBound(screen.x(), x, screen.x() + qMax(0, screen.width() - rect.width()));
    } else {
        x = qBound(minX, x, maxX);
    }
    if (maxY < minY) {
        y = qBound(screen.y(), y, screen.y() + qMax(0, screen.height() - rect.height()));
    } else {
        y = qBound(minY, y, maxY);
    }
    return QRect(QPoint(x, y), rect.size());
}

QRect resolveRect(const Place &place, const QRect &screen, const QSize &widgetSize, int safeMargin)
{
    return clampRect(QRect(resolveTopLeft(place, screen, widgetSize), widgetSize), screen, safeMargin);
}

bool isClamped(const Place &place, const QRect &screen, const QSize &widgetSize, int safeMargin)
{
    const QPoint raw = resolveTopLeft(place, screen, widgetSize);
    const QRect clamped = resolveRect(place, screen, widgetSize, safeMargin);
    return clamped.topLeft() != raw;
}

Place rectToAnchor(const QRect &rect, const QRect &screen)
{
    const int sw = qMax(1, screen.width());
    const int sh = qMax(1, screen.height());
    const int cx = rect.x() + rect.width() / 2;
    const int cy = rect.y() + rect.height() / 2;
    const int h = qBound(0, ((cx - screen.x()) * 3) / sw, 2);
    const int v = qBound(0, ((cy - screen.y()) * 3) / sh, 2);
    const Anchor anchor = anchorFromRegions(h, v);

    Place p;
    p.anchor = anchor;
    if (h == 0) {
        p.offsetX = rect.x() - screen.x();
    } else if (h == 1) {
        p.offsetX = rect.x() - (screen.x() + (screen.width() - rect.width()) / 2);
    } else {
        p.offsetX = (screen.x() + screen.width() - rect.width()) - rect.x();
    }
    if (v == 0) {
        p.offsetY = rect.y() - screen.y();
    } else if (v == 1) {
        p.offsetY = rect.y() - (screen.y() + (screen.height() - rect.height()) / 2);
    } else {
        p.offsetY = (screen.y() + screen.height() - rect.height()) - rect.y();
    }
    return p;
}

Place placeForAnchor(Anchor anchor, const QRect &rect, const QRect &screen)
{
    const int h = horizontalRegion(anchor);
    const int v = verticalRegion(anchor);
    Place p;
    p.anchor = anchor;
    if (h == 0) {
        p.offsetX = rect.x() - screen.x();
    } else if (h == 1) {
        p.offsetX = rect.x() - (screen.x() + (screen.width() - rect.width()) / 2);
    } else {
        p.offsetX = (screen.x() + screen.width() - rect.width()) - rect.x();
    }
    if (v == 0) {
        p.offsetY = rect.y() - screen.y();
    } else if (v == 1) {
        p.offsetY = rect.y() - (screen.y() + (screen.height() - rect.height()) / 2);
    } else {
        p.offsetY = (screen.y() + screen.height() - rect.height()) - rect.y();
    }
    return p;
}

Place migrateLegacy(int legacyX, int legacyY, WidgetKind kind)
{
    if (legacyX == 0 && legacyY == 0)
        return defaultPlace(kind);
    Place p;
    p.anchor = Anchor::TopLeft;
    p.offsetX = legacyX;
    p.offsetY = legacyY;
    return p;
}

QPoint legacyPosition(const Place &place, const QRect &screen, const QSize &widgetSize, int safeMargin)
{
    return resolveRect(place, screen, widgetSize, safeMargin).topLeft();
}

QRect snapRect(const QRect &rect, const QRect &screen, const SnapOptions &options,
               const QVector<QRect> &otherWidgets)
{
    if (!options.enabled)
        return clampRect(rect, screen, options.safeMargin);

    const int threshold = qMax(0, options.magnetThreshold);
    const int w = rect.width();
    const int h = rect.height();

    QVector<int> xCands;
    QVector<int> yCands;
    if (options.magnetToScreen && screen.isValid()) {
        const int m = qMax(0, options.safeMargin);
        xCands << screen.x() + m
               << screen.x() + screen.width() - m - w
               << screen.x() + (screen.width() - w) / 2;
        yCands << screen.y() + m
               << screen.y() + screen.height() - m - h
               << screen.y() + (screen.height() - h) / 2;
    }
    if (options.magnetToOtherWidgets) {
        for (const QRect &other : otherWidgets) {
            if (!other.isValid())
                continue;
            xCands << other.x()
                   << other.x() + other.width() - w
                   << other.x() + (other.width() - w) / 2;
            yCands << other.y()
                   << other.y() + other.height() - h
                   << other.y() + (other.height() - h) / 2;
        }
    }

    auto nearestWithin = [threshold](int current, const QVector<int> &cands, bool *found) -> int {
        int best = current;
        int bestDist = threshold + 1;
        for (int c : cands) {
            const int d = qAbs(current - c);
            if (d <= threshold && d < bestDist) {
                best = c;
                bestDist = d;
            }
        }
        *found = bestDist <= threshold;
        return best;
    };

    int x = rect.x();
    int y = rect.y();
    bool xSnapped = false;
    bool ySnapped = false;
    x = nearestWithin(x, xCands, &xSnapped);
    y = nearestWithin(y, yCands, &ySnapped);

    const int grid = options.gridSize > 0 ? options.gridSize : 0;
    if (grid > 0) {
        if (!xSnapped) {
            const int rel = x - screen.x();
            x = screen.x() + qRound(double(rel) / double(grid)) * grid;
        }
        if (!ySnapped) {
            const int rel = y - screen.y();
            y = screen.y() + qRound(double(rel) / double(grid)) * grid;
        }
    }
    return clampRect(QRect(QPoint(x, y), rect.size()), screen, options.safeMargin);
}

QString describePlace(const Place &place)
{
    const int h = horizontalRegion(place.anchor);
    const int v = verticalRegion(place.anchor);
    QStringList parts;
    parts << anchorDisplayName(place.anchor);
    if (h == 0) {
        parts << QStringLiteral("距左 %1").arg(place.offsetX);
    } else if (h == 2) {
        parts << QStringLiteral("距右 %1").arg(place.offsetX);
    } else if (place.offsetX == 0) {
        parts << QStringLiteral("水平居中");
    } else {
        parts << QStringLiteral("水平居中 %1%2").arg(place.offsetX > 0 ? QStringLiteral("+") : QString()).arg(place.offsetX);
    }
    if (v == 0) {
        parts << QStringLiteral("距上 %1").arg(place.offsetY);
    } else if (v == 2) {
        parts << QStringLiteral("距底 %1").arg(place.offsetY);
    } else if (place.offsetY == 0) {
        parts << QStringLiteral("垂直居中");
    } else {
        parts << QStringLiteral("垂直居中 %1%2").arg(place.offsetY > 0 ? QStringLiteral("+") : QString()).arg(place.offsetY);
    }
    return parts.join(QStringLiteral(" · "));
}

QSize largeWindowSize(const QRect &available, const QSize &minimum)
{
    QSize target(qMax(800, available.width() - 80), qMax(600, available.height() - 60));
    target.setWidth(qMin(target.width(), qMax(800, available.width() - 16)));
    target.setHeight(qMin(target.height(), qMax(600, available.height() - 72)));
    return target.expandedTo(minimum);
}

} // namespace LayoutGeometry
