#include "networkmonitorwidget.h"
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

NetworkMonitorWidget::NetworkMonitorWidget(QWidget *parent)
    : QWidget(parent)
{
    monitor = SystemMonitor::getInstance();
    m_upHistory = monitor->uploadSpeedData;
    m_downHistory = monitor->downloadSpeedData;
    if (m_upHistory.isEmpty()) m_upHistory.fill(0.0, 61);
    if (m_downHistory.isEmpty()) m_downHistory.fill(0.0, 61);

    connect(monitor, &SystemMonitor::uploadSpeedChanged, this, &NetworkMonitorWidget::updateUploadSpeed);
    connect(monitor, &SystemMonitor::downloadSpeedChanged, this, &NetworkMonitorWidget::updateDownloadSpeed);
    connect(dApp, &Application::setNetworkUpFontColor, this, &NetworkMonitorWidget::setFontUpColor);
    connect(dApp, &Application::setNetworkDownFontColor, this, &NetworkMonitorWidget::setFontDownColor);
    connect(dApp, &Application::setNetworkBackgroundColor, this, &NetworkMonitorWidget::setBackgroundColor);
    connect(dApp, &Application::setNetworkMove, this, &NetworkMonitorWidget::setMove);
    connect(dApp, &Application::setNetworkSize, this, &NetworkMonitorWidget::setSize);
    connect(dApp, &Application::setNetworkCardEnabled, this, &NetworkMonitorWidget::setCardEnabled);

    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAutoFillBackground(false);

    m_upColor = readIniColor("NetworkDisplay/Color_Up", QColor(52, 211, 153));
    m_downColor = readIniColor("NetworkDisplay/Color_Down", QColor(56, 189, 248));
    m_bgColor = readIniColor("NetworkDisplay/Color_Background", QColor(15, 22, 36, 170));
    m_cardEnabled = IniManager::instance()->value("NetworkDisplay/CardEnabled", false).toBool();
    m_opacity = qBound(0.0, m_upColor.alpha() / 255.0, 1.0);

    const int w = IniManager::instance()->value("NetworkDisplay/Width", 0).toInt();
    const int h = IniManager::instance()->value("NetworkDisplay/Height", 0).toInt();
    setSize(w, h);

    auto applyStoredLayout = [this]() {
        const QList<QScreen *> screens = QGuiApplication::screens();
        const QRect screenRect = screens.isEmpty() ? QRect(0, 0, 1920, 1080) : screens.at(0)->geometry();
        const QRect r = LayoutStore::resolveOnScreen(LayoutGeometry::WidgetKind::Network, size(), screenRect);
        move(r.topLeft());
    };
    applyStoredLayout();
    if (qobject_cast<Application *>(QCoreApplication::instance())) {
        connect(dApp, &Application::layoutChanged, this, [applyStoredLayout]() { applyStoredLayout(); });
    }}

void NetworkMonitorWidget::updateUploadSpeed(const QVector<double> &speed)
{
    m_upHistory = speed;
    update();
}

void NetworkMonitorWidget::updateDownloadSpeed(const QVector<double> &speed)
{
    m_downHistory = speed;
    update();
}

void NetworkMonitorWidget::setFontUpColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_upColor = color;
    m_opacity = qBound(0.0, m_upColor.alpha() / 255.0, 1.0);
    update();
}

void NetworkMonitorWidget::setFontDownColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_downColor = color;
    m_opacity = qBound(0.0, m_downColor.alpha() / 255.0, 1.0);
    update();
}

void NetworkMonitorWidget::setBackgroundColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_bgColor = color;
    update();
}

void NetworkMonitorWidget::setCardEnabled(bool enabled)
{
    m_cardEnabled = enabled;
    update();
}

void NetworkMonitorWidget::setMove(int x, int y)
{
    if (x <= 0 && y <= 0) {
        if (!qApp->screens().isEmpty()) {
            const QRect sg = qApp->screens().at(0)->geometry();
            x = sg.left() + sg.width() - 460 - 48;
            y = sg.top() + 316; // 160(CPU顶) + 144(CPU高) + 12(间距)
        }
    }
    move(x, y);
}

