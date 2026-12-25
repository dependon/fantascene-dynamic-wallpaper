#include "timedisplaywidget.h"
#include "application.h"
#include "inimanager.h"
#include "monitorpaint.h"
#include "runtime/layoutstore.h"
#include <QScreen>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QFontMetricsF>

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
QFont makeFont(const QString &family, int px, bool bold = false)
{
    QFont f(family);
    f.setPixelSize(qMax(8, px));
    f.setWeight(bold ? QFont::DemiBold : QFont::Normal);
    return f;
}
}

TimeDisplayWidget::TimeDisplayWidget(QWidget *parent)
    : QWidget(parent)
{
    connect(dApp, &Application::setTimeFontFamily, this, &TimeDisplayWidget::setFontFamily);
    connect(dApp, &Application::setTimeFontPointSize, this, &TimeDisplayWidget::setFontPointSize);
    connect(dApp, &Application::setTimeFontColor, this, &TimeDisplayWidget::setFontColor);
    connect(dApp, &Application::setTimeMove, this, &TimeDisplayWidget::setTimeMove);
    connect(dApp, &Application::setTimeFormat, this, &TimeDisplayWidget::setTimeFormat);
    connect(dApp, &Application::setTimeCardEnabled, this, &TimeDisplayWidget::setCardEnabled);
    connect(dApp, &Application::setTimeBackgroundColor, this, &TimeDisplayWidget::setBackgroundColor);

    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAutoFillBackground(false);

    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &TimeDisplayWidget::updateTime);
    timer->start(1000);

    const QString defFamily = QFont().defaultFamily();
    m_fontFamily = IniManager::instance()->value("TimeDisplay/FontName", defFamily).toString();
    if (m_fontFamily.isEmpty()) m_fontFamily = defFamily;
    m_fontSize = IniManager::instance()->value("TimeDisplay/FontSize", 25).toInt();
    if (m_fontSize <= 0) m_fontSize = 25;
    timeFormat = IniManager::instance()->value("TimeDisplay/TimeFormat", QStringLiteral("HH:mm:ss")).toString();

    m_fontColor = readIniColor("TimeDisplay/Color", QColor(243, 247, 253));
    m_bgColor = readIniColor("TimeDisplay/Color_Background", QColor(15, 22, 36, 170));
    m_cardEnabled = IniManager::instance()->value("TimeDisplay/CardEnabled", false).toBool();
    m_opacity = qBound(0.0, m_fontColor.alpha() / 255.0, 1.0);

    // 尺寸：未显式配置时用 460×108 基准按字号缩放
    int w = IniManager::instance()->value("TimeDisplay/Width", 0).toInt();
    int h = IniManager::instance()->value("TimeDisplay/Height", 0).toInt();
    if (w <= 0 || h <= 0) {
        const double scale = qBound(0.6, m_fontSize / 25.0, 2.5);
        w = qRound(460 * scale);
        h = qRound(108 * scale);
    }
    resize(w, h);

    auto applyStoredLayout = [this]() {
        const QList<QScreen *> screens = QGuiApplication::screens();
        const QRect screenRect = screens.isEmpty() ? QRect(0, 0, 1920, 1080) : screens.at(0)->geometry();
        const QRect r = LayoutStore::resolveOnScreen(LayoutGeometry::WidgetKind::Time, size(), screenRect);
        move(r.topLeft());
    };
    applyStoredLayout();
    if (qobject_cast<Application *>(QCoreApplication::instance())) {
        connect(dApp, &Application::layoutChanged, this, [applyStoredLayout]() { applyStoredLayout(); });
    }
    updateTime();
}

void TimeDisplayWidget::setFont(const QFont &font)
{
    m_fontFamily = font.family();
    if (font.pointSize() > 0) m_fontSize = font.pointSize();
    update();
}

void TimeDisplayWidget::setFontFamily(const QString &fontFamily)
{
    m_fontFamily = fontFamily.isEmpty() ? QFont().defaultFamily() : fontFamily;
    update();
}

void TimeDisplayWidget::setFontPointSize(int size)
{
    if (size <= 0) size = 25;
    m_fontSize = size;
    if (!IniManager::instance()->contains("TimeDisplay/Width") &&
        !IniManager::instance()->contains("TimeDisplay/Height")) {
        const double scale = qBound(0.6, m_fontSize / 25.0, 2.5);
        resize(qRound(460 * scale), qRound(108 * scale));
    }
    update();
}

void TimeDisplayWidget::setFontColor(const QColor &color)
{
    m_fontColor = color.isValid() ? color : QColor(243, 247, 253);
    m_opacity = qBound(0.0, m_fontColor.alpha() / 255.0, 1.0);
    update();
}

void TimeDisplayWidget::setBackgroundColor(const QColor &color)
{
    if (!color.isValid()) return;
    m_bgColor = color;
    update();
}

void TimeDisplayWidget::setTimeMove(int x, int y)
{
    if (x <= 0 && y <= 0) {
        if (!qApp->screens().isEmpty()) {
            const QRect sg = qApp->screens().at(0)->geometry();
            x = sg.left() + sg.width() - width() - 48;
            y = sg.top() + 40;
        }
    }
    move(x, y);
}

void TimeDisplayWidget::setTimeFormat(const QString &format)
{
    timeFormat = format;
    updateTime();
}

