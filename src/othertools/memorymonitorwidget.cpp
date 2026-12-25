#include "memorymonitorwidget.h"
#include "application.h"
#include "inimanager.h"
#include "monitorpaint.h"
#include "runtime/layoutstore.h"
#include <QScreen>
#include <QGuiApplication>
#include <QPainter>
#include <QFontDatabase>

namespace {
QColor readIniColor(const QString &key, const QColor &def)
{
    QVariant v = IniManager::instance()->value(key, def);
    if (v.canConvert<QColor>()) {
        QColor c = v.value<QColor>();
        if (c.isValid()) return c;
    }
    return def;
}
QFont uiFont(int px, bool bold = false)
{
    QFont f = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    f.setPixelSize(qMax(8, px));
    f.setWeight(bold ? QFont::DemiBold : QFont::Normal);
    return f;
}
}

MemoryMonitorWidget::MemoryMonitorWidget(QWidget *parent) : QWidget(parent)
{
    m_monitor = SystemMonitor::getInstance();
    m_monitor->getMemoryUsage(); // 确保构造时立即有数据（内部不修改历史数组）
    m_stats = m_monitor->getMemoryStats();
    m_percent = m_stats.percent;

    connect(m_monitor, &SystemMonitor::memoryUsageChanged, this, &MemoryMonitorWidget::updateMemoryUsage);
    connect(dApp, &Application::setMemoryColor, this, &MemoryMonitorWidget::setColor);
    connect(dApp, &Application::setMemoryFontColor, this, &MemoryMonitorWidget::setFontColor);
    connect(dApp, &Application::setMemoryBackgroundColor, this, &MemoryMonitorWidget::setBackgroundColor);
    connect(dApp, &Application::setMemoryMove, this, &MemoryMonitorWidget::setMove);
    connect(dApp, &Application::setMemorySize, this, &MemoryMonitorWidget::setSize);
    connect(dApp, &Application::setMemoryCardEnabled, this, &MemoryMonitorWidget::setCardEnabled);

    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAutoFillBackground(false);

    m_color = readIniColor("MemoryDisplay/Color", QColor(167, 139, 250));
    m_fontColor = readIniColor("MemoryDisplay/Color_Font", QColor(243, 247, 253));
    m_bgColor = readIniColor("MemoryDisplay/Color_Background", QColor(15, 22, 36, 170));
    m_cardEnabled = IniManager::instance()->value("MemoryDisplay/CardEnabled", false).toBool();
    m_opacity = qBound(0.0, m_color.alpha() / 255.0, 1.0);

    const int w = IniManager::instance()->value("MemoryDisplay/Width", 0).toInt();
    const int h = IniManager::instance()->value("MemoryDisplay/Height", 0).toInt();
    setSize(w, h);

    auto applyStoredLayout = [this]() {
        const QList<QScreen *> screens = QGuiApplication::screens();
        const QRect screenRect = screens.isEmpty() ? QRect(0, 0, 1920, 1080) : screens.at(0)->geometry();
        const QRect r = LayoutStore::resolveOnScreen(LayoutGeometry::WidgetKind::Memory, size(), screenRect);
        move(r.topLeft());
    };
    applyStoredLayout();
    if (qobject_cast<Application *>(QCoreApplication::instance())) {
        connect(dApp, &Application::layoutChanged, this, [applyStoredLayout]() { applyStoredLayout(); });
    }}

void MemoryMonitorWidget::updateMemoryUsage(const QVector<double> &usage)
{
    // SystemMonitor 在发出信号前已用同一口径刷新 m_memoryStats，这里同步更新百分比与 GB 数值
    m_stats = m_monitor->getMemoryStats();
    if (!usage.isEmpty()) {
        m_percent = qBound(0.0, usage.last(), 100.0);
    } else {
        m_percent = m_stats.percent;
    }
    update();
}

void MemoryMonitorWidget::setColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_color = color;
    m_opacity = qBound(0.0, color.alpha() / 255.0, 1.0);
    update();
}

void MemoryMonitorWidget::setFontColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_fontColor = color;
    update();
}

void MemoryMonitorWidget::setBackgroundColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_bgColor = color;
    update();
}

void MemoryMonitorWidget::setCardEnabled(bool enabled)
{
    m_cardEnabled = enabled;
    update();
}

void MemoryMonitorWidget::setMove(int x, int y)
{
    if (x <= 0 && y <= 0) {
        if (!qApp->screens().isEmpty()) {
            const QRect sg = qApp->screens().at(0)->geometry();
            // 默认放在 CPU 卡右侧，组成 460 宽的双卡栅格
            x = sg.left() + sg.width() - 224 - 48;
            y = sg.top() + 160;
        }
    }
    move(x, y);
}

