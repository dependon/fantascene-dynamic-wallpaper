#include "audiovisualizerwidget.h"

#include "application.h"
#include "audiocapture.h"
#include "ini/inimanager.h"
#include "monitorpaint.h"
#include "runtime/layoutstore.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QHideEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QScreen>
#include <QShowEvent>
#include <QTimer>

#include <cmath>

namespace {

QColor readColor(const QString &key, const QColor &def)
{
    const QVariant v = IniManager::instance()->value(key, def);
    if (v.canConvert<QColor>()) {
        const QColor c = v.value<QColor>();
        if (c.isValid())
            return c;
    }
    return def;
}

int styleFromKey(const QString &key)
{
    if (key == QLatin1String("mirror")) return 1;
    if (key == QLatin1String("wave")) return 2;
    if (key == QLatin1String("ring")) return 3;
    return 0;
}

int paletteFromKey(const QString &key)
{
    if (key == QLatin1String("rainbow")) return 1;
    if (key == QLatin1String("ice")) return 2;
    if (key == QLatin1String("sunset")) return 3;
    if (key == QLatin1String("custom")) return 4;
    return 0;
}

int smoothFromKey(const QString &key)
{
    if (key == QLatin1String("soft")) return 0;
    if (key == QLatin1String("sharp")) return 2;
    return 1;
}

QRect primaryScreenRect()
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    if (screens.isEmpty())
        return QRect(0, 0, 1920, 1080);
    return screens.at(0)->geometry();
}

} // namespace

AudioVisualizerWidget::AudioVisualizerWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAutoFillBackground(false);

    reloadFromIni();

    m_capture = new AudioCapture(this);
    connect(m_capture, &AudioCapture::pcmFrame, this, &AudioVisualizerWidget::onPcmFrame);
    connect(m_capture, &AudioCapture::stateChanged, this, [this](AudioCapture::State s) {
        onCaptureStateChanged(static_cast<int>(s));
    });
    connect(m_capture, &AudioCapture::errorTextChanged, this, &AudioVisualizerWidget::onCaptureErrorText);

    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(16);
    connect(m_tickTimer, &QTimer::timeout, this, &AudioVisualizerWidget::onTick);

    if (qobject_cast<Application *>(QCoreApplication::instance())) {
        connect(dApp, &Application::setAudioStyle, this, &AudioVisualizerWidget::setStyle);
        connect(dApp, &Application::setAudioPalette, this, &AudioVisualizerWidget::setPalette);
        connect(dApp, &Application::setAudioCustomColors, this, &AudioVisualizerWidget::setCustomColors);
        connect(dApp, &Application::setAudioColumns, this, &AudioVisualizerWidget::setColumns);
        connect(dApp, &Application::setAudioSensitivity, this, &AudioVisualizerWidget::setSensitivity);
        connect(dApp, &Application::setAudioSmooth, this, &AudioVisualizerWidget::setSmooth);
        connect(dApp, &Application::setAudioOpacity, this, &AudioVisualizerWidget::setOpacityPercent);
        connect(dApp, &Application::setAudioSize, this, &AudioVisualizerWidget::setSize);
        connect(dApp, &Application::setAudioCardEnabled, this, &AudioVisualizerWidget::setCardEnabled);
        connect(dApp, &Application::setAudioBackgroundColor, this, &AudioVisualizerWidget::setBackgroundColor);
        connect(dApp, &Application::layoutChanged, this, &AudioVisualizerWidget::onLayoutChanged);
    }
}

AudioVisualizerWidget::~AudioVisualizerWidget()
{
    if (m_tickTimer)
        m_tickTimer->stop();
    if (m_capture)
        m_capture->stop();
}

