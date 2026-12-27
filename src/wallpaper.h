/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * Author:     LiuMingHang <liuminghang0821@gmail.com>
 *
 * Maintainer: LiuMingHang <liuminghang0821@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#ifndef WALLPAPER_H
#define WALLPAPER_H

#include "mediapluginwidget.h"
#include "data.h"

#include <QTimer>
#include <QWidget>
#include <QHBoxLayout>
#include <QDateTime>
#include <QVBoxLayout>
#include <QSpacerItem>
#include <QHash>
#include <QMap>

#include "multiscreen/screentopology.h"
#include "multiscreen/playbackfanout.h"
#include "webwidget.h"
#include "desktop/iconview.h"
#include "runtime/slideshow.h"
#include "runtime/rendereffects.h"

#ifdef Q_OS_WINDOWS
#include <Windows.h>
#endif
class TimeDisplayWidget;
class MemoryMonitorWidget;
class CpuMonitorWidget;
class NetworkMonitorWidget;
class AudioVisualizerWidget;

class QLabel;
class QScreen;
class QResizeEvent;
struct PlannerInput;
class PlaybackController;
class WallpaperRenderer;
class ImageWallpaperWidget;
class TransitionOverlay;
#ifdef HAVE_LAYER_SHELL_QT
namespace Utils {
namespace LayerShell {
class WaylandWallpaperSurface;
}
}
#endif
//class Desktop;
class Wallpaper : public QWidget
{
    Q_OBJECT
public:
    explicit Wallpaper(QString path = nullptr, int currentScreen = 0, QWidget *parent = nullptr);
    ~Wallpaper() override;

    void changeScreenMode(ScreenMode mode);
    void LeftMouseMove(QWidget *eventsReciverWidget, QPoint clickPos);
    void LeftMouseRelease(QWidget *eventsReciverWidget, QPoint clickPos);
    void LeftMousePress(QWidget *eventsReciverWidget, QPoint clickPos);

    void setIconVisble(bool visble);
    void refreashLayout();

    /** 阶段一：只读播放状态（供 DBus 适配器查询） */
    QString playbackState() const;
    QString pauseReason() const;

protected:
    void resizeEvent(QResizeEvent *event) override;

public Q_SLOTS:
    void setFile(const QString &path);
    void setFile2(const QString &path);
    /** 按稳定屏幕键 / 连接器名 / "primary" 为该屏单独设置壁纸（D-Bus 扩展接口）。 */
    void setScreenFile(const QString &screenKeyOrName, const QString &path);
    /** 列出当前在线屏幕：key|name|primary 形式。 */
    QStringList listScreens() const;
    void setVolume(const qint32 volume);
    void setScreen(const int &index);
    void clear();
    void play();
    void pause();
    void stop();

    void slotrefreshPix(const QPixmap &pix);
    void slotsetScreenMode(const QString &mode);
    void updateGeometry();

    void slotMouseEvent();
    void slotMouseClick(const int &index);

    void slotActiveWallpaper(bool bRet);
    void slotWallpaperEventChanged(bool bRet);

    void setTimeVisible (bool bVisible );
    void setCpuVisible (bool bVisible );
    void setMemoryVisible (bool bVisible );
    void setNetworkVisible(bool bVisible );
    void setAudioVisible(bool bVisible );

private:
    friend class WallpaperRenderer;
    void setupPlaybackController();
    void fadeInMonitorWidgets();
    void updateStaticFallbackGeometry();

    // 多屏：统一拓扑、规划与聚合播放扇出
    void onTopologyChanged(const ScreenTopologySnapshot &snapshot);
    void applyMultiScreenPlans();
    void clearExtraScreens();
    void rebuildPlaybackFanout();
    QString primaryScreenKey() const;
    PlannerInput buildPlannerInput();

    // 阶段二：图片/动图路由、轮播与切换转场
    void displayPath(const QString &path, bool animate, bool fromSlideshow);
    void performDisplayPath(const QString &path, bool fromSlideshow);
    void applySlideshowOrUserPath(bool animate);
    void stopSlideshowTimer();
    void onSlideshowTick();
    void applyStoredRenderSettings();

