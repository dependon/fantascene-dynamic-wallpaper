#include "cpumonitorwidget.h"
#include "application.h"
#include "inimanager.h"
#include "monitorpaint.h"
#include "runtime/layoutstore.h"
#include <QScreen>
#include <QGuiApplication>
#include <QPainter>
#include <QThread>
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

CpuMonitorWidget::CpuMonitorWidget(QWidget *parent) : QWidget(parent)
{
    m_monitor = SystemMonitor::getInstance();
    m_history = m_monitor->cpuUsageData;
    if (m_history.isEmpty()) m_history.fill(0.0, 61);
    m_shortModel = MonitorFormat::shortCpuModel(m_monitor->cpuModel.isEmpty() ? m_monitor->getCpuModel() : m_monitor->cpuModel);

    connect(m_monitor, &SystemMonitor::cpuUsageChanged, this, &CpuMonitorWidget::updateCpuUsage);
    connect(dApp, &Application::setCpuColor, this, &CpuMonitorWidget::setColor);
    connect(dApp, &Application::setCpuFontColor, this, &CpuMonitorWidget::setFontColor);
    connect(dApp, &Application::setCpuBackgroundColor, this, &CpuMonitorWidget::setBackgroundColor);
    connect(dApp, &Application::setCpuMove, this, &CpuMonitorWidget::setMove);
    connect(dApp, &Application::setCpuSize, this, &CpuMonitorWidget::setSize);
    connect(dApp, &Application::setCpuCardEnabled, this, &CpuMonitorWidget::setCardEnabled);

    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAutoFillBackground(false);

    m_color = readIniColor("CpuDisplay/Color", QColor(56, 189, 248));
    m_fontColor = readIniColor("CpuDisplay/Color_Font", QColor(243, 247, 253));
    m_bgColor = readIniColor("CpuDisplay/Color_Background", QColor(15, 22, 36, 170));
    m_cardEnabled = IniManager::instance()->value("CpuDisplay/CardEnabled", false).toBool();
    m_opacity = qBound(0.0, m_color.alpha() / 255.0, 1.0);

    const int w = IniManager::instance()->value("CpuDisplay/Width", 0).toInt();
    const int h = IniManager::instance()->value("CpuDisplay/Height", 0).toInt();
    setSize(w, h);

    auto applyStoredLayout = [this]() {
        const QList<QScreen *> screens = QGuiApplication::screens();
        const QRect screenRect = screens.isEmpty() ? QRect(0, 0, 1920, 1080) : screens.at(0)->geometry();
        const QRect r = LayoutStore::resolveOnScreen(LayoutGeometry::WidgetKind::Cpu, size(), screenRect);
        move(r.topLeft());
    };
    applyStoredLayout();
    if (qobject_cast<Application *>(QCoreApplication::instance())) {
        connect(dApp, &Application::layoutChanged, this, [applyStoredLayout]() { applyStoredLayout(); });
    }}

void CpuMonitorWidget::updateCpuUsage(const QVector<double> &usage)
{
    m_history = usage;
    update();
}

void CpuMonitorWidget::setColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_color = color;
    m_opacity = qBound(0.0, color.alpha() / 255.0, 1.0);
    update();
}

void CpuMonitorWidget::setFontColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_fontColor = color;
    update();
}

void CpuMonitorWidget::setBackgroundColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_bgColor = color;
    update();
}

void CpuMonitorWidget::setCardEnabled(bool enabled)
{
    m_cardEnabled = enabled;
    update();
}

void CpuMonitorWidget::setMove(int x, int y)
{
    if (x <= 0 && y <= 0) {
        if (!qApp->screens().isEmpty()) {
            const QRect sg = qApp->screens().at(0)->geometry();
            // 默认与时间卡组成右上模块栅格：时间(460×108) 下方左侧为 CPU
            x = sg.left() + sg.width() - 460 - 48;
            y = sg.top() + 160;
        }
    }
    move(x, y);
}

void CpuMonitorWidget::setSize(int width, int height)
{
    if (width <= 0 || height <= 0) {
        resize(224, 144);
    } else {
        resize(width, height);
    }
}

void CpuMonitorWidget::paintEvent(QPaintEvent *event)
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

    // 顶部：强调色圆点 + CPU 标签，右侧精简型号
    const qreal headerY = qMax(13.0, h * 0.1);
    p.setPen(Qt::NoPen);
    p.setBrush(accent);
    p.drawEllipse(QPointF(padX + 3.5, headerY + 5.5), 3.5, 3.5);

    const QFont tagFont = uiFont(qMax(10, qRound(h * 0.082)), true);
    MonitorPaint::drawText(p, QRectF(padX + 12, headerY - 2, 70, 20), Qt::AlignLeft | Qt::AlignVCenter,
                           QStringLiteral("CPU"), tagFont, tc, halo);

    const QFont modelFont = uiFont(qMax(9, qRound(h * 0.074)), false);
    const QFontMetricsF fmModel(modelFont);
    const QString modelText = fmModel.elidedText(m_shortModel, Qt::ElideRight, static_cast<int>(w * 0.52));
    MonitorPaint::drawText(p, QRectF(padX, headerY - 2, w - 2 * padX, 20), Qt::AlignRight | Qt::AlignVCenter,
                           modelText, modelFont, muted, halo);

    // 中部：大号占用率 + 右侧线程数
    const double lastVal = m_history.isEmpty() ? 0.0 : qBound(0.0, m_history.last(), 100.0);
    const QString pctNum = QString::number(qRound(lastVal));
    QFont numFont = uiFont(qMax(20, qRound(h * 0.23)), true);
    QFont unitFont = uiFont(qMax(12, qRound(h * 0.12)), true);
    QFontMetricsF fmNum(numFont);
    const qreal midBaseline = h * 0.44 + fmNum.ascent() * 0.32;

    MonitorPaint::drawTextAt(p, QPointF(padX, midBaseline), pctNum, numFont, tc, halo);
    const qreal afterNumX = padX + fmNum.horizontalAdvance(pctNum) + 1;
    MonitorPaint::drawTextAt(p, QPointF(afterNumX, midBaseline), QStringLiteral("%"), unitFont, muted, halo);

    const QFont coreFont = uiFont(qMax(9, qRound(h * 0.074)), false);
    MonitorPaint::drawText(p, QRectF(w * 0.42, midBaseline - 20, w * 0.58 - padX, 22), Qt::AlignRight | Qt::AlignVCenter,
                           QStringLiteral("%1 线程").arg(qMax(1, QThread::idealThreadCount())), coreFont, muted, halo);

    // 底部 60 秒渐变曲线
    const QRectF sparkRect(padX, h * 0.55, w - 2 * padX, h * 0.34);
    MonitorPaint::drawSparkArea(p, sparkRect, m_history, accent, card, darkBg, 25.0, true);
}