void AudioVisualizerWidget::reloadFromIni()
{
    IniManager *ini = IniManager::instance();
    m_style = qBound(0, styleFromKey(ini->value("AudioDisplay/Style", "bars").toString()), 3);
    m_palette = qBound(0, paletteFromKey(ini->value("AudioDisplay/Palette", "neon").toString()), 4);
    m_colorA = readColor("AudioDisplay/Color_A", QColor(0x22, 0xd3, 0xee));
    m_colorB = readColor("AudioDisplay/Color_B", QColor(0xf4, 0x72, 0xb6));
    m_columns = qBound(kMinColumns, ini->value("AudioDisplay/Columns", kDefaultColumns).toInt(), kMaxColumns);
    m_sensitivity = qBound(50.0, ini->value("AudioDisplay/Sensitivity", 150).toDouble(), 300.0);
    m_smooth = qBound(0, smoothFromKey(ini->value("AudioDisplay/Smooth", "standard").toString()), 2);
    m_opacityPercent = qBound(0, ini->value("AudioDisplay/Opacity", 100).toInt(), 100);
    m_cardEnabled = ini->value("AudioDisplay/CardEnabled", false).toBool();
    m_bgColor = readColor("AudioDisplay/Color_Background", QColor(15, 22, 36, 170));

    const int w = qBound(kMinWidth, ini->value("AudioDisplay/Width", kDefaultWidth).toInt(), kMaxWidth);
    const int h = qBound(kMinHeight, ini->value("AudioDisplay/Height", kDefaultHeight).toInt(), kMaxHeight);
    resize(w, h);
    m_levels.fill(0.0f, m_columns);
    m_display.fill(0.0f, m_columns);
    applyStoredLayout();
}

void AudioVisualizerWidget::applyStoredLayout()
{
    const QRect r = LayoutStore::resolveOnScreen(LayoutGeometry::WidgetKind::AudioVisualizer,
                                                 size(), primaryScreenRect());
    move(r.topLeft());
}

void AudioVisualizerWidget::onLayoutChanged()
{
    applyStoredLayout();
    update();
}

void AudioVisualizerWidget::setStyle(int style)
{
    const int s = qBound(0, style, 3);
    if (m_style == s)
        return;
    m_style = s;
    update();
}

void AudioVisualizerWidget::setPalette(int palette)
{
    const int p = qBound(0, palette, 4);
    if (m_palette == p)
        return;
    m_palette = p;
    update();
}

void AudioVisualizerWidget::setCustomColors(const QColor &colorA, const QColor &colorB)
{
    if (colorA.isValid())
        m_colorA = colorA;
    if (colorB.isValid())
        m_colorB = colorB;
    if (m_palette == 4)
        update();
}

void AudioVisualizerWidget::setColumns(int columns)
{
    const int c = qBound(kMinColumns, columns, kMaxColumns);
    if (m_columns == c)
        return;
    m_columns = c;
    m_levels.fill(0.0f, m_columns);
    m_display.fill(0.0f, m_columns);
    m_smoother.reset();
    m_hasFrame = false;
    update();
}

void AudioVisualizerWidget::setSensitivity(double percent)
{
    m_sensitivity = qBound(50.0, percent, 300.0);
}

void AudioVisualizerWidget::setSmooth(int level)
{
    m_smooth = qBound(0, level, 2);
}

void AudioVisualizerWidget::setOpacityPercent(int percent)
{
    const int p = qBound(0, percent, 100);
    if (m_opacityPercent == p)
        return;
    m_opacityPercent = p;
    update();
}

void AudioVisualizerWidget::setSize(int width, int height)
{
    const int w = qBound(kMinWidth, width, kMaxWidth);
    const int h = qBound(kMinHeight, height, kMaxHeight);
    if (size() != QSize(w, h))
        resize(w, h);
    applyStoredLayout();
    update();
}

void AudioVisualizerWidget::setBackgroundColor(const QColor &color)
{
    if (!color.isValid())
        return;
    m_bgColor = color;
    update();
}

void AudioVisualizerWidget::setCardEnabled(bool enabled)
{
    if (m_cardEnabled == enabled)
        return;
    m_cardEnabled = enabled;
    update();
}

void AudioVisualizerWidget::onPcmFrame(const QVector<qint16> &samples)
{
    const int cols = qBound(kMinColumns, m_columns, kMaxColumns);
    QVector<float> target = AudioAnalyzer::spectrum(samples, cols);
    const float gain = static_cast<float>(m_sensitivity / 100.0);
    for (float &v : target)
        v = qBound(0.0f, v * gain, 1.0f);
    m_levels = m_smoother.step(target, m_smooth);
    m_hasFrame = true;
    m_lastFrame.restart();
}

