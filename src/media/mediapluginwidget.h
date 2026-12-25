#ifndef MEDIAPLUGINWIDGET_H
#define MEDIAPLUGINWIDGET_H

#include <QWidget>
#include "qmediawid.h"
#include "mpvwidget.h"
#include "application.h"
#include "runtime/rendereffects.h"

namespace Ui {
class MediaPluginWidget;
}

class MediaPluginWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MediaPluginWidget(QWidget *parent = nullptr);
    ~MediaPluginWidget();
    void setFile(const QString & path);
    void play();         //播放
    void stop();       //停止
    void pause();      //暂停
    void setVolume(int value); //音量

    // mpv特有
    void setAspect(double value); //设置比例
    // 阶段二：画面效果与填充模式（mpv 路径）
    void setRenderEffects(const RenderEffects &effects);
    void setFillMode(FillMode mode);
    RenderEffects renderEffects() const { return m_renderEffects; }
    FillMode fillMode() const { return m_fillMode; }
    void setProperty(const QString &name, const QVariant &value);
    QVariant getProperty(const QString &name) const;
    // 播放策略控制接口（阶段一）
    bool setFpsLimit(int fps);
    double positionSeconds() const;
    bool reload(bool disableHardwareDecoding);
    bool seek(double seconds);

Q_SIGNALS:
    void decodeFailed();

private Q_SLOTS:
    void setType(VideoWidgetType type);
private:
    bool applyVideoFilters();
    void applyFillMode();
    Ui::MediaPluginWidget *ui;
    VideoWidgetType m_currentType{Type_Mpv};
    MpvWidget * m_mpv{nullptr};
    QMediaWid * m_qmedia{nullptr};

    QString m_currentVideo;
    RenderEffects m_renderEffects;
    FillMode m_fillMode = FillMode::Cover;
    int m_fpsLimit = 0;
    bool m_filterWarned = false;
};

#endif // MEDIAPLUGINWIDGET_H
