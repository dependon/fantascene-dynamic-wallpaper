/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "imageeffects.h"

#include <QVector>
#include <QtGlobal>
#include <QtMath>

namespace {

inline int clampByte(double value)
{
    return qBound(0, qRound(value), 255);
}

/** 单通道色调曲线：亮度 → 对比度 → 伽马。 */
QVector<quint8> buildToneCurve(const RenderEffects &e)
{
    QVector<quint8> lut(256);
    const double brightness = e.brightness * 0.5 / 100.0;
    const double contrast = qBound(0.2, 1.0 + e.contrast * 0.8 / 100.0, 1.8);
    const double gamma = qBound(0.2, 1.0 + e.gamma / 100.0, 2.0);
    for (int i = 0; i < 256; ++i) {
        double x = i / 255.0;
        x = (x - 0.5) * contrast + 0.5 + brightness;
        x = qBound(0.0, x, 1.0);
        if (!qFuzzyCompare(gamma, 1.0))
            x = qPow(x, 1.0 / gamma);
        lut[i] = static_cast<quint8>(clampByte(x * 255.0));
    }
    return lut;
}

/** 可分离盒式模糊（边缘复制），只处理 RGB，保留原 alpha。 */
void boxBlur(QImage &image, int radius)
{
    if (radius <= 0 || image.isNull())
        return;
    const int w = image.width();
    const int h = image.height();
    const int window = radius * 2 + 1;
    const int half = window / 2;
    QImage tmp(w, h, QImage::Format_ARGB32);

    // 水平方向
    for (int y = 0; y < h; ++y) {
        const QRgb *srcLine = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        QRgb *dstLine = reinterpret_cast<QRgb *>(tmp.scanLine(y));
        int sumR = 0, sumG = 0, sumB = 0;
        for (int d = -radius; d <= radius; ++d) {
            const QRgb p = srcLine[qBound(0, d, w - 1)];
            sumR += qRed(p);
            sumG += qGreen(p);
            sumB += qBlue(p);
        }
        for (int x = 0; x < w; ++x) {
            const QRgb original = srcLine[x];
            dstLine[x] = qRgba((sumR + half) / window,
                               (sumG + half) / window,
                               (sumB + half) / window,
                               qAlpha(original));
            const QRgb removing = srcLine[qBound(0, x - radius, w - 1)];
            const QRgb adding = srcLine[qBound(0, x + radius + 1, w - 1)];
            sumR += qRed(adding) - qRed(removing);
            sumG += qGreen(adding) - qGreen(removing);
            sumB += qBlue(adding) - qBlue(removing);
        }
    }

    // 垂直方向
    for (int x = 0; x < w; ++x) {
        int sumR = 0, sumG = 0, sumB = 0;
        for (int d = -radius; d <= radius; ++d) {
            const QRgb p = reinterpret_cast<const QRgb *>(tmp.constScanLine(qBound(0, d, h - 1)))[x];
            sumR += qRed(p);
            sumG += qGreen(p);
            sumB += qBlue(p);
        }
        for (int y = 0; y < h; ++y) {
            const QRgb original = reinterpret_cast<const QRgb *>(image.constScanLine(y))[x];
            const QRgb removing = reinterpret_cast<const QRgb *>(tmp.constScanLine(qBound(0, y - radius, h - 1)))[x];
            const QRgb adding = reinterpret_cast<const QRgb *>(tmp.constScanLine(qBound(0, y + radius + 1, h - 1)))[x];
            const QRgb center = reinterpret_cast<const QRgb *>(tmp.constScanLine(y))[x];
            QRgb *dst = reinterpret_cast<QRgb *>(image.scanLine(y)) + x;
            *dst = qRgba((sumR + half) / window,
                         (sumG + half) / window,
                         (sumB + half) / window,
                         qAlpha(original));
            sumR += qRed(adding) - qRed(removing);
            sumG += qGreen(adding) - qGreen(removing);
            sumB += qBlue(adding) - qBlue(removing);
            Q_UNUSED(center);
        }
    }
}

void applySharpen(QImage &image, int amountPercent)
{
    if (amountPercent <= 0 || image.isNull())
        return;
    QImage blurred = image;
    boxBlur(blurred, 1);
    const double amount = amountPercent * 1.5 / 100.0;
    const int w = image.width();
    const int h = image.height();
    for (int y = 0; y < h; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        const QRgb *blurLine = reinterpret_cast<const QRgb *>(blurred.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            const QRgb p = line[x];
            const QRgb b = blurLine[x];
            line[x] = qRgba(clampByte(qRed(p) + amount * (qRed(p) - qRed(b))),
                            clampByte(qGreen(p) + amount * (qGreen(p) - qGreen(b))),
                            clampByte(qBlue(p) + amount * (qBlue(p) - qBlue(b))),
                            qAlpha(p));
        }
    }
}

} // namespace