void AudioVisualizerWidget::onTick()
{
    const int cols = qBound(kMinColumns, m_columns, kMaxColumns);
    if (m_display.size() != cols) {
        m_display.fill(0.0f, cols);
        m_levels.fill(0.0f, cols);
    }
    if (m_hasFrame && m_lastFrame.isValid() && m_lastFrame.elapsed() > 1000) {
        m_hasFrame = false;
        m_levels.fill(0.0f, cols);
    }
    if (!m_hasFrame) {
        QVector<float> zeros(cols, 0.0f);
        m_levels = m_smoother.step(zeros, m_smooth);
    }
    for (int i = 0; i < cols; ++i) {
        const float t = m_levels.value(i, 0.0f);
        const float cur = m_display.value(i, 0.0f);
        m_display[i] = cur + (t - cur) * 0.35f;
    }
    update();
}

void AudioVisualizerWidget::onCaptureStateChanged(int state)
{
    if (!qobject_cast<Application *>(QCoreApplication::instance()))
        return;
    QString msg;
    switch (static_cast<AudioCapture::State>(state)) {
    case AudioCapture::State::Unavailable:
        msg = m_capture->lastError().isEmpty()
                ? tr("未检测到音频输出 · 等待 PulseAudio / PipeWire")
                : m_capture->lastError();
        break;
    case AudioCapture::State::Reconnecting:
        msg = tr("正在连接音频输出…");
        break;
    case AudioCapture::State::Running:
    case AudioCapture::State::Stopped:
    default:
        msg.clear();
        break;
    }
    Q_EMIT dApp->audioStatusChanged(msg);
}

void AudioVisualizerWidget::onCaptureErrorText(const QString &text)
{
    if (!m_capture || m_capture->state() != AudioCapture::State::Unavailable)
        return;
    if (!qobject_cast<Application *>(QCoreApplication::instance()))
        return;
    Q_EMIT dApp->audioStatusChanged(text);
}

void AudioVisualizerWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_lastFrame.restart();
    if (!m_tickTimer->isActive())
        m_tickTimer->start();
    if (m_capture)
        m_capture->start();
}

void AudioVisualizerWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    if (m_tickTimer)
        m_tickTimer->stop();
    if (m_capture)
        m_capture->stop();
    m_display.fill(0.0f);
    m_levels.fill(0.0f);
    m_smoother.reset();
    m_hasFrame = false;
}

QColor AudioVisualizerWidget::colorAt(double t) const
{
    return AudioAnalyzer::paletteColorAt(static_cast<AudioAnalyzer::Palette>(m_palette),
                                         t, m_colorA, m_colorB);
}

void AudioVisualizerWidget::drawGradientStops(QLinearGradient &grad, int alpha) const
{
    const QVector<QColor> cs = AudioAnalyzer::paletteColors(
            static_cast<AudioAnalyzer::Palette>(m_palette), m_colorA, m_colorB);
    if (cs.isEmpty())
        return;
    if (cs.size() == 1) {
        QColor c = cs.first();
        c.setAlpha(alpha);
        grad.setColorAt(0.0, c);
        grad.setColorAt(1.0, c);
        return;
    }
    for (int i = 0; i < cs.size(); ++i) {
        QColor c = cs.at(i);
        c.setAlpha(alpha);
        grad.setColorAt(static_cast<double>(i) / (cs.size() - 1), c);
    }
}

void AudioVisualizerWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const bool card = MonitorPaint::effectiveCardEnabled(m_cardEnabled, m_bgColor);
    MonitorPaint::drawCardBackground(p, QRectF(0, 0, width(), height()), m_bgColor, card);
    p.setOpacity(qBound(0, m_opacityPercent, 100) / 100.0);

    switch (static_cast<AudioAnalyzer::VisualStyle>(m_style)) {
    case AudioAnalyzer::VisualStyle::Mirror:
        paintBars(p, true);
        break;
    case AudioAnalyzer::VisualStyle::Wave:
        paintWave(p);
        break;
    case AudioAnalyzer::VisualStyle::Ring:
        paintRing(p);
        break;
    case AudioAnalyzer::VisualStyle::Bars:
    default:
        paintBars(p, false);
        break;
    }
}