    // 渲染器适配器回调（PlaybackRenderer 实现调用，不对外暴露）
    void rendererPlay();
    void rendererPause();
    void rendererStop();
    bool rendererSetFpsLimit(int fps);
    double rendererPosition() const;
    bool rendererReload(bool disableHardwareDecoding);
    bool rendererSeek(double seconds);
    void rendererShowStaticFallback(const QString &path);
    void rendererClearStaticFallback();

    void registerDesktop();
    void updateWindowTypeForLayering();
    bool isLayerShellController() const;
#ifdef HAVE_LAYER_SHELL_QT
    void syncWaylandScreens();
    void updateWaylandScreenFiles();
#endif
    bool event(QEvent *event) override;
    void showEvent(QShowEvent *event);

private Q_SLOTS:
    void onSysLockState(QString, QVariantMap key2value, QStringList);

    void slotSetMpvValue(const QString &key, const QString &value);

    void slotSetTransparency(const int value);
private:
    QHBoxLayout *mainlayout;

    MediaPluginWidget *m_media{nullptr};

    int m_currentScreen{0};
    QLabel *m_label2{nullptr};

    webWidget *m_webView{nullptr};
    QTimer *m_mouseWebEventTimer{nullptr};
    QPoint m_currentPos{0, 0};
//    ScreenMode m_cuurentMode{IdCopyScreen};
//    Desktop *de{nullptr};
    IconView *m_iconView{nullptr};

    qint64 m_lastHideWallpaper = 0;//用于区分上次隐藏的时间，用于关闭程序
    bool m_quitApp=false;

    TimeDisplayWidget * m_timedisplayWidget{nullptr};
    bool m_TimeVisible{false};
    CpuMonitorWidget * m_cpudisplayWidget{nullptr};
    bool m_CpuVisible{false};
    MemoryMonitorWidget * m_memorydisplayWidget{nullptr};
    bool m_MemoryVisible{false};
    NetworkMonitorWidget * m_networkMonitorWidget{nullptr};
    bool m_NetworkVisible{false};
    AudioVisualizerWidget * m_audioVisualizerWidget{nullptr};
    bool m_AudioVisible{false};

    QVBoxLayout *m_leftLayout{nullptr};
    QVBoxLayout *m_rightLayout{nullptr};
    QSpacerItem *m_leftSpacer{nullptr};
    QSpacerItem *m_rightSpacer{nullptr};
    qint32 m_volume{0};

    PlaybackController *m_playbackController{nullptr};
    WallpaperRenderer *m_renderer{nullptr};
    QLabel *m_staticLabel{nullptr};
    QTimer *m_frameWatcher{nullptr};

    ImageWallpaperWidget *m_imageWidget{nullptr};
    TransitionOverlay *m_transitionOverlay{nullptr};
    QTimer *m_slideshowTimer{nullptr};
    Slideshow::Controller m_slideshowController;
    QString m_userPath;
    QString m_activePath;
    bool m_usingImageMedia{false};
    bool m_slideshowActive{false};

    ScreenTopologyMonitor m_topologyMonitor;
    ScreenPlaybackFanout m_playbackFanout;
    QMap<QScreen *, MediaPluginWidget *> m_extraMedia;
    QMap<QScreen *, webWidget *> m_extraWeb;
    QHash<QScreen *, PlaybackRenderer *> m_extraRenderers;
    QHash<QScreen *, QString> m_extraSources;
    QVector<PlaybackRenderer *> m_ownedRenderers;

#ifdef HAVE_LAYER_SHELL_QT
    QHash<QScreen *, Utils::LayerShell::WaylandWallpaperSurface *> m_waylandSurfaces;
    QHash<QScreen *, PlaybackRenderer *> m_waylandRenderers;
#endif

#ifdef Q_OS_WINDOWS
    HHOOK hook;
    HWND workerW;
#endif

};

#endif // WALLPAPER_H
