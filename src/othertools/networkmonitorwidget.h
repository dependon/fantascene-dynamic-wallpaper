#ifndef NETWORKMONITORWIDGET_H
#define NETWORKMONITORWIDGET_H

#include <QWidget>
#include "systemmonitor.h"

/**
 * @brief 桌面网速监控控件（QPainter 自绘上下行数值 + 各自 60s 迷你曲线）。
 */
class NetworkMonitorWidget : public QWidget
{
    Q_OBJECT
public:
    explicit NetworkMonitorWidget(QWidget *parent = nullptr);

public Q_SLOTS:
    void updateUploadSpeed(const QVector<double> &speed);
    void updateDownloadSpeed(const QVector<double> &speed);
    void setMove(int x, int y);
    void setFontUpColor(const QColor &color);
    void setFontDownColor(const QColor &color);
    void setBackgroundColor(const QColor &color);
    void setSize(int width, int height);
    void setCardEnabled(bool enabled);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<double> m_upHistory;
    QVector<double> m_downHistory;
    SystemMonitor *monitor{nullptr};
    QColor m_upColor{QColor(52, 211, 153)};
    QColor m_downColor{QColor(56, 189, 248)};
    QColor m_bgColor{QColor(15, 22, 36, 170)};
    double m_opacity{1.0};
    bool m_cardEnabled{false};
};

#endif // NETWORKMONITORWIDGET_H
