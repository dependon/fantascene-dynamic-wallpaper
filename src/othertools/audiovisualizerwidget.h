#ifndef AUDIOVISUALIZERWIDGET_H
#define AUDIOVISUALIZERWIDGET_H

#include <QColor>
#include <QElapsedTimer>
#include <QVector>
#include <QWidget>

#include "audioanalyzer.h"

class AudioCapture;
class QTimer;
class QPainter;
class QLinearGradient;

/**
 * 桌面音频可视化控件：随系统音频输出实时律动的彩色音浪。
 * 四种样式（频谱柱 / 镜像柱 / 律动波浪 / 环形律动）；柱宽与线宽全部由频段数
 * 与控件尺寸自适应推导；静音时回落基线；不可用时保持细基线。
 */
class AudioVisualizerWidget : public QWidget
{
    Q_OBJECT
public:
    explicit AudioVisualizerWidget(QWidget *parent = nullptr);
    ~AudioVisualizerWidget() override;

    static constexpr int kMinColumns = 16;
    static constexpr int kMaxColumns = 96;
    static constexpr int kDefaultColumns = 48;
    static constexpr int kMinWidth = 200;
    static constexpr int kMinHeight = 60;
    static constexpr int kMaxWidth = 1600;
    static constexpr int kMaxHeight = 600;
    static constexpr int kDefaultWidth = 560;
    static constexpr int kDefaultHeight = 160;

    static QSize defaultWidgetSize() { return QSize(kDefaultWidth, kDefaultHeight); }

public Q_SLOTS:
    void setStyle(int style);
    void setPalette(int palette);
    void setCustomColors(const QColor &colorA, const QColor &colorB);
    void setColumns(int columns);
    void setSensitivity(double percent);
    void setSmooth(int level);
    void setOpacityPercent(int percent);
    void setSize(int width, int height);
    void setBackgroundColor(const QColor &color);
    void setCardEnabled(bool enabled);
    void onPcmFrame(const QVector<qint16> &samples);

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private Q_SLOTS:
    void onTick();
    void onCaptureStateChanged(int state);
    void onCaptureErrorText(const QString &text);

private:
    void reloadFromIni();
    void applyStoredLayout();
    void onLayoutChanged();
    void paintBars(QPainter &p, bool mirror) const;
    void paintWave(QPainter &p) const;
    void paintRing(QPainter &p) const;
    void rebuildPalette();
    void enterActive();
    void enterIdle();
    QColor colorAt(double t) const;
    void drawGradientStops(QLinearGradient &grad, int alpha) const;

    AudioCapture *m_capture{nullptr};
    QTimer *m_tickTimer{nullptr};
    AudioAnalyzer::Smoother m_smoother;
    QVector<float> m_levels;
    QVector<float> m_display;
    QVector<float> m_zeroLevels;
    QVector<QColor> m_paletteStops;
    QElapsedTimer m_lastFrame;
    QElapsedTimer m_lastTick;
    bool m_hasFrame{false};
    bool m_idle{false};

    int m_style{0};
    int m_palette{0};
    QColor m_colorA{0x22, 0xd3, 0xee};
    QColor m_colorB{0xf4, 0x72, 0xb6};
    int m_columns{kDefaultColumns};
    double m_sensitivity{150.0};
    int m_smooth{1};
    int m_opacityPercent{100};
    bool m_cardEnabled{false};
    QColor m_bgColor{15, 22, 36, 170};
};

#endif // AUDIOVISUALIZERWIDGET_H
