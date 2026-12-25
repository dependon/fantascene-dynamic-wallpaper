#ifndef MEMORYMONITORWIDGET_H
#define MEMORYMONITORWIDGET_H

#include <QWidget>
#include "systemmonitor.h"

/**
 * @brief 桌面内存监控控件（QPainter 自绘圆环进度，不依赖 QtCharts / USE_CHARTS）。
 */
class MemoryMonitorWidget : public QWidget
{
    Q_OBJECT
public:
    explicit MemoryMonitorWidget(QWidget *parent = nullptr);

public Q_SLOTS:
    void updateMemoryUsage(const QVector<double> &usage);
    void setMove(int x, int y);
    void setColor(const QColor &color);
    void setFontColor(const QColor &color);
    void setBackgroundColor(const QColor &color);
    void setSize(int width, int height);
    void setCardEnabled(bool enabled);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    SystemMonitor *m_monitor{nullptr};
    double m_percent{0.0};
    MonitorFormat::MemoryStats m_stats;
    QColor m_color{QColor(167, 139, 250)};
    QColor m_fontColor{QColor(243, 247, 253)};
    QColor m_bgColor{QColor(15, 22, 36, 170)};
    double m_opacity{1.0};
    bool m_cardEnabled{false};
};

#endif // MEMORYMONITORWIDGET_H