namespace ImageEffects {

QImage apply(const QImage &source, const RenderEffects &effects)
{
    const RenderEffects e = normalizeRenderEffects(effects);
    if (source.isNull() || isNeutralEffects(e))
        return source;

    QImage image = source.convertToFormat(QImage::Format_ARGB32);
    const int w = image.width();
    const int h = image.height();

    const QVector<quint8> lut = buildToneCurve(e);
    const double saturation = qBound(0.0, 1.0 + e.saturation / 100.0, 2.0);
    const bool toneNeeded = e.brightness != 0 || e.contrast != 0 || e.gamma != 0;
    const bool saturationNeeded = e.saturation != 0;

    if (toneNeeded || saturationNeeded) {
        for (int y = 0; y < h; ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
            for (int x = 0; x < w; ++x) {
                const QRgb p = line[x];
                int r = qRed(p);
                int g = qGreen(p);
                int b = qBlue(p);
                if (toneNeeded) {
                    r = lut[r];
                    g = lut[g];
                    b = lut[b];
                }
                if (saturationNeeded) {
                    const double luma = 0.299 * r + 0.587 * g + 0.114 * b;
                    r = clampByte(luma + (r - luma) * saturation);
                    g = clampByte(luma + (g - luma) * saturation);
                    b = clampByte(luma + (b - luma) * saturation);
                }
                line[x] = qRgba(r, g, b, qAlpha(p));
            }
        }
    }

    if (e.blur > 0) {
        const int radius = qBound(1, qRound(e.blur * 12.0 / 100.0), 12);
        boxBlur(image, radius);
    }
    if (e.sharpen > 0)
        applySharpen(image, e.sharpen);

    if (e.dim > 0) {
        const double factor = 1.0 - e.dim / 100.0;
        for (int y = 0; y < h; ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
            for (int x = 0; x < w; ++x) {
                const QRgb p = line[x];
                line[x] = qRgba(clampByte(qRed(p) * factor),
                                clampByte(qGreen(p) * factor),
                                clampByte(qBlue(p) * factor),
                                qAlpha(p));
            }
        }
    }
    return image;
}

} // namespace ImageEffects

namespace FillGeometry {

FillLayout compute(FillMode mode, const QSize &content, const QSize &canvas)
{
    FillLayout layout;
    if (!canvas.isValid() || canvas.isEmpty())
        return layout;

    const QRect canvasRect(QPoint(0, 0), canvas);
    if (!content.isValid() || content.isEmpty()) {
        layout.target = canvasRect;
        return layout;
    }

    if (mode == FillMode::Tile) {
        layout.target = canvasRect;
        layout.tileSize = content;
        layout.tiled = true;
        return layout;
    }
    if (mode == FillMode::Stretch) {
        layout.target = canvasRect;
        return layout;
    }

    const double scaleX = double(canvas.width()) / content.width();
    const double scaleY = double(canvas.height()) / content.height();
    const double scale = (mode == FillMode::Fit) ? qMin(scaleX, scaleY) : qMax(scaleX, scaleY);

    int w = qRound(content.width() * scale);
    int h = qRound(content.height() * scale);
    if (mode == FillMode::Cover) {
        // 避免四舍五入产生 1px 缝隙
        w = qMax(w, canvas.width());
        h = qMax(h, canvas.height());
    }
    w = qMax(1, w);
    h = qMax(1, h);
    const int x = (canvas.width() - w) / 2;
    const int y = (canvas.height() - h) / 2;
    layout.target = QRect(x, y, w, h);
    return layout;
}

} // namespace FillGeometry