void NetworkMonitorWidget::setSize(int width, int height)
{
    if (width <= 0 || height <= 0) {
        resize(460, 112);
    } else {
        resize(width, height);
    }
}

void NetworkMonitorWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setOpacity(m_opacity);

    const bool card = MonitorPaint::effectiveCardEnabled(m_cardEnabled, m_bgColor);
    MonitorPaint::drawCardBackground(p, QRectF(0, 0, width(), height()), m_bgColor, card);

    const bool darkBg = card ? MonitorPaint::isDarkBg(m_bgColor) : true;
    const QColor dcol = MonitorPaint::accentForBg(QColor(m_downColor.red(), m_downColor.green(), m_downColor.blue()), darkBg);
    const QColor ucol = MonitorPaint::accentForBg(QColor(m_upColor.red(), m_upColor.green(), m_upColor.blue()), darkBg);
    QColor tc = darkBg ? QColor(243, 247, 253) : QColor(15, 23, 42);
    tc = MonitorFormat::readableTextColor(tc, m_bgColor, card);
    tc.setAlpha(255);
    QColor muted = tc;
    muted.setAlpha(165);
    const bool halo = !card;

    const qreal w = width(), h = height();
    const qreal padX = qMax(14.0, w * 0.044);
    const qreal top = qMax(10.0, h * 0.11);
    const qreal gap = qMax(3.0, h * 0.045);
    const qreal rowH = (h - 2 * top - gap) / 2.0;

    const int numPx = qMax(14, qRound(qMin(23.0, rowH * 0.60)));
    const int unitPx = qMax(9, qRound(numPx * 0.5));
    const QFont numFont = uiFont(numPx, true);
    const QFont unitFont = uiFont(unitPx, false);
    const QFont nameFont = uiFont(qMax(10, qRound(h * 0.108)), false);

    const qreal curveW = qBound(60.0, w * 0.425, 240.0);
    const qreal curveX = w - padX - curveW;
    const qreal labelX = padX + 15;
    const qreal valX = labelX + qMax(28.0, w * 0.066);

    const double downNow = m_downHistory.isEmpty() ? 0.0 : m_downHistory.last();
    const double upNow = m_upHistory.isEmpty() ? 0.0 : m_upHistory.last();
    const MonitorFormat::SpeedText ds = MonitorFormat::formatSpeed(downNow);
    const MonitorFormat::SpeedText us = MonitorFormat::formatSpeed(upNow);

    for (int row = 0; row < 2; ++row) {
        const bool isDown = (row == 0);
        const qreal rowTop = top + row * (rowH + gap);
        const qreal cy = rowTop + rowH * 0.5;
        const QColor col = isDown ? dcol : ucol;

        MonitorPaint::drawVectorArrow(p, QPointF(padX + 4, cy), qMin(16.0, rowH * 0.44), !isDown, col);
        MonitorPaint::drawText(p, QRectF(labelX, rowTop, valX - labelX - 2, rowH), Qt::AlignLeft | Qt::AlignVCenter,
                               isDown ? QStringLiteral("下载") : QStringLiteral("上传"), nameFont, muted, halo);

        const MonitorFormat::SpeedText &st = isDown ? ds : us;
        const QFontMetricsF fmNum(numFont);
        const qreal baseline = cy + (fmNum.ascent() - fmNum.descent()) * 0.5;
        const qreal numW = fmNum.horizontalAdvance(st.number);
        MonitorPaint::drawTextAt(p, QPointF(valX, baseline), st.number, numFont, tc, halo);
        MonitorPaint::drawTextAt(p, QPointF(valX + numW + 4, baseline), st.unit, unitFont, muted, halo);

        const QRectF sparkRect(curveX, cy - rowH * 0.33, curveW, rowH * 0.66);
        MonitorPaint::drawSparkArea(p, sparkRect, isDown ? m_downHistory : m_upHistory,
                                    col, card, darkBg, 30.0, false);
    }
}
