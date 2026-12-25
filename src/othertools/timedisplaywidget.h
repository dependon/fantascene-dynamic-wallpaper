#ifndef TIMEDISPLAYWIDGET_H
#define TIMEDISPLAYWIDGET_H

#include <QWidget>
#include <QTimer>
#include <QDateTime>
#include "monitorformat.h"

/**
 * @brief 桌面时间控件（QPainter 自绘：大号时分秒 + 日期星期分栏，兼容自定义格式）。
 */
class TimeDisplayWidget : public QWidget
{
    Q_OBJECT
public:
    TimeDisplayWidget(QWidget *parent = nullptr);

public Q_SLOTS:
    // 设置字体的接口
    void setFontFamily(const QString &fontFamily);
    // 设置字体大小的接口（按基准字号等比缩放整体尺寸）
    void setFontPointSize(int size);
    // 设置字体颜色的接口（颜色 alpha 同时承载「透明度」滑块的控件整体不透明度）
    void setFontColor(const QColor &color);
    // 设置卡片背景色（含 alpha；alpha=0 等同不绘制卡片）
    void setBackgroundColor(const QColor &color);
    // 设置时间控件位置
    void setTimeMove(int x, int y);
    // 设置时间显示格式
    void setTimeFormat(const QString &format);
    // 卡片 / 无卡片切换
    void setCardEnabled(bool enabled);
    // 直接设置字体
    void setFont(const QFont &font);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QTimer *timer{nullptr};
    QString timeFormat;
    QString m_fontFamily;
    int m_fontSize{25};
    QColor m_fontColor{QColor(243, 247, 253)};
    QColor m_bgColor{QColor(15, 22, 36, 170)};
    bool m_cardEnabled{false};
    double m_opacity{1.0};
    MonitorFormat::TimeText m_timeText;

private Q_SLOTS:
    void updateTime();
};

#endif // TIMEDISPLAYWIDGET_H
