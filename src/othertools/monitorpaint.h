#ifndef MONITORPAINT_H
#define MONITORPAINT_H

#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QFontMetricsF>
#include <QVector>
#include <QtMath>
#include "monitorformat.h"

/**
 * @brief 四控件共用的 QPainter 矢量绘制小工具（纯内联函数，无需 moc/额外 cpp）。
 * 完全不依赖 QtCharts，圆角卡片、平滑曲线、圆环与文字光晕均可直接落地。
 */
namespace MonitorPaint {

inline bool isDarkBg(const QColor &bg)
{
    return MonitorFormat::relativeLuminance(bg) < 0.25;
}

// 根据底色明暗微调强调色明度，保证图形在浅色卡片/深色卡片上都清晰
inline QColor accentForBg(const QColor &accent, bool darkBg)
{
    QColor c = accent;
    c.setAlpha(255);
    const double lum = MonitorFormat::relativeLuminance(c);
    if (darkBg) {
        return lum < 0.15 ? c.lighter(140) : c;
    }
    return lum > 0.45 ? c.darker(155) : c;
}

// 有效卡片状态：组件开关开启且背景色非全透明时才绘制/按卡片模式着色
inline bool effectiveCardEnabled(bool cardEnabled, const QColor &bgColor)
{
    return cardEnabled && bgColor.isValid() && bgColor.alpha() > 0;
}

inline void drawCardBackground(QPainter &p, const QRectF &r, const QColor &bgColor, bool cardEnabled)
{
    if (!effectiveCardEnabled(cardEnabled, bgColor)) {
        return;
    }
    const bool dark = isDarkBg(bgColor);
    // 轻微外阴影（低透明度多层圆角，无系统模糊开销）
    for (int i = 3; i >= 1; --i) {
        QPainterPath sp;
        sp.addRoundedRect(r.adjusted(-i * 0.6, i * 1.4 - 0.6, i * 0.6, i * 1.8), 14 + i, 14 + i);
        p.fillPath(sp, QColor(0, 0, 0, dark ? 10 : 8));
    }
    QPainterPath body;
    body.addRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 13.5, 13.5);
    p.fillPath(body, bgColor);
    p.strokePath(body, QPen(dark ? QColor(255, 255, 255, 30) : QColor(15, 23, 42, 22), 1.0));
}

// Catmull-Rom 转三次贝塞尔，生成平滑经过各采样点的曲线
inline QPainterPath smoothLinePath(const QVector<QPointF> &pts)
{
    QPainterPath path;
    if (pts.isEmpty()) {
        return path;
    }
    path.moveTo(pts.first());
    const int n = pts.size();
    if (n == 1) {
        return path;
    }
    for (int i = 0; i < n - 1; ++i) {
        const QPointF p0 = i > 0 ? pts.at(i - 1) : pts.at(0);
        const QPointF p1 = pts.at(i);
        const QPointF p2 = pts.at(i + 1);
        const QPointF p3 = i + 2 < n ? pts.at(i + 2) : p2;
        const QPointF c1 = p1 + (p2 - p0) / 6.0;
        const QPointF c2 = p2 - (p3 - p1) / 6.0;
        path.cubicTo(c1, c2, p2);
    }
    return path;
}

