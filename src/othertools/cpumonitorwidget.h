#ifndef CPUMONITORWIDGET_H
#define CPUMONITORWIDGET_H

#include <QWidget>
#include "systemmonitor.h"

/**
 * @brief 桌面 CPU 监控控件（QPainter 自绘，不再依赖 QtCharts / USE_CHARTS）。
 */
class CpuMonitorWidget : public QWidget
{
    Q_OBJECT
public:
    explicit CpuMonitorWidget(QWidget *parent = nullptr);

public Q_SLOTS:
    void updateCpuUsage(const QVector<double> &usage);
    void setMove(int x, int y);
    void setColor(const QColor &color);
    void setFontColor(const QColor &color);
    void setBackgroundColor(const QColor &color);
    void setSize(int width, int height);
    void setCardEnabled(bool enabled);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<double> m_history;
    QString m_shortModel;
    SystemMonitor *m_monitor{nullptr};
    QColor m_color{QColor(56, 189, 248)};
    QColor m_fontColor{QColor(243, 247, 253)};
    QColor m_bgColor{QColor(15, 22, 36, 170)};
    double m_opacity{1.0};
    bool m_cardEnabled{false};
};

#endif // CPUMONITORWIDGET_H