void MemoryMonitorWidget::setSize(int width, int height)
{
    if (width <= 0 || height <= 0) {
        resize(224, 144);
    } else {
        resize(width, height);
    }
}

void MemoryMonitorWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setOpacity(m_opacity);

    const bool card = MonitorPaint::effectiveCardEnabled(m_cardEnabled, m_bgColor);
    MonitorPaint::drawCardBackground(p, QRectF(0, 0, width(), height()), m_bgColor, card);

    const bool darkBg = card ? MonitorPaint::isDarkBg(m_bgColor) : true;
    const QColor accent = MonitorPaint::accentForBg(QColor(m_color.red(), m_color.green(), m_color.blue()), darkBg);
    QColor tc = MonitorFormat::readableTextColor(m_fontColor, m_bgColor, card);
    tc.setAlpha(255);
    QColor muted = tc;
    muted.setAlpha(165);
    const bool halo = !card;
    const qreal w = width(), h = height();
    const qreal padX = qMax(12.0, w * 0.068);

    // 顶部：标签 + 总容量
    const qreal headerY = qMax(13.0, h * 0.1);
    p.setPen(Qt::NoPen);
    p.setBrush(accent);
    p.drawEllipse(QPointF(padX + 3.5, headerY + 5.5), 3.5, 3.5);
    const QFont tagFont = uiFont(qMax(10, qRound(h * 0.082)), true);
    MonitorPaint::drawText(p, QRectF(padX + 12, headerY - 2, 80, 20), Qt::AlignLeft | Qt::AlignVCenter,
                           QStringLiteral("内存"), tagFont, tc, halo);
    const QFont subFont = uiFont(qMax(9, qRound(h * 0.074)), false);
    MonitorPaint::drawText(p, QRectF(padX, headerY - 2, w - 2 * padX, 20), Qt::AlignRight | Qt::AlignVCenter,
                           QStringLiteral("共 %1 GB").arg(m_stats.totalGb, 0, 'f', 1), subFont, muted, halo);

    // 左侧圆环进度
    const qreal side = qBound(46.0, h * 0.53, 92.0);
    const qreal bodyTop = headerY + 22;
    const qreal bodyBottom = h - 9;
    const qreal ringX = padX;
    const qreal ringY = (bodyTop + bodyBottom - side) / 2.0;
    const QRectF ringRect(ringX, ringY, side, side);
    const qreal sw = qBound<qreal>(4.0, side * 0.092, 9.0);

    QColor trackColor = darkBg ? QColor(255, 255, 255, card ? 32 : 72)
                               : QColor(15, 23, 42, card ? 24 : 70);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(trackColor, sw));
    const QRectF innerRing = ringRect.adjusted(sw / 2, sw / 2, -sw / 2, -sw / 2);
    p.drawEllipse(innerRing);

    QPen arcPen(accent, sw, Qt::SolidLine, Qt::RoundCap);
    p.setPen(arcPen);
    const double pct = qBound(0.0, m_percent, 100.0);
    p.drawArc(innerRing, 90 * 16, -qRound(pct * 3.6 * 16));

    const QFont ringFont = uiFont(qRound(side * 0.25), true);
    MonitorPaint::drawText(p, ringRect, Qt::AlignCenter, QStringLiteral("%1%").arg(qRound(pct)), ringFont, tc, halo);

    // 右侧：大号已用 GB + 可用 GB
    const qreal textX = ringX + side + qMax(11.0, w * 0.055);
    const qreal textW = qMax(40.0, w - padX - textX);
    const qreal ringCenterY = ringRect.center().y();
    const QFont usedFont = uiFont(qMax(15, qRound(h * 0.155)), true);
    const QFont unitFont = uiFont(qMax(10, qRound(h * 0.074)), false);
    const QFontMetricsF fmUsed(usedFont);
    const QString usedNum = QString::number(m_stats.usedGb, 'f', 1);
    const qreal numW = fmUsed.horizontalAdvance(usedNum);
    const qreal baseline1 = ringCenterY + fmUsed.ascent() * 0.12 - side * 0.06;

    MonitorPaint::drawTextAt(p, QPointF(textX, baseline1), usedNum, usedFont, tc, halo);
    MonitorPaint::drawTextAt(p, QPointF(textX + numW + 3, baseline1), QStringLiteral("GB"), unitFont, muted, halo);
    MonitorPaint::drawText(p, QRectF(textX, baseline1 + 4, textW + 26, 22), Qt::AlignLeft | Qt::AlignVCenter,
                           QStringLiteral("可用 %1 GB").arg(m_stats.availGb, 0, 'f', 1), unitFont, muted, halo);
}