inline void drawSparkArea(QPainter &p, const QRectF &area, const QVector<double> &values,
                          const QColor &accentColor, bool cardEnabled, bool darkBg,
                          double minCeiling = 10.0, bool showRefLine = true)
{
    if (area.width() < 8.0 || area.height() < 8.0 || values.isEmpty()) {
        return;
    }
    double peak = 0.0;
    for (double v : values) {
        if (v > peak && qIsFinite(v)) {
            peak = v;
        }
    }
    const double ceiling = qMax(peak * 1.2, minCeiling);
    QVector<QPointF> pts;
    pts.reserve(values.size());
    const int n = values.size();
    for (int i = 0; i < n; ++i) {
        const double v = qBound(0.0, values.at(i), ceiling);
        const double x = n > 1 ? area.left() + area.width() * i / (n - 1) : area.left();
        const double y = area.bottom() - area.height() * (v / ceiling);
        pts.append(QPointF(x, y));
    }

    // 50% 参考虚线（极淡，替代 QtCharts 密集网格）
    if (showRefLine) {
        QPen refPen(darkBg ? QColor(255, 255, 255, cardEnabled ? 30 : 52)
                           : QColor(15, 23, 42, cardEnabled ? 24 : 60), 1.0);
        refPen.setStyle(Qt::DashLine);
        p.setPen(refPen);
        const double refY = area.bottom() - area.height() * 0.5;
        p.drawLine(QPointF(area.left(), refY), QPointF(area.right(), refY));
    }

    if (n < 2) {
        return;
    }
    QPainterPath line = smoothLinePath(pts);
    QPainterPath fill = line;
    fill.lineTo(area.right(), area.bottom());
    fill.lineTo(area.left(), area.bottom());
    fill.closeSubpath();

    QLinearGradient grad(0, area.top(), 0, area.bottom());
    QColor cTop = accentColor;
    cTop.setAlpha(cardEnabled ? 96 : 72);
    QColor cBottom = accentColor;
    cBottom.setAlpha(0);
    grad.setColorAt(0.0, cTop);
    grad.setColorAt(1.0, cBottom);
    p.fillPath(fill, QBrush(grad));

    const qreal lineW = qBound<qreal>(1.6, area.height() * 0.045, 2.4);
    if (!cardEnabled) {
        // 无卡片模式给曲线垫一层暗色描边，防止浅色亮部壁纸吞线
        p.strokePath(line, QPen(QColor(0, 0, 0, 85), lineW + 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    }
    p.strokePath(line, QPen(accentColor, lineW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
}

inline void drawText(QPainter &p, const QRectF &rect, int flags, const QString &text,
                     const QFont &font, const QColor &color, bool halo)
{
    p.setFont(font);
    if (halo) {
        // 无卡片模式：多方向偏移绘制柔光晕，亮色壁纸上也能看清字
        p.setPen(QColor(0, 0, 0, qRound(color.alpha() * 0.42)));
        const qreal r2 = 2.2;
        p.drawText(rect.translated(r2, 0), flags, text);
        p.drawText(rect.translated(-r2, 0), flags, text);
        p.drawText(rect.translated(0, r2), flags, text);
        p.drawText(rect.translated(0, -r2), flags, text);

        p.setPen(QColor(0, 0, 0, qRound(color.alpha() * 0.55)));
        for (qreal dx = -1.0; dx <= 1.0; dx += 1.0) {
            for (qreal dy = -1.0; dy <= 1.0; dy += 1.0) {
                if (dx == 0.0 && dy == 0.0) {
                    continue;
                }
                p.drawText(rect.translated(dx, dy), flags, text);
            }
        }
    }
    p.setPen(color);
    p.drawText(rect, flags, text);
}

// 按精确基线点绘制文字（带可选光晕），不受矩形对齐参数歧义影响
inline void drawTextAt(QPainter &p, const QPointF &baselineOrigin, const QString &text,
                       const QFont &font, const QColor &color, bool halo)
{
    p.setFont(font);
    if (halo) {
        p.setPen(QColor(0, 0, 0, qRound(color.alpha() * 0.42)));
        const qreal r2 = 2.0;
        p.drawText(baselineOrigin + QPointF(r2, 0), text);
        p.drawText(baselineOrigin + QPointF(-r2, 0), text);
        p.drawText(baselineOrigin + QPointF(0, r2), text);
        p.drawText(baselineOrigin + QPointF(0, -r2), text);
        p.setPen(QColor(0, 0, 0, qRound(color.alpha() * 0.55)));
        for (qreal dx = -1.0; dx <= 1.0; dx += 1.0) {
            for (qreal dy = -1.0; dy <= 1.0; dy += 1.0) {
                if (dx == 0.0 && dy == 0.0) continue;
                p.drawText(baselineOrigin + QPointF(dx, dy), text);
            }
        }
    }
    p.setPen(color);
    p.drawText(baselineOrigin, text);
}

// 绘制数值+小单位组合（基线严格对齐）
inline void drawValueWithUnit(QPainter &p, const QPointF &baselineOrigin, const QString &num, const QString &unit,
                              const QFont &numFont, const QFont &unitFont,
                              const QColor &numColor, const QColor &unitColor, bool halo)
{
    const QFontMetricsF fmNum(numFont);
    drawTextAt(p, baselineOrigin, num, numFont, numColor, halo);
    if (!unit.isEmpty()) {
        const qreal nx = baselineOrigin.x() + fmNum.horizontalAdvance(num);
        const QString fullUnit = QStringLiteral(" ") + unit;
        drawTextAt(p, QPointF(nx, baselineOrigin.y()), fullUnit, unitFont, unitColor, halo);
    }
}

inline void drawVectorArrow(QPainter &p, const QPointF &center, qreal height, bool up, const QColor &color)
{
    QPainterPath path;
    const qreal half = height * 0.5;
    const qreal head = height * 0.32;
    const qreal sign = up ? -1.0 : 1.0;
    const qreal tailY = center.y() - sign * half;
    const qreal tipY = center.y() + sign * half;
    path.moveTo(center.x(), tailY);
    path.lineTo(center.x(), tipY);
    path.moveTo(center.x() - head * 0.85, tipY - sign * head);
    path.lineTo(center.x(), tipY);
    path.lineTo(center.x() + head * 0.85, tipY - sign * head);
    p.strokePath(path, QPen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
}

} // namespace MonitorPaint

#endif // MONITORPAINT_H