void TimeDisplayWidget::setCardEnabled(bool enabled)
{
    m_cardEnabled = enabled;
    update();
}

void TimeDisplayWidget::updateTime()
{
    m_timeText = MonitorFormat::formatTime(QDateTime::currentDateTime(), timeFormat);
    update();
}

void TimeDisplayWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setOpacity(m_opacity);

    const bool card = MonitorPaint::effectiveCardEnabled(m_cardEnabled, m_bgColor);
    MonitorPaint::drawCardBackground(p, QRectF(0, 0, width(), height()), m_bgColor, card);

    const bool darkBg = card ? MonitorPaint::isDarkBg(m_bgColor) : true;
    QColor tc = MonitorFormat::readableTextColor(m_fontColor, m_bgColor, card);
    tc.setAlpha(255);
    QColor muted = tc;
    muted.setAlpha(170);
    const bool halo = !card;
    const QString family = m_fontFamily.isEmpty() ? QFont().defaultFamily() : m_fontFamily;
    const double w = width(), h = height();

    if (!m_timeText.split) {
        // 自定义格式：按原格式整行展示，字号自适应宽度
        int px = qBound(14, qRound(h * 0.34), 64);
        QFont f = makeFont(family, px, true);
        const double availW = w * 0.88;
        while (px > 12 && QFontMetricsF(f).horizontalAdvance(m_timeText.full) > availW) {
            px -= 1;
            f = makeFont(family, px, true);
        }
        QFontMetricsF fm(f);
        const qreal baseline = (h + fm.ascent() - fm.descent()) / 2.0;
        MonitorPaint::drawTextAt(p, QPointF(w * 0.06, baseline), m_timeText.full, f, tc, halo);
        return;
    }

    const qreal marginX = w * 0.052;
    int clockPx = qMax(22, qRound(h * 0.46));
    int secPx = qMax(13, qRound(h * 0.21));
    int datePx = qMax(11, qRound(h * 0.14));
    int weekPx = qMax(10, qRound(h * 0.12));

    QFont clockFont, secFont, dateFont, weekFont;
    qreal clockW = 0, secW = 0, dateW = 0, weekTextW = 0;
    const auto measure = [&](int cpx, int spx, int dpx, int wpx) {
        clockFont = makeFont(family, cpx, true);
        secFont = makeFont(family, spx, false);
        dateFont = makeFont(family, dpx, false);
        weekFont = makeFont(family, wpx, true);
        clockW = QFontMetricsF(clockFont).horizontalAdvance(m_timeText.clock);
        secW = m_timeText.showSeconds ? QFontMetricsF(secFont).horizontalAdvance(m_timeText.seconds) : 0;
        dateW = QFontMetricsF(dateFont).horizontalAdvance(m_timeText.date);
        weekTextW = QFontMetricsF(weekFont).horizontalAdvance(m_timeText.weekday);
    };
    measure(clockPx, secPx, datePx, weekPx);

    const qreal rightContentW = qMax(dateW, weekTextW + 20);
    const qreal leftW = clockW + (m_timeText.showSeconds ? secW + 4 : 0);
    const qreal availTotal = w - 2 * marginX - rightContentW - 18;
    if (leftW > availTotal && leftW > 1.0) {
        const double k = qMax(0.4, availTotal / leftW);
        clockPx = qMax(14, qRound(clockPx * k));
        secPx = qMax(10, qRound(secPx * k));
        measure(clockPx, secPx, datePx, weekPx);
    }

    const QFontMetricsF fmClock(clockFont);
    const qreal clockBaseline = (h + fmClock.ascent() - fmClock.descent()) / 2.0 - h * 0.01;
    MonitorPaint::drawTextAt(p, QPointF(marginX, clockBaseline), m_timeText.clock, clockFont, tc, halo);
    if (m_timeText.showSeconds) {
        MonitorPaint::drawTextAt(p, QPointF(marginX + clockW + 4, clockBaseline), m_timeText.seconds, secFont, muted, halo);
    }

    // 右侧日期 + 星期胶囊
    const qreal dateH = QFontMetricsF(dateFont).height() + 2;
    const qreal pillH = qBound<qreal>(20.0, h * 0.23, 30.0);
    const qreal pillW = weekTextW + 20;
    const qreal blockH = dateH + 6 + pillH;
    const qreal blockTop = (h - blockH) / 2.0;
    const qreal rightEdge = w - marginX;

    MonitorPaint::drawText(p, QRectF(rightEdge - rightContentW - 12, blockTop, rightContentW + 12, dateH),
                           Qt::AlignRight | Qt::AlignVCenter, m_timeText.date, dateFont, tc, halo);

    QPainterPath pill;
    const QRectF pillRect(rightEdge - pillW, blockTop + dateH + 6, pillW, pillH);
    pill.addRoundedRect(pillRect, pillH / 2.0, pillH / 2.0);
    QColor pillBg(56, 189, 248, darkBg ? 44 : 30);
    if (!card) pillBg = QColor(8, 14, 24, 105);
    p.fillPath(pill, pillBg);
    QColor pillFg = darkBg ? QColor(125, 211, 252) : QColor(2, 132, 199);
    if (!card) pillFg = QColor(165, 243, 252);
    MonitorPaint::drawText(p, pillRect, Qt::AlignCenter, m_timeText.weekday, weekFont, pillFg, false);
}