void AudioVisualizerWidget::paintBars(QPainter &p, bool mirror) const
{
    const int n = qMax(2, m_columns);
    const qreal w = width();
    const qreal h = height();
    const qreal padX = qMin(22.0, w * 0.08);
    const qreal padTop = qMin(15.0, h * 0.12);
    const qreal padBottom = qMin(13.0, h * 0.10);
    const qreal plotW = qMax(1.0, w - 2.0 * padX);
    const qreal plotH = qMax(1.0, h - padTop - padBottom);
    const qreal baseY = h - padBottom;
    const qreal centerY = h * 0.5;

    p.setPen(Qt::NoPen);
    if (!mirror) {
        p.setBrush(QColor(148, 163, 184, 46));
        p.drawRect(QRectF(padX, baseY, plotW, 1.5));
    } else {
        p.setBrush(QColor(148, 163, 184, 30));
        p.drawRect(QRectF(padX, centerY, plotW, 1.2));
    }

    const AudioAnalyzer::BarMetrics m = AudioAnalyzer::barMetrics(plotW, n);
    const qreal bw = m.barWidth;
    const qreal offset = qMax(0.0, (m.slot - bw) / 2.0);

    for (int i = 0; i < n; ++i) {
        const qreal level = qBound(0.0, static_cast<double>(m_display.value(i, 0.0f)), 1.0);
        const QColor c = colorAt(static_cast<double>(i) / qMax(1, n - 1));
        const qreal x = padX + i * m.slot + offset;
        const qreal r = qMin(bw * 0.32, bw * 0.5);

        if (!mirror) {
            const qreal bh = qMax(2.0, level * plotH);
            const qreal rr = qMin(r, bh * 0.5);
            if (level < 0.01) {
                QColor idle = c;
                idle.setAlpha(115);
                p.setPen(Qt::NoPen);
                p.setBrush(idle);
                p.drawRoundedRect(QRectF(x, baseY - 2.0, bw, 2.0), qMin(rr, 1.0), qMin(rr, 1.0));
                continue;
            }
            QLinearGradient g(x, baseY, x, baseY - bh);
            QColor cBot = c;
            cBot.setAlpha(97);
            g.setColorAt(0.0, cBot);
            g.setColorAt(1.0, c);
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            p.drawRoundedRect(QRectF(x, baseY - bh, bw, bh), rr, rr);

            if (level > 0.04) {
                const qreal hl = qMin(bh, qMax(3.0, bw * 0.55));
                QLinearGradient hg(x, baseY - bh, x, baseY - bh + hl);
                hg.setColorAt(0.0, QColor(255, 255, 255, 217));
                hg.setColorAt(1.0, QColor(255, 255, 255, 0));
                p.setBrush(hg);
                const qreal hr = qMin(rr, hl * 0.5);
                p.drawRoundedRect(QRectF(x, baseY - bh, bw, hl), hr, hr);
            }
        } else {
            const qreal half = qMax(1.5, level * plotH * 0.46);
            const qreal rr = qMin(r, half);
            if (level < 0.01) {
                QColor idle = c;
                idle.setAlpha(115);
                p.setPen(Qt::NoPen);
                p.setBrush(idle);
                p.drawRoundedRect(QRectF(x, centerY - 1.5, bw, 3.0), qMin(rr, 1.0), qMin(rr, 1.0));
                continue;
            }
            QLinearGradient g(x, centerY - half, x, centerY + half);
            g.setColorAt(0.0, c);
            g.setColorAt(0.5, QColor(255, 255, 255, 235));
            g.setColorAt(1.0, c);
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            p.drawRoundedRect(QRectF(x, centerY - half, bw, half * 2.0), rr, rr);
        }
    }
}

void AudioVisualizerWidget::paintWave(QPainter &p) const
{
    const int n = qMax(2, m_columns);
    const qreal w = width();
    const qreal h = height();
    const qreal padX = qMin(22.0, w * 0.08);
    const qreal padTop = qMin(15.0, h * 0.12);
    const qreal padBottom = qMin(13.0, h * 0.10);
    const qreal plotW = qMax(1.0, w - 2.0 * padX);
    const qreal plotH = qMax(1.0, h - padTop - padBottom);
    const qreal slot = plotW / n;
    const qreal midY = h * 0.56;
    const qreal maxA = plotH * 0.46;

    QVector<QPointF> pts(n);
    for (int i = 0; i < n; ++i) {
        const qreal level = qBound(0.0, static_cast<double>(m_display.value(i, 0.0f)), 1.0);
        pts[i] = QPointF(padX + (i + 0.5) * slot, midY - level * maxA);
    }

    auto topPath = [&](qreal offsetY) {
        QPainterPath path;
        path.moveTo(pts.first().x(), pts.first().y() + offsetY);
        for (int i = 0; i < n - 1; ++i) {
            const QPointF p0 = pts.at(i);
            const QPointF p1 = pts.at(i + 1);
            const QPointF c1(p0.x() + slot * 0.4, p0.y() + offsetY);
            const QPointF c2(p1.x() - slot * 0.4, p1.y() + offsetY);
            path.cubicTo(c1, c2, QPointF(p1.x(), p1.y() + offsetY));
        }
        return path;
    };
    auto closedFill = [&](qreal offsetY) {
        QPainterPath path = topPath(offsetY);
        path.lineTo(padX + plotW, midY + offsetY);
        path.lineTo(padX, midY + offsetY);
        path.closeSubpath();
        return path;
    };

    // 倒影层
    const qreal reflOff = h * 0.26;
    QLinearGradient reflGrad(padX, 0, padX + plotW, 0);
    drawGradientStops(reflGrad, 46);
    p.setPen(Qt::NoPen);
    p.fillPath(closedFill(reflOff), QBrush(reflGrad));

    // 主填充
    QLinearGradient mainGrad(padX, 0, padX + plotW, 0);
    drawGradientStops(mainGrad, 230);
    p.fillPath(closedFill(0.0), QBrush(mainGrad));

    // 顶部描边（粗细随频段自适应）
    const qreal lw = AudioAnalyzer::waveStrokeWidth(slot);
    QPen pen(QColor(255, 255, 255, 150), lw, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawPath(topPath(0.0));
}

void AudioVisualizerWidget::paintRing(QPainter &p) const
{
    const int n = qMax(2, m_columns);
    const qreal w = width();
    const qreal h = height();
    const qreal side = qMin(w, h);
    const QPointF c(w / 2.0, h / 2.0);
    const qreal R = side * 0.20;
    const qreal maxLen = side * 0.26;

    // 内圈微光
    QRadialGradient rg(c, R * 1.5);
    rg.setColorAt(0.0, QColor(91, 140, 255, 0));
    rg.setColorAt(0.75, QColor(192, 132, 252, 14));
    rg.setColorAt(1.0, QColor(244, 114, 182, 40));
    p.setPen(Qt::NoPen);
    p.setBrush(rg);
    p.drawEllipse(c, R * 1.5, R * 1.5);

    // 基线圆环
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(148, 163, 184, 41), 1.5));
    p.drawEllipse(c, R, R);

    const qreal lw = AudioAnalyzer::ringStrokeWidth(R, n);
    for (int i = 0; i < n; ++i) {
        const double angle = -M_PI / 2.0 + (2.0 * M_PI * i) / n;
        const qreal level = qBound(0.0, static_cast<double>(m_display.value(i, 0.0f)), 1.0);
        const qreal len = qMax(2.0, level * maxLen);
        const QPointF a(c.x() + std::cos(angle) * R, c.y() + std::sin(angle) * R);
        const QPointF b(c.x() + std::cos(angle) * (R + len), c.y() + std::sin(angle) * (R + len));
        QColor col = colorAt(static_cast<double>(i) / qMax(1, n - 1));
        if (level < 0.01)
            col.setAlpha(115);
        p.setPen(QPen(col, lw, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(a, b);
    }
}
