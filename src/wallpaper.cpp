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
#include "wallpaper.h"

#ifdef HAVE_LAYER_SHELL_QT
#include "utils/wayland_utils.h"

using Utils::LayerShell::WaylandWallpaperSurface;
#endif

#ifdef Q_OS_LINUX
#include <xcb/xcb.h>
#include <xcb/xcb_ewmh.h>
#include <malloc.h>
#endif

#include <QFileDialog>
#include <QStandardPaths>
#include <QApplication>

#include <QScreen>
#include <QApplication>
#include <QPainter>
#include <QTimer>
#include <QGraphicsOpacityEffect>

#include <QDebug>
#include <QLabel>
#include <QDBusConnection>
#include <QFontDatabase>
#include <QDir>
#include <QFileInfo>
#include <QUrl>

#include <QGuiApplication>
#include <QEvent>
#include <QMouseEvent>
#include "ini/inimanager.h"

#ifdef Q_OS_LINUX
//#include <X11/Xlib.h>
//#include <X11/Xutil.h>

#include <X11/Xatom.h>
#include <X11/Xproto.h>
//#include <X11/extensions/shape.h>
//#include <X11/extensions/Xrender.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <stdio.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/types.h>
#endif

#include <iostream>
#include <QStandardPaths>
#include <QScreen>


#ifdef USE_WEBENGINE

#include <QWebEngineView>
#endif

#include "application.h"
#include "runtime/playbackcontroller.h"
#include "runtime/playbacksettings.h"
#include "runtime/presenceservice.h"
#include "runtime/rendereffects.h"
#include "runtime/slideshow.h"
#include "runtime/transitions.h"
#include "runtime/wallpapertypes.h"
#include "media/imagewallpaperwidget.h"
#include "media/transitionoverlay.h"
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QTimer>
#include <QLinearGradient>
#include <QPainter>
#include <QFontMetrics>
#include "othertools/timedisplaywidget.h"
#include "othertools/memorymonitorwidget.h"
#include "othertools/cpumonitorwidget.h"
#include "othertools/systemmonitor.h"
#include "othertools/networkmonitorwidget.h"
#include "othertools/audiovisualizerwidget.h"
#include "utils/inpageui.h"

/**
 * @brief 把 Wallpaper 的媒体组件适配成 PlaybackRenderer（阶段一播放策略落地用）
 */
class WallpaperRenderer : public PlaybackRenderer
{
public:
    explicit WallpaperRenderer(Wallpaper *wallpaper) : m_wallpaper(wallpaper) {}
    void play() override { m_wallpaper->rendererPlay(); }
    void pause() override { m_wallpaper->rendererPause(); }
    void stop() override { m_wallpaper->rendererStop(); }
    bool setFpsLimit(int fps) override { return m_wallpaper->rendererSetFpsLimit(fps); }
    double position() const override { return m_wallpaper->rendererPosition(); }
    bool reload(bool disableHardwareDecoding) override
    {
        return m_wallpaper->rendererReload(disableHardwareDecoding);
    }
    bool seek(double seconds) override { return m_wallpaper->rendererSeek(seconds); }
    void showStaticFallback(const QString &path) override
    {
        m_wallpaper->rendererShowStaticFallback(path);
    }
    void clearStaticFallback() override { m_wallpaper->rendererClearStaticFallback(); }

private:
    Wallpaper *m_wallpaper;
};

Wallpaper::Wallpaper(QString path, int currentScreen, QWidget *parent)
        : QWidget(parent), m_currentScreen(currentScreen) {
    // 保持 Qt::Tool，作为壁纸窗口，通过 X11 属性控制层级
    this->setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnBottomHint);
    setAttribute(Qt::WA_TranslucentBackground);

    QHBoxLayout *layout = new QHBoxLayout;
    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 0);
    setLayout(layout);

    QVBoxLayout *leftlayout = new QVBoxLayout();
    leftlayout->setSpacing(0);
    leftlayout->setContentsMargins(0, 0, 0, 0);

    m_leftLayout = new QVBoxLayout();
    m_leftLayout->setSpacing(0);
    m_leftLayout->setContentsMargins(0, 0, 0, 0);
    m_leftLayout->setObjectName(QString::fromUtf8("left"));

    m_leftSpacer = new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding);

    leftlayout->addLayout(m_leftLayout);
    leftlayout->addItem(m_leftSpacer);


    QVBoxLayout *rightlayout = new QVBoxLayout();
    rightlayout->setSpacing(0);
    rightlayout->setContentsMargins(0, 0, 0, 0);

    m_rightLayout = new QVBoxLayout();
    m_rightLayout->setSpacing(0);
    m_rightLayout->setContentsMargins(0, 0, 0, 0);
    m_rightLayout->setObjectName(QString::fromUtf8("right"));

    m_rightSpacer = new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding);

    rightlayout->addLayout(m_rightLayout);
    rightlayout->addItem(m_rightSpacer);


    layout->addLayout(leftlayout);
    layout->addLayout(rightlayout);

    registerDesktop();

    // 桌面根窗口自带页内 UI 宿主：图标浮层的提示/确认/选应用渲染在本窗口内
    InPageUi::attach(this);

    setupPlaybackController();

    connect(dApp, &Application::refreshPix, this, &Wallpaper::slotrefreshPix);
    connect(dApp, &Application::setScreenMode, this, &Wallpaper::slotsetScreenMode);

    connect(dApp, &Application::setPlayPath, this, &Wallpaper::setFile);
    connect(dApp, &Application::setPlayPath2, this, &Wallpaper::setFile2);
    connect(dApp, &Application::setMpvPlay, this, &Wallpaper::play);
    connect(dApp, &Application::setMpvpause, this, &Wallpaper::pause);
    connect(dApp, &Application::setMpvstop, this, &Wallpaper::stop);
    connect(dApp, &Application::setMpvVolume, this, &Wallpaper::setVolume);
    connect(dApp, &Application::setScreen, this, &Wallpaper::setScreen);
    connect(dApp, &Application::sigupdateGeometry, this, &Wallpaper::updateGeometry);
    connect(dApp, &Application::setMpvValue, this, &Wallpaper::slotSetMpvValue);
    connect(dApp, &Application::renderEffectsChanged, this, [this]() {
        applyStoredRenderSettings();
    });
    connect(dApp, &Application::slideshowChanged, this, [this]() {
        applySlideshowOrUserPath(true);
    });

    m_slideshowTimer = new QTimer(this);
    m_slideshowTimer->setSingleShot(false);
    connect(m_slideshowTimer, &QTimer::timeout, this, &Wallpaper::onSlideshowTick);

    connect(dApp, &Application::sigSetTransparency, this, &Wallpaper::slotSetTransparency);
    connect(dApp, &Application::sigWallpaperTopChanged, this, &Wallpaper::slotActiveWallpaper);
    connect(dApp, &Application::sigWallpaperEventChanged, this, &Wallpaper::slotWallpaperEventChanged);
    // 设置控件显示
    connect(dApp, &Application::setTimeVisible, this, &Wallpaper::setTimeVisible, Qt::DirectConnection);
    connect(dApp, &Application::setCpuVisible, this, &Wallpaper::setCpuVisible, Qt::DirectConnection);
    connect(dApp, &Application::setMemoryVisible, this, &Wallpaper::setMemoryVisible, Qt::DirectConnection);
    connect(dApp, &Application::setNetworkVisible, this, &Wallpaper::setNetworkVisible, Qt::DirectConnection);
    connect(dApp, &Application::setAudioVisible, this, &Wallpaper::setAudioVisible, Qt::DirectConnection);


    QScreen *primaryScreen = QGuiApplication::primaryScreen();
    if (primaryScreen) {
        // 监听屏幕大小变化信号
        QObject::connect(primaryScreen, &QScreen::geometryChanged, this, [=]() {
            QTimer::singleShot(1000, this, &Wallpaper::updateGeometry);
            updateGeometry();
        });
    }

#ifdef HAVE_LAYER_SHELL_QT
    if (isLayerShellController()) {
        connect(qApp, &QGuiApplication::screenAdded, this, [this](QScreen *) {
            QTimer::singleShot(0, this, &Wallpaper::syncWaylandScreens);
        });
        connect(qApp, &QGuiApplication::screenRemoved, this, [this](QScreen *) {
            QTimer::singleShot(0, this, &Wallpaper::syncWaylandScreens);
        });
        connect(qApp, &QGuiApplication::primaryScreenChanged,
                this, [this](QScreen *) { updateWaylandScreenFiles(); });
    }
#endif

    QDBusConnection::sessionBus().connect("com.deepin.SessionManager", "/com/deepin/SessionManager",
                                          "org.freedesktop.DBus.Properties", "PropertiesChanged", this,
                                          SLOT(onSysLockState(QString, QVariantMap, QStringList)));

    m_mouseWebEventTimer = new QTimer(this);
    connect(m_mouseWebEventTimer, SIGNAL(timeout()), this, SLOT(slotMouseEvent()));
    m_mouseWebEventTimer->start(50);

    QString paths = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
#ifdef Q_OS_LINUX
    m_iconView = new IconView(0, paths, this);
    connect(m_iconView, &IconView::sigMouseClick, this, &Wallpaper::slotMouseClick);
    m_iconView->move(0, 0);
#endif
    QTimer::singleShot(1, this, &Wallpaper::updateGeometry);
    QTimer::singleShot(1000, this, [=] {
        int index = 0;
        int index1 = 0;
        for (const QString &arg: qApp->arguments()) {
            if (index != 0) {
                if (QFileInfo(arg).isFile()) {
                    setFile(arg);
                    setFile2(arg);
                    play();
                    index1++;
                }
            }
            index++;
        }
        if (index1 == 0) {
            QString defaultVideo = "/usr/share/fantascene-dynamic-wallpaper/normal/normal.mp4";
            QString defaultVideoPath1 = dApp->m_moreData.defaultPath1;
            QString defaultVideoPath2 = dApp->m_moreData.defaultPath2;

            bool isUrl = defaultVideoPath1.startsWith("http://") || defaultVideoPath1.startsWith("https://");
            if (defaultVideoPath1.isEmpty() || (!isUrl && !QFile::exists(defaultVideoPath1))) {
                defaultVideoPath1 = defaultVideo;
            }

            isUrl = defaultVideoPath2.startsWith("http://") || defaultVideoPath2.startsWith("https://");
            if (defaultVideoPath2.isEmpty() || (!isUrl && !QFile::exists(defaultVideoPath2))) {
                defaultVideoPath2 = defaultVideo;
            }

            QString playPath1 = dApp->m_currentPath.replace("file://", "");
            QString playPath2 = dApp->m_currentPath2.replace("file://", "");

            isUrl = playPath1.startsWith("http://") || playPath1.startsWith("https://");
            if (playPath1.isEmpty() || (!isUrl && !QFile::exists(playPath1))) {
                playPath1 = defaultVideoPath1;
            }

            setFile(playPath1);

            // 双屏逻辑
            if (QGuiApplication::screens().size() > 1) {
                isUrl = playPath2.startsWith("http://") || playPath2.startsWith("https://");

                if (playPath2.isEmpty() || (!isUrl && !QFile::exists(playPath2))) {
                    playPath2 = defaultVideoPath2;
                }
                if (dApp->m_isPath2) setFile2(playPath2); // 非独立显示器时显示器2要和显示器1一样壁纸
                else setFile2(playPath1);
            }

            dApp->m_currentPath = QFileInfo(playPath1).filePath();
            Q_EMIT dApp->pathChanged(dApp->m_currentPath);

            dApp->m_currentPath2 = QFileInfo(playPath2).filePath();
            Q_EMIT dApp->pathChanged2(dApp->m_currentPath2);

            play();
            slotActiveWallpaper(dApp->m_moreData.isTop);
        }

//        QTimer::singleShot(100, [ = ] {
//            updateGeometry();
//        });
    });

    setVolume(0);
    if (IniManager::instance()->contains("Wallpaper/EventPenetration")) {
        bool bEvent = IniManager::instance()->value("Wallpaper/EventPenetration").toBool();
        if (bEvent) {
            slotWallpaperEventChanged(bEvent);
        }
    }

    m_TimeVisible = IniManager::instance()->value("TimeDisplay/Visible", false).toBool();
    m_CpuVisible = IniManager::instance()->value("CpuDisplay/Visible", false).toBool();
    m_MemoryVisible = IniManager::instance()->value("MemoryDisplay/Visible", false).toBool();
    m_NetworkVisible = IniManager::instance()->value("NetworkDisplay/Visible", false).toBool();
    m_AudioVisible = IniManager::instance()->value("AudioDisplay/Visible", false).toBool();

}

Wallpaper::~Wallpaper()
{
    InPageUi::detach(this);
    delete m_renderer;
    m_renderer = nullptr;
#ifdef HAVE_LAYER_SHELL_QT
    if (m_iconView && isLayerShellController()) {
        m_iconView->setParent(this);
    }
    qDeleteAll(m_waylandSurfaces);
    m_waylandSurfaces.clear();
#endif
}

/**
 * @brief 判断当前 Wayland 合成器是否支持 layer-shell 协议
 * @return 操作成功返回 true，否则返回 false
 */
bool Wallpaper::isLayerShellController() const
{
#ifdef HAVE_LAYER_SHELL_QT
    return QGuiApplication::platformName() == QLatin1String("wayland");
#else
    return false;
#endif
}

#ifdef HAVE_LAYER_SHELL_QT
/**
 * @brief 同步 Wayland 屏幕列表与配置
 */
void Wallpaper::syncWaylandScreens()
{
    if (!isLayerShellController() ||
        !Utils::LayerShell::IsLayerShellAvailable()) {
        return;
    }

    const QList<QScreen *> screens = QGuiApplication::screens();
    for (auto it = m_waylandSurfaces.begin(); it != m_waylandSurfaces.end();) {
        if (!screens.contains(it.key())) {
            if (m_iconView && m_iconView->parentWidget() == it.value()) {
                m_iconView->setParent(this);
                m_iconView->hide();
            }
            delete it.value();
            it = m_waylandSurfaces.erase(it);
        } else {
            ++it;
        }
    }

    for (QScreen *screen : screens) {
        if (!m_waylandSurfaces.contains(screen)) {
            auto *surface = new WaylandWallpaperSurface(screen);
            surface->SetEventPenetration(dApp->m_moreData.isEventPenetration);
            surface->SetVolume(m_volume);
            m_waylandSurfaces.insert(screen, surface);
        }
    }

    dApp->m_currentScreenNum = screens.size();
    updateWaylandScreenFiles();
}

/**
 * @brief 更新各 Wayland 屏幕对应的壁纸文件
 */
void Wallpaper::updateWaylandScreenFiles()
{
    if (!isLayerShellController() ||
        !Utils::LayerShell::IsLayerShellAvailable()) {
        return;
    }

    QScreen *primary = QGuiApplication::primaryScreen();
    for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
        surface->SetOverlayWidget(nullptr);
    }
    for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
        const bool isPrimary = surface->screen() == primary;
        surface->SetPrimary(isPrimary);
        surface->SetOverlayWidget(isPrimary && dApp->m_moreData.isShowDesktopIcon
                                      ? m_iconView
                                      : nullptr);
        const QString path = (!isPrimary && dApp->m_isPath2)
                ? dApp->m_currentPath2 : dApp->m_currentPath;
        if (!path.isEmpty()) {
            surface->SetFile(path);
            if (dApp->m_currentIsPlay) {
                surface->Play();
            } else {
                surface->Pause();
            }
        }
    }
}
#endif

/**
 * @brief 切换屏幕显示模式
 * @param mode 模式
 */
void Wallpaper::changeScreenMode(ScreenMode mode) {
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        Q_UNUSED(mode);
        updateWaylandScreenFiles();
#endif
        return;
    }
    switch (mode) {
        case IdCopyScreen: {
            if (QGuiApplication::screens().size() > 1) {
                QString path = dApp->m_currentPath;
                if (dApp->m_isPath2) {
                    path = dApp->m_currentPath2;
                }
                setFile2(path);
            }
            break;
        }
        case IdlayoutScreen: {
            if (nullptr != m_webView2) {
                m_rightLayout->removeWidget(m_webView2);
                delete m_webView2;
                m_webView2 = nullptr;
            }
            if (nullptr != m_media2) {
                m_rightLayout->removeWidget(m_media2);
                delete m_media2;
                m_media2 = nullptr;
            }
            break;
        }
        case IdManualSet: {
            if (nullptr != m_webView2) {
                m_rightLayout->removeWidget(m_webView2);
                delete m_webView2;
                m_webView2 = nullptr;
            }
            if (nullptr != m_media2) {
                m_rightLayout->removeWidget(m_media2);
                delete m_media2;
                m_media2 = nullptr;
            }
            break;
        }
        default:
            break;
    }
    //暂时调用两次,为保证切换顺利
    QTimer::singleShot(10, this, [=] {
        updateGeometry();
    });
    updateGeometry();
}

/**
 * @brief 设置壁纸渲染到指定屏幕
 * @param index 索引
 */
void Wallpaper::setScreen(const int &index) {
    m_currentScreen = index;
}

/**
 * @brief 判断壁纸路径是否为网页类型（网络地址或本地 html/网页包目录）
 * @param path 壁纸路径或 URL
 * @return 网页壁纸返回 true
 */
static bool isWebWallpaper(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (trimmed.isEmpty()) {
        return false;
    }
    const QUrl url(trimmed);
    if (url.isValid() && !url.scheme().isEmpty()) {
        const QString scheme = url.scheme().toLower();
        if (scheme == QLatin1String("http") || scheme == QLatin1String("https")) {
            return true;
        }
        if (scheme == QLatin1String("file")) {
            return isWebWallpaper(url.toLocalFile());
        }
    }

    const QFileInfo info(trimmed);
    if (info.exists()) {
        if (info.isFile()) {
            const QString suffix = info.suffix().toLower();
            return suffix == QLatin1String("html") || suffix == QLatin1String("htm");
        }
        if (info.isDir()) {
            const QDir dir(trimmed);
            if (dir.exists(QStringLiteral("index.html")) || dir.exists(QStringLiteral("index.htm"))) {
                return true;
            }
            return !dir.entryList(QStringList() << QStringLiteral("*.html") << QStringLiteral("*.htm"),
                                  QDir::Files).isEmpty();
        }
    }
    // 路径尚不存在时按扩展名兜底判断
    return trimmed.endsWith(QLatin1String(".html"), Qt::CaseInsensitive)
            || trimmed.endsWith(QLatin1String(".htm"), Qt::CaseInsensitive);
}

/**
 * @brief 设置并播放指定壁纸文件（DBus 接口）
 * @param path 路径
 */
void Wallpaper::setFile(const QString &path) {
    m_userPath = path;
    dApp->m_currentPath = path;
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        QScreen *primary = QGuiApplication::primaryScreen();
        for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
            if (surface->screen() == primary || !dApp->m_isPath2) {
                surface->SetFile(path);
            }
        }
#endif
        Q_EMIT dApp->sigReadPlayerConfig();
        return;
    }
    if (m_iconView) {
        m_iconView->setParent(this);
    }
#ifdef Q_OS_LINUX
    malloc_trim(0);
#endif
    // 轮播进行中时，主界面切换壁纸只更新“关闭轮播后恢复”的壁纸，不打断轮播
    const Slideshow::Settings slide = Slideshow::SlideshowStore::load();
    const bool slideshowActiveNow = m_slideshowActive && slide.enabled
            && !Slideshow::collectFiles(slide.folder).isEmpty();
    if (!slideshowActiveNow)
        applySlideshowOrUserPath(!m_activePath.isEmpty() && m_activePath != path);

    // 发送读取配置文件
    Q_EMIT dApp->sigReadPlayerConfig();

    updateGeometry();
}

/**
 * @brief 设置副屏壁纸文件
 * @param path 路径
 */
void Wallpaper::setFile2(const QString &path) {
    dApp->m_currentPath2 = path;
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        QScreen *primary = QGuiApplication::primaryScreen();
        for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
            if (surface->screen() != primary) {
                surface->SetFile(path);
            }
        }
#endif
        return;
    }
    if (isWebWallpaper(path)) {
        if (qApp->screens().count() > 1 && dApp->m_cuurentMode == IdCopyScreen) {

            QString path = dApp->m_currentPath;
            if (m_webView) {
                if (!m_webView2) {
                    m_webView2 = new webWidget(this);
                    m_webView2->setContextMenuPolicy(Qt::NoContextMenu);
                }

                if (QFileInfo(path).isFile()) {
                    m_webView2->load(QUrl::fromLocalFile(path));
                } else {
                    m_webView2->load(QUrl(path));
                }
                m_webView2->show();
            }
        }
    } else {
        if (m_webView2) {
            m_rightLayout->removeWidget(m_webView2);
            delete m_webView2;
            m_webView2 = nullptr;
        }
        if (qApp->screens().count() > 1 && IdCopyScreen == dApp->m_cuurentMode) {
            if (!m_media2) {
                m_media2 = new MediaPluginWidget(this);
            }
            m_media2->setGeometry(geometry());
            m_media2->setVolume(0);
            m_media2->show();
        }
        if (m_media2) {
            m_media2->setFile(path);
        }
    }
    updateGeometry();
}

/**
 * @brief 设置播放器音量
 * @param volume 音量
 */
void Wallpaper::setVolume(const qint32 volume) {
    m_volume = volume;
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
            surface->SetVolume(volume);
        }
#endif
        return;
    }
    if (m_media) {
        m_media->setVolume(volume);
    }
    if (m_media2) {
        m_media2->setVolume(0);
    }

}

/**
 * @brief 停止播放并清空当前壁纸
 */
void Wallpaper::clear() {
    stop();
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
            surface->hide();
        }
#endif
        return;
    }
    hide();
}

/**
 * @brief 开始播放当前壁纸
 */
void Wallpaper::play() {
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
            surface->Play();
        }
#endif
        dApp->m_currentIsPlay = true;
        return;
    }
    if (m_playbackController) {
        m_playbackController->requestPlay();
        return;
    }
    if (!m_webView && m_media) {
        m_media->show();
        m_media->play();
        dApp->m_currentIsPlay = true;
    }
    if (m_media2) {
        m_media2->show();
        m_media2->play();
    }
}

/**
 * @brief 暂停播放
 */
void Wallpaper::pause() {
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
            surface->Pause();
        }
#endif
        dApp->m_currentIsPlay = false;
        return;
    }
    if (m_playbackController) {
        m_playbackController->requestPause();
        return;
    }
    dApp->m_currentIsPlay = false;
    if (m_media) {
        m_media->pause();
    }
    if (m_media2) {
        m_media2->pause();
    }
}

/**
 * @brief 停止线程或网络请求
 */
void Wallpaper::stop() {
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
            surface->Stop();
        }
#endif
        dApp->m_currentIsPlay = false;
        return;
    }
    if (m_playbackController) {
        m_playbackController->requestStop();
        return;
    }
    if (m_media) {
        m_media->stop();
    }
    if (m_media2) {
        m_media2->stop();
    }
}

/**
 * @brief 刷新壁纸像素缓存
 * @param pix 图片
 */
void Wallpaper::slotrefreshPix(const QPixmap &pix) {
    if (m_label2) {
        m_label2->setPixmap(pix);
    }
}

/**
 * @brief 切换屏幕模式的槽函数
 * @param mode 模式
 */
void Wallpaper::slotsetScreenMode(const QString &mode) {
    if (mode == tr("Copy")) {
        if (dApp->m_cuurentMode != IdCopyScreen) {
            dApp->m_cuurentMode = IdCopyScreen;
            changeScreenMode(dApp->m_cuurentMode);
        }
    } else if (mode == tr("Extend")) {
        if (dApp->m_cuurentMode != IdlayoutScreen) {
            dApp->m_cuurentMode = IdlayoutScreen;
            changeScreenMode(dApp->m_cuurentMode);
        }
    } else if (mode == tr("Manual")) {
        if (dApp->m_cuurentMode != IdManualSet) {
            dApp->m_cuurentMode = IdManualSet;
            changeScreenMode(dApp->m_cuurentMode);
        }
    }


}

#include <QWindow>

#ifdef Q_OS_LINUX
#include <X11/extensions/shape.h>
#include <X11/extensions/Xrender.h>
#endif

#ifdef Q_OS_WINDOWS
#include <Windows.h>
#include <QDesktopWidget>
#include "basetsd.h"
#include "WinUser.h"
WId viewId;

/**
 * @brief Windows 下挂钩截屏 Desktop Duplication 相关处理
 * @param nCode Windows 消息码
 * @param wParam 消息参数（字）
 * @param lParam 消息参数（长字）
 * @return 处理结果
 */
LRESULT CALLBACK HookShoot(_In_ int nCode, _In_ WPARAM wParam,LPARAM lParam){
    if(wParam == WM_MOUSEMOVE || wParam == WM_NCMOUSEMOVE){
         MOUSEHOOKSTRUCT * mshook = (MOUSEHOOKSTRUCT *)lParam;
         PostMessage((HWND)viewId,WM_MOUSEMOVE,0,MAKELPARAM(mshook->pt.x,mshook->pt.y));
    };
    return CallNextHookEx(NULL, nCode, wParam, lParam);
}

HWND _WORKERW = nullptr;

/**
 * @brief Windows 枚举窗口回调：查找 WorkerW 桌面窗口
 * @param tophandle 顶层窗口句柄
 * @param topparamhandle 顶层参数窗口句柄
 * @return 处理结果
 */
inline BOOL CALLBACK EnumWindowsProc(_In_ HWND tophandle, _In_ LPARAM topparamhandle)
{
    HWND defview = FindWindowEx(tophandle, 0, L"SHELLDLL_DefView", nullptr);
    if (defview != nullptr)
    {
        _WORKERW = FindWindowEx(0, tophandle, L"WorkerW", 0);
    }
    return true;
}


/**
 * @brief 确保壁纸窗口句柄在 Windows 桌面上有效
 * @return 处理结果
 */
BOOL sws_WindowHelpers_EnsureWallpaperHWND()
{
    // See: https://github.com/valinet/ExplorerPatcher/issues/525
    HWND progman = GetShellWindow();
    if (progman)
    {
        int res0 = -1 , res1 = -1, res2 = -1, res3 = -1 ;
        // Call CDesktopBrowser::_IsDesktopWallpaperInitialized
        SendMessageTimeoutW(progman, 0x052C, 0xA, 0, SMTO_NORMAL, 1000, (PDWORD_PTR)&res0);
        if (FAILED(res0))
        {
            return FALSE;
        }
        // Prepare to generate wallpaper window
        SendMessageTimeoutW(progman, 0x052C, 0xD, 0, SMTO_NORMAL, 1000, (PDWORD_PTR)&res1);
        SendMessageTimeoutW(progman, 0x052C, 0XD, 1, SMTO_NORMAL, 1000, (PDWORD_PTR)&res2);
        // "Animate desktop", which will make sure the wallpaper window is there
        SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, (PDWORD_PTR)&res3);  // 0 参数是必须的，对于早期系统(win7) 0xD 参数会导致处理失败。
        //printf("[sws] Wallpaper results: %d %d %d\n", res1, res2, res3);
        return !res1 && !res2 && !res3;
    }
    return FALSE;
}

/**
 * @brief 获取 Windows WorkerW 桌面窗口句柄
 * @return 处理结果
 */
HWND GetWorkerDesktop(){
    int result;
    HWND windowHandle = FindWindow(L"Progman", nullptr);
    //使用 0x3e8 命令分割出两个 WorkerW
    SendMessageTimeout(windowHandle, 0x052c, 0 ,0, SMTO_NORMAL, 0x3e8,(PDWORD_PTR)&result);
    //遍历窗体获得窗口句柄
    EnumWindows(EnumWindowsProc,(LPARAM)nullptr);
    // 显示WorkerW
    ShowWindow(_WORKERW,SW_HIDE);
    return windowHandle;

    //背景窗体没有窗体名，但是知道它的类名是workerW，且有父窗体Program Maneger，所以只要
    //遍历所有workW类型的窗体，逐一比较它的父窗体是不是Program Manager就可以找到背景窗体
//    HWND hwnd = FindWindowA("progman", "Program Manager");
//    HWND worker = NULL;
//    do {
//        worker = FindWindowExA(NULL, worker, "workerW", NULL);
//        if (worker != NULL) {
//            char buff[200] = {0};
//            int ret = GetClassNameA(worker, (PCHAR) buff, sizeof(buff) * 2);
//            if (ret == 0) {
//                return NULL;
//            }
//        }
//        if (GetParent(worker) == hwnd) {
//            return worker;//返回结果
//        }
//    } while (worker != NULL);
//    //没有找到
//    //发送消息生成一个WorkerW窗体
//    SendMessage(hwnd,0x052C,0,0);
//    //重复上面步骤
//    do {
//        worker = FindWindowExA(NULL, worker, "workerW", NULL);
//        if (worker != NULL) {
//            char buff[200] = {0};
//            int ret = GetClassNameA(worker, (PCHAR) buff, sizeof(buff) * 2);
//            if (ret == 0) {
//                return NULL;
//            }
//        }
//        if (GetParent(worker) == hwnd) {
//            return worker;//返回结果
//        }
//    } while (worker != NULL);
//    return NULL;

}
#endif

#define ATOM(a) XInternAtom(static_cast<Display *>(dApp->getDisplay()), #a, False)

/**
 * @brief 将本程序窗口注册为桌面层级窗口
 */
void Wallpaper::registerDesktop() {
#ifdef Q_OS_LINUX
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        if (Utils::LayerShell::IsLayerShellAvailable()) {
            QTimer::singleShot(0, this, &Wallpaper::syncWaylandScreens);
        }
#endif
        return;
    }
    // if(dApp->m_screenDesktopWid.size() > 0)
    // {
    //     int i = dApp->m_screenDesktopWid.size();
    //     QWindow::fromWinId(winId())->setParent( QWindow::fromWinId(dApp->m_screenDesktopWid.at(0)));
    // }
    if(QGuiApplication::platformName() == "xcb") {

        Display *display = XOpenDisplay(NULL);
        if (display) {
            Atom net_wm_window_type_desktop = XInternAtom(display, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
            XChangeProperty(display, winId(), XInternAtom(display, "_NET_WM_WINDOW_TYPE", False),
                            XA_ATOM, 32, PropModeReplace, (unsigned char *) &net_wm_window_type_desktop, 1);
            XCloseDisplay(display);
        }


    } else if(QGuiApplication::platformName() == "wayland") {
        // 不是X11环境，不执行相应代码
    }


    QTimer::singleShot(1, this, [ = ] {
        show();
        qDebug()<<this->size();
        lower();
    });
    if (!dApp->m_screenWid.contains(winId())) {
        dApp->m_screenWid.push_back(winId());
        QWindow *window = QWindow::fromWinId(winId());
        if(window)
        {
            window->setOpacity(dApp->m_moreData.m_WallpaperTransparency);
        }
    }
#else

//    HWND desktopHandle = FindWindow(L"Progman", nullptr);
//    HWND workerHandle = FindWindowEx(desktopHandle, nullptr, L"WorkerW", nullptr);
//    SetParent((HWND)winId(), workerHandle);

    bool bb = sws_WindowHelpers_EnsureWallpaperHWND();
    qDebug() << bb;

    QTimer::singleShot(200, this, [=] {
        workerW = GetWorkerDesktop();


        viewId = this->winId();
        // 返回workerW窗口句柄

        //设置窗口样式
        GetWindowLongA((HWND) viewId, GWL_STYLE);
        //设置壁纸窗体的父窗体
        SetParent((HWND) viewId, workerW);
        SetWindowPos((HWND) viewId, HWND_TOP, 0, 0, 0, 0,
                     WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOACTIVATE);
        // 设置全局鼠标事件钩子
        //hook = SetWindowsHookEx(WH_MOUSE_LL,HookShoot,GetModuleHandle(NULL),0);

    });

#endif

//    Atom xa = 1247;
//    if (xa != None) {
//        long prop = 0;

//        XChangeProperty(static_cast<Display *>(dApp->getDisplay()), winId(), xa, XA_CARDINAL, 32,
//                        PropModeAppend, (unsigned char *) &prop, 1);
//    }

//    xa = 355;
//    if (xa != None) {
//        Atom xa_prop = 357;

//        XChangeProperty(static_cast<Display *>(dApp->getDisplay()), winId(), xa, XA_ATOM, 32,
//                        PropModeAppend, (unsigned char *) &xa_prop, 1);
//    }
//    QWindow *window = QWindow::fromWinId(winId());
//    if (window) {
//        window->setOpacity(0.99);
//    }

//    if (1) {
//        xa = ATOM(_WIN_LAYER);
//        if (xa != None) {
//            long prop = 0;

//            XChangeProperty(static_cast<Display *>(dApp->getDisplay()), winId(), xa, XA_CARDINAL, 32,
//                            PropModeAppend, (unsigned char *) &prop, 1);
//        }

//        xa = ATOM(_NET_WM_STATE);
//        if (xa != None) {
//            Atom xa_prop = ATOM(_NET_WM_STATE_BELOW);

//            XChangeProperty(static_cast<Display *>(dApp->getDisplay()), winId(), xa, XA_ATOM, 32,
//                            PropModeAppend, (unsigned char *) &xa_prop, 1);
//        }
//    }

//    //事件穿透
//    Region region;

//    region = XCreateRegion();
//    if (region) {
//        XShapeCombineRegion(static_cast<Display *>(dApp->getDisplay()), winId(), ShapeInput, 0, 0, region, ShapeSet);
//        XDestroyRegion(region);
//    }

}

/**
 * @brief 处理应用级事件（屏幕锁定、电源状态等）
 * @param event 事件
 * @return 操作成功返回 true，否则返回 false
 */
bool Wallpaper::event(QEvent *event) {
    if (event->type() == QEvent::Close) {
        qDebug() << "qApp->quit();";
        m_quitApp = true;
    }
    if (m_quitApp) {
        return QWidget::event(event);
    } else if (event->type() == QEvent::Hide) {

        this->setVisible(true);
        this->activateWindow();
        this->raise();

        slotActiveWallpaper(dApp->m_moreData.isTop);
    }

    if (event->type() == QEvent::ActivationChange) {
        slotActiveWallpaper(dApp->m_moreData.isTop);
        QTimer::singleShot(1500, this, [=] {
            slotActiveWallpaper(dApp->m_moreData.isTop);
        });
    }


    return QWidget::event(event);
}

/**
 * @brief 窗口显示事件：同步界面状态
 * @param event 事件
 */
void Wallpaper::showEvent(QShowEvent *event)
{
#if QT_VERSION_MAJOR == 6
    if (!dApp->m_screenWid.contains(winId())) {
        dApp->m_screenWid.push_back(winId());
        registerDesktop();
    }
#endif
    return QWidget::showEvent(event);
}

/**
 * @brief 系统锁定/解锁状态变化处理
 * @param 字符串参数
 * @param key2value 键值映射
 * @param 字符串列表参数
 */
void Wallpaper::onSysLockState(QString, QVariantMap key2value, QStringList) {
    // 阶段一：自身不再直接暂停/恢复，统一上报给 PresenceService 由播放策略决策；
    // 避免旧逻辑无视"手动暂停优先"在解锁后强行恢复播放。
    if (!key2value.contains(QStringLiteral("Locked")))
        return;
    const bool locked = key2value.value(QStringLiteral("Locked")).toBool();
    if (dApp && dApp->presenceService())
        dApp->presenceService()->reportLockedFromDesktop(locked);
}

/**
 * @brief 设置 mpv 播放器属性的槽函数
 * @param key 键名
 * @param value 值
 */
void Wallpaper::slotSetMpvValue(const QString &key, const QString &value) {
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
            surface->SetPlayerValue(key, value);
        }
#endif
        return;
    }
    if (m_media) {
        if (key == "video-aspect") {
            m_media->setAspect(value.toDouble());
        } else {
            m_media->setProperty(key, value);
        }
    }
    if (m_media2) {
        if (key == "video-aspect") {
            m_media2->setAspect(value.toDouble());
        } else {
            m_media2->setProperty(key, value);
        }
    }
}

/**
 * @brief 设置壁纸透明度的槽函数
 * @param value 值
 */
void Wallpaper::slotSetTransparency(const int value) {
    return;
//    QWindow *win = QWindow::fromWinId(winId());
//    double dvalue = (double) value;
//    double dvalueOpacity = value / 100.0;
//    win->setOpacity(dvalueOpacity);
}

/**
 * @brief 更新壁纸窗口的位置与尺寸
 */
void Wallpaper::updateGeometry() {
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        syncWaylandScreens();
#endif
        return;
    }
    QTimer::singleShot(0, this, [=] {
        dApp->m_currentScreenNum = QGuiApplication::screens().size();

        QRect rec;
        QSize size1(0, 0);
        // 获取主屏幕
        QScreen *primaryScreen = QGuiApplication::primaryScreen();
        rec = primaryScreen->geometry();
        QRect rec2 = primaryScreen->geometry();
        QRect deskRect = primaryScreen->availableGeometry();
        rec = rec2;
        // 应需考虑到不规则显示器布局
        QRect totalGeometry;
        bool first = true;
        for (const QScreen *screen: QGuiApplication::screens()) {
            QRect geom = screen->geometry();
            if (first) {
                totalGeometry = geom;
                first = false;
            } else {
                totalGeometry = totalGeometry.united(geom);
            }
        }


        if (dApp->m_cuurentMode == IdCopyScreen) {
            // 复制
            this->setGeometry(QRect(0, 0, totalGeometry.width(), totalGeometry.height()));
#if QT_VERSION < QT_VERSION_CHECK(5, 10, 0)
            this->hide();
            this->show();
            this->raise();
#endif
            QScreen *priScreen = nullptr;
            qDebug() << this->size();

            QList < QScreen * > screens = QApplication::screens();

            if (screens.size() >= 2) {
                QScreen *leftScreen = nullptr;
                QScreen *rightScreen = nullptr;

                for (QScreen *screen: screens) {
                    QRect geometry = screen->geometry();
                    int xPos = geometry.x();

                    if (leftScreen == nullptr || xPos < leftScreen->geometry().x()) {
                        leftScreen = screen;
                    }

                    if (rightScreen == nullptr || xPos > rightScreen->geometry().x()) {
                        rightScreen = screen;
                    }
                }
                priScreen = leftScreen;
                qDebug() << "left :" << priScreen->name();
            } else if (screens.size() >= 1) {
                priScreen = screens.at(0);
                qDebug() << "left :" << priScreen->name();
            }
            int i = 1;
            int iX = 0;


            for (auto screen: qApp->screens()) {
                dApp->m_currentScreenNum = QGuiApplication::screens().size();
                qDebug() << "screen->name() " << screen->name();

                // std::cout << "screen111 name: " << screen->name().toStdString()
                //           << ", x: " << screen->geometry().x()
                //           << ", y: " << screen->geometry().y()
                //           << ", width: " << screen->geometry().width()
                //           << ", height: " << screen->geometry().height()
                //           << ", priScreen: " << priScreen->name().toStdString()
                //           << std::endl;

                if (screen->name() == priScreen->name() && m_usingImageMedia && m_imageWidget) {
                    m_imageWidget->setGeometry(screen->geometry());
                    m_imageWidget->setMinimumWidth(screen->geometry().width());
                    m_imageWidget->setFixedSize(screen->size().width(), screen->size().height() + screen->geometry().y());
                    iX = screen->geometry().width();
                    i++;
                    break;
                }
                if (screen->name() == priScreen->name() && m_media) {
                    m_media->setGeometry(screen->geometry());
                    m_media->setMinimumWidth(screen->geometry().width());
                    m_media->setFixedSize(screen->size().width(), screen->size().height() + screen->geometry().y());
                    iX = screen->geometry().width();
                    qDebug() << "Main : " << screen->geometry();
                    i++;
                    break;
                }
                if (screen->name() == priScreen->name() && m_webView) {
                    m_webView->setGeometry(screen->geometry());
                    m_webView->setMinimumWidth(screen->geometry().width());
                    m_webView->setFixedSize(screen->size().width(), screen->size().height() + screen->geometry().y());
                    iX = screen->geometry().width();
                    i++;
                    continue;
                }
            }

            for (auto screen: qApp->screens()) {
                dApp->m_currentScreenNum = QGuiApplication::screens().size();

                // std::cout << "screen222 name: " << screen->name().toStdString()
                //           << ", x: " << screen->geometry().x()
                //           << ", y: " << screen->geometry().y()
                //           << ", width: " << screen->geometry().width()
                //           << ", height: " << screen->geometry().height()
                //           << ", priScreen: " << priScreen->name().toStdString()
                //           << std::endl;


                if (m_media2 && screen->name() != priScreen->name()) {
                    m_media2->setGeometry(screen->geometry());
                    i++;
                    break;
                }
                if (m_webView2 && screen->name() != priScreen->name()) {
                    m_webView2->setGeometry(screen->geometry());
                    i++;
                    break;
                }
            }


        } else if (dApp->m_cuurentMode == IdlayoutScreen) {
            // 扩展 (此时应该只有主屏扩展到其他副屏)
            this->setGeometry(QRect(0, 0, totalGeometry.width(), totalGeometry.height()));

            if (m_media) {
                m_media->setGeometry(totalGeometry);
                m_media->setFixedSize(totalGeometry.size());
            }
            if (m_webView) {
                m_webView->setGeometry(totalGeometry);
                m_webView->setFixedSize(totalGeometry.size());
            }
            if (m_imageWidget) {
                m_imageWidget->setGeometry(totalGeometry);
                m_imageWidget->setFixedSize(totalGeometry.size());
            }

            if (m_media2) {
                m_rightLayout->removeWidget(m_media2);
                m_media2->deleteLater();
                m_media2 = nullptr;
            }
            if (m_webView2) {
                m_rightLayout->removeWidget(m_webView2);
                m_webView2->deleteLater();
                m_webView2 = nullptr;
            }
        } else if (dApp->m_cuurentMode == IdManualSet) {
            // 手动
            rec = dApp->m_manual;
            size1.setWidth(dApp->m_manual.width());
            size1.setHeight(dApp->m_manual.height());
            this->setGeometry(rec);
            if (m_media) {
                m_media->setGeometry(rec);
                m_media->setFixedSize(size1);
            }
            if (m_media2) {
                m_rightLayout->removeWidget(m_media2);
                m_media2->deleteLater();
                m_media2 = nullptr;
            }
            if (m_webView) {
                m_webView->setGeometry(rec);
                m_webView->setFixedSize(size1);
            }
            if (m_imageWidget) {
                m_imageWidget->setGeometry(rec);
                m_imageWidget->setFixedSize(size1);
            }
            if (m_webView2) {
                m_rightLayout->removeWidget(m_webView2);
                m_webView2->deleteLater();
                m_webView2 = nullptr;
            }
        }
        setIconVisble(dApp->m_moreData.isShowDesktopIcon);
        if (m_iconView && m_iconView->isVisible()) {
            if (m_usingImageMedia && m_imageWidget) {
                m_iconView->setGeometry(deskRect);
                m_iconView->setFixedSize(deskRect.width(), deskRect.height());
                m_iconView->setParent(m_imageWidget);
            } else if (m_media) {
                m_iconView->setGeometry(deskRect);
                m_iconView->setFixedSize(deskRect.width(), deskRect.height());
                m_iconView->setParent(m_media);
            } else if (m_webView) {
                m_iconView->setGeometry(deskRect);
                m_iconView->setFixedSize(deskRect.width(), deskRect.height());
                m_iconView->setParent(m_webView);
            }
            m_iconView->show();
            m_iconView->move(deskRect.x(), deskRect.y());
        }
    });
}

/**
 * @brief 处理壁纸区域鼠标事件
 */
void Wallpaper::slotMouseEvent() {
    if (m_webView) {
        QPoint pos = QCursor::pos();
        if (m_currentPos != pos) {
            m_currentPos = pos;

            for (QObject *obj: m_webView->children()) {
                QWidget * wgt = qobject_cast<QWidget *>(obj);
                if (wgt) {
                    LeftMouseMove(wgt, pos);
                }
            }
//            if (m_webView2) {
//                for (QObject *obj : m_webView2->children()) {
//                    QWidget *wgt = qobject_cast<QWidget *>(obj);
//                    if (wgt) {
//                        LeftMouseClick(wgt, pos);
//                    }
//                }
//            }
        }

    }
}

/**
 * @brief 处理壁纸区域鼠标点击
 * @param index 索引
 */
void Wallpaper::slotMouseClick(const int &index) {
    if (m_webView) {
        QPoint pos = QCursor::pos();
//        if (m_currentPos != pos) {
        m_currentPos = pos;
//        QRect rec2 = qApp->desktop()->screenGeometry();
//        if (pos.x() > rec2.width()) {
//            pos = QPoint(pos.x() - rec2.width(), pos.y());
//        }
        for (QObject *obj: m_webView->children()) {
            QWidget * wgt = qobject_cast<QWidget *>(obj);
            if (wgt) {
                if (index == 0) {
                    LeftMousePress(wgt, pos);
                } else if (index == 1) {
                    LeftMouseRelease(wgt, pos);
                }

            }
        }
//            if (m_webView2) {
//                for (QObject *obj : m_webView2->children()) {
//                    QWidget *wgt = qobject_cast<QWidget *>(obj);
//                    if (wgt) {
//                        LeftMouseClick(wgt, pos);
//                    }
//                }
//            }
    }

}

/**
 * @brief 激活壁纸窗口（置顶显示）
 * @param bRet 是否启用
 */
void Wallpaper::slotActiveWallpaper(bool bRet) {
    if (isLayerShellController()) {
        Q_UNUSED(bRet);
        // Layer-shell owns the stacking order. Background surfaces must not
        // be raised/lowered as ordinary windows.
        return;
    }
    // 根据是否显示桌面图标决定窗口层级
    // false=显示桌面图标时窗口在最上方, true=不显示桌面图标时窗口在最下方

    // 动态设置窗口类型：GNOME中窗口类型决定层级
    updateWindowTypeForLayering();

    if (!bRet) {
        for (auto wid: dApp->m_screenWid) {
            if (wid == this->winId()) {
                this->raise();
                this->lower();
                QThread::msleep(100);
            } else {
                QWindow *window = QWindow::fromWinId(wid);
                if (window) {
                    window->raise();
                }
            }
        }
        for (auto wid: dApp->m_screenDesktopWid) {
            if (wid == this->winId()) {
                this->lower();
            } else {
                QWindow *window = QWindow::fromWinId(wid);
                if (window) {
                    QThread::msleep(10);
                    window->raise();
                }
            }
        }
    } else {
        for (auto wid: dApp->m_screenWid) {
            if (wid == this->winId()) {
                this->raise();
            } else {
                QWindow *window = QWindow::fromWinId(wid);
                if (window) {
                    window->lower();
                }
            }
        }
        for (auto wid: dApp->m_screenDesktopWid) {
            if (wid == this->winId()) {
                this->raise();
            } else {
                QWindow *window = QWindow::fromWinId(wid);
                if (window) {
                    window->lower();
                }
            }
        }
    }

    setTimeVisible(m_TimeVisible);
    setCpuVisible(m_CpuVisible);
    setMemoryVisible(m_MemoryVisible);
    setNetworkVisible(m_NetworkVisible);
    setAudioVisible(m_AudioVisible);
}

// 根据桌面图标显示状态动态设置窗口类型
void Wallpaper::updateWindowTypeForLayering() {
#ifdef Q_OS_LINUX
    if(QGuiApplication::platformName() != "xcb") {
        return; // 非 X11 环境不处理
    }

    Display *display = XOpenDisplay(NULL);
    if (!display) {
        return;
    }

    // 获取窗口类型 atom
    Atom net_wm_window_type = XInternAtom(display, "_NET_WM_WINDOW_TYPE", False);

    if (dApp->m_moreData.isShowDesktopIcon) {
        // 显示桌面图标：使用 NORMAL 窗口类型，在同层级最上方
        Atom net_wm_window_type_normal = XInternAtom(display, "_NET_WM_WINDOW_TYPE_NORMAL", False);
        XChangeProperty(display, winId(), net_wm_window_type,
                        XA_ATOM, 32, PropModeReplace,
                        (unsigned char *) &net_wm_window_type_normal, 1);

        // 移除 BELOW 状态（如果有）
        Atom net_wm_state = XInternAtom(display, "_NET_WM_STATE", False);
        Atom net_wm_state_above = XInternAtom(display, "_NET_WM_STATE_ABOVE", False);

        // 添加 ABOVE 状态确保在最上方
        XChangeProperty(display, winId(), net_wm_state,
                        XA_ATOM, 32, PropModeReplace,
                        (unsigned char *) &net_wm_state_above, 1);
    } else {
        // 不显示桌面图标：使用 DESKTOP 窗口类型，在同层级最下方
        Atom net_wm_window_type_desktop = XInternAtom(display, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
        XChangeProperty(display, winId(), net_wm_window_type,
                        XA_ATOM, 32, PropModeReplace,
                        (unsigned char *) &net_wm_window_type_desktop, 1);

        // 添加 BELOW 状态确保在最下方
        Atom net_wm_state = XInternAtom(display, "_NET_WM_STATE", False);
        Atom net_wm_state_below = XInternAtom(display, "_NET_WM_STATE_BELOW", False);
        XChangeProperty(display, winId(), net_wm_state,
                        XA_ATOM, 32, PropModeReplace,
                        (unsigned char *) &net_wm_state_below, 1);
    }

    XCloseDisplay(display);

    // 稍作延迟后重新应用 raise/lower 以确保层级生效
    QTimer::singleShot(50, this, [this]() {
        if (dApp->m_moreData.isShowDesktopIcon) {
            this->raise();
        } else {
            this->lower();
        }
    });
#endif
}

/**
 * @brief 壁纸文件变化后的处理
 * @param bRet 是否启用
 */
void Wallpaper::slotWallpaperEventChanged(bool bRet) {
    if (isLayerShellController()) {
#ifdef HAVE_LAYER_SHELL_QT
        for (WaylandWallpaperSurface *surface : m_waylandSurfaces) {
            surface->SetEventPenetration(bRet);
        }
#endif
        return;
    }
#ifdef Q_OS_LINUX
    Display * display = XOpenDisplay(NULL);
    Atom xa = 1247;
    if (xa != None) {
        long prop = 0;

        XChangeProperty(display, winId(), xa, XA_CARDINAL, 32,
                        PropModeAppend, (unsigned char *) &prop, 1);
    }

    xa = 355;
    if (xa != None) {
        Atom xa_prop = 357;

        XChangeProperty(display, winId(), xa, XA_ATOM, 32,
                        PropModeAppend, (unsigned char *) &xa_prop, 1);
    }
    QWindow *window = QWindow::fromWinId(winId());
    if (window) {
        window->setOpacity(0.99);
    }

    if (1) {
        xa = ATOM(_WIN_LAYER);
        if (xa != None) {
            long prop = 0;

            XChangeProperty(display, winId(), xa, XA_CARDINAL, 32,
                            PropModeAppend, (unsigned char *) &prop, 1);
        }

        xa = ATOM(_NET_WM_STATE);
        if (xa != None) {
            Atom xa_prop = ATOM(_NET_WM_STATE_BELOW);

            XChangeProperty(display, winId(), xa, XA_ATOM, 32,
                            PropModeAppend, (unsigned char *) &xa_prop, 1);
        }
    }

    //是否事件穿透
    Region region;

    region = XCreateRegion();
    if (region && bRet) {
        XShapeCombineRegion(display, winId(), ShapeInput, 0, 0, region, ShapeSet);
    }
    else
    {
        XShapeCombineMask(display, winId(), ShapeInput, 0, 0, None, ShapeSet);
    }
    dApp->changeMeOpacity(dApp->m_moreData.m_WallpaperTransparency);

    XCloseDisplay(display);
#else
    Q_UNUSED(bRet);
#endif
}

/**
 * @brief 显示/隐藏桌面时间组件
 * @param bVisible 是否可见
 */
void Wallpaper::setTimeVisible(bool bVisible) {
    m_TimeVisible = bVisible;
    if (m_TimeVisible) {
        if (!m_timedisplayWidget) {
            m_timedisplayWidget = new TimeDisplayWidget(this);
        }
        m_timedisplayWidget->show();
    } else {
        if (m_timedisplayWidget) {
            delete m_timedisplayWidget;
            m_timedisplayWidget = nullptr;
        }
    }
}
/**
 * @brief 显示/隐藏桌面 CPU 组件
 * @param bVisible 是否可见
 */
void Wallpaper::setCpuVisible(bool bVisible) {
    m_CpuVisible = bVisible;
    SystemMonitor::getInstance()->m_readCpu = bVisible;
    if (m_CpuVisible) {
        if (!m_cpudisplayWidget) {

            m_cpudisplayWidget = new CpuMonitorWidget(this);

        }
        m_cpudisplayWidget->show();
    } else {
        if (m_cpudisplayWidget) {
            delete m_cpudisplayWidget;
            m_cpudisplayWidget = nullptr;
        }
    }
}

/**
 * @brief 显示/隐藏桌面内存组件
 * @param bVisible 是否可见
 */
void Wallpaper::setMemoryVisible(bool bVisible) {
    m_MemoryVisible = bVisible;
    SystemMonitor::getInstance()->m_readMemory = bVisible;
    if (m_MemoryVisible) {
        if (!m_memorydisplayWidget) {
            m_memorydisplayWidget = new MemoryMonitorWidget(this);
        }
        m_memorydisplayWidget->show();
    } else {
        if (m_memorydisplayWidget) {
            delete m_memorydisplayWidget;
            m_memorydisplayWidget = nullptr;
        }
    }
}
void Wallpaper::setAudioVisible(bool bVisible) {
    m_AudioVisible = bVisible;
    if (m_AudioVisible) {
        if (!m_audioVisualizerWidget) {
            m_audioVisualizerWidget = new AudioVisualizerWidget(this);
        }
        m_audioVisualizerWidget->show();
    } else {
        if (m_audioVisualizerWidget) {
            delete m_audioVisualizerWidget;
            m_audioVisualizerWidget = nullptr;
        }
    }
}

/**
 * @brief 显示/隐藏桌面网速组件
 * @param bVisible 是否可见
 */
void Wallpaper::setNetworkVisible(bool bVisible) {
    m_NetworkVisible = bVisible;
    SystemMonitor::getInstance()->m_readNetwork = bVisible;
    if (m_NetworkVisible) {
        if (!m_networkMonitorWidget) {
            m_networkMonitorWidget = new NetworkMonitorWidget(this);
        }
        m_networkMonitorWidget->show();
    } else {
        if (m_networkMonitorWidget) {
            delete m_networkMonitorWidget;
            m_networkMonitorWidget = nullptr;
        }
    }
}

void Wallpaper::LeftMouseMove(QWidget * eventsReciverWidget, QPoint
clickPos)
{
QMouseEvent *press = new QMouseEvent(QEvent::MouseMove,
                                     clickPos,
                                     Qt::LeftButton,
                                     Qt::MouseButton::NoButton,
                                     Qt::NoModifier);
QCoreApplication::postEvent(eventsReciverWidget, press
);
}

void Wallpaper::LeftMouseRelease(QWidget * eventsReciverWidget, QPoint
clickPos)
{
QMouseEvent *release = new QMouseEvent(QEvent::MouseButtonRelease,
                                       clickPos,
                                       Qt::LeftButton,
                                       Qt::MouseButton::LeftButton,
                                       Qt::NoModifier);
QCoreApplication::postEvent(eventsReciverWidget, release
);
}


void Wallpaper::LeftMousePress(QWidget * eventsReciverWidget, QPoint
clickPos)
{
QMouseEvent *press = new QMouseEvent(QEvent::MouseButtonPress,
                                     clickPos,
                                     Qt::LeftButton,
                                     Qt::MouseButton::LeftButton,
                                     Qt::NoModifier);
QCoreApplication::postEvent(eventsReciverWidget, press
);

}

/**
 * @brief 显示/隐藏桌面图标
 * @param visble 是否可见
 */
void Wallpaper::setIconVisble(bool visble) {
    if (m_iconView) {
        m_iconView->setVisible(visble);
    }
}

// ---------------------------------------------------------------------------
// 阶段一：播放策略控制器接线、静态首帧兜底与控件淡入
// ---------------------------------------------------------------------------
void Wallpaper::setupPlaybackController()
{
    if (m_playbackController)
        return;
    m_renderer = new WallpaperRenderer(this);
    m_playbackController = new PlaybackController(m_renderer, this);
    m_playbackController->setSettings(PlaybackSettingsStore::load());

    if (dApp) {
        PresenceService *presence = dApp->presenceService();
        if (presence) {
            connect(presence, &PresenceService::fullscreenChanged,
                    m_playbackController, &PlaybackController::setFullscreen);
            connect(presence, &PresenceService::lockChanged,
                    m_playbackController, &PlaybackController::setLocked);
            connect(presence, &PresenceService::sleepChanged,
                    m_playbackController, &PlaybackController::setSleeping);
            connect(presence, &PresenceService::batteryChanged,
                    m_playbackController, &PlaybackController::setBattery);
            // 同步启动时已探测到的状态
            m_playbackController->setBattery(presence->onBattery(),
                                             presence->batteryDetected(),
                                             presence->batteryPercent());
            m_playbackController->setLocked(presence->locked());
            m_playbackController->setFullscreen(presence->fullscreenActive(),
                                                presence->fullscreenAppName());
            m_playbackController->setSleeping(presence->sleeping());
        }
        connect(dApp, &Application::playbackSettingsChanged, this, [this]() {
            if (m_playbackController)
                m_playbackController->setSettings(PlaybackSettingsStore::load());
        });
    }

    connect(m_playbackController, &PlaybackController::resumeFadeInRequested,
            this, &Wallpaper::fadeInMonitorWidgets);

    // 唤醒恢复/解码重试时通过轮询播放位置判断是否已出帧（mpv time-pos > 0）
    m_frameWatcher = new QTimer(this);
    m_frameWatcher->setInterval(150);
    connect(m_frameWatcher, &QTimer::timeout, this, [this]() {
        if (!m_playbackController)
            return;
        if (m_usingImageMedia && m_imageWidget) {
            if (m_imageWidget->hasContent())
                m_playbackController->onFrameRendered();
            return;
        }
        if (!m_media)
            return;
        if (m_media->positionSeconds() > 0.05)
            m_playbackController->onFrameRendered();
    });
    m_frameWatcher->start();
}

void Wallpaper::fadeInMonitorWidgets()
{
    const QList<QWidget *> widgets = {
        static_cast<QWidget *>(m_timedisplayWidget),
        static_cast<QWidget *>(m_cpudisplayWidget),
        static_cast<QWidget *>(m_memorydisplayWidget),
        static_cast<QWidget *>(m_networkMonitorWidget)
    };
    for (QWidget *w : widgets) {
        if (!w || !w->isVisible() || w->graphicsEffect())
            continue;
        QGraphicsOpacityEffect *effect = new QGraphicsOpacityEffect(w);
        effect->setOpacity(0.0);
        w->setGraphicsEffect(effect);
        QPropertyAnimation *anim = new QPropertyAnimation(effect, "opacity", w);
        anim->setDuration(200);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(anim, &QPropertyAnimation::finished, w, [w, anim]() {
            w->setGraphicsEffect(nullptr);
            anim->deleteLater();
        });
        anim->start();
    }
}

void Wallpaper::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateStaticFallbackGeometry();
    if (m_imageWidget)
        m_imageWidget->setGeometry(rect());
    if (m_transitionOverlay && m_transitionOverlay->isRunning())
        m_transitionOverlay->setGeometry(rect());
}

void Wallpaper::updateStaticFallbackGeometry()
{
    if (m_staticLabel && m_staticLabel->isVisible())
        m_staticLabel->setGeometry(rect());
}

// ---------------------------------------------------------------------------
// 阶段二：图片/动图路由、轮播与切换转场
// ---------------------------------------------------------------------------
void Wallpaper::applyStoredRenderSettings()
{
    const RenderEffects effects = RenderEffectsStore::loadEffects();
    const FillMode mode = RenderEffectsStore::loadFillMode();
    if (m_imageWidget) {
        m_imageWidget->setFillMode(mode);
        m_imageWidget->setRenderEffects(effects);
    }
    if (m_media) {
        m_media->setFillMode(mode);
        m_media->setRenderEffects(effects);
    }
    if (m_media2) {
        m_media2->setFillMode(mode);
        m_media2->setRenderEffects(effects);
    }
}

void Wallpaper::stopSlideshowTimer()
{
    if (m_slideshowTimer)
        m_slideshowTimer->stop();
}

void Wallpaper::onSlideshowTick()
{
    if (!m_slideshowActive || m_slideshowController.isEmpty())
        return;
    const QString next = m_slideshowController.advance();
    if (next.isEmpty())
        return;
    displayPath(next, true, true);
}

void Wallpaper::applySlideshowOrUserPath(bool animate)
{
    const Slideshow::Settings settings = Slideshow::SlideshowStore::load();
    QStringList files;
    if (settings.enabled)
        files = Slideshow::collectFiles(settings.folder);

    if (settings.enabled && !files.isEmpty()) {
        m_slideshowActive = true;
        m_slideshowController.setFiles(files);
        m_slideshowController.setOrder(settings.order);
        const QString first = m_slideshowController.start();
        if (m_slideshowTimer)
            m_slideshowTimer->start(qMax(1, settings.intervalSec) * 1000);
        if (!first.isEmpty()) {
            const bool doAnimate = animate && !m_activePath.isEmpty() && first != m_activePath;
            displayPath(first, doAnimate, true);
        }
        return;
    }

    m_slideshowActive = false;
    stopSlideshowTimer();
    if (m_userPath.isEmpty())
        return;
    const bool doAnimate = animate && !m_activePath.isEmpty() && m_userPath != m_activePath;
    displayPath(m_userPath, doAnimate, false);
}

void Wallpaper::displayPath(const QString &path, bool animate, bool fromSlideshow)
{
    const TransitionSettings transition = TransitionStore::load();
    if (animate && transition.type != TransitionType::Disabled && transition.durationMs > 0
            && isVisible() && !size().isEmpty()) {
        if (!m_transitionOverlay)
            m_transitionOverlay = new TransitionOverlay(this);
        if (m_transitionOverlay->isRunning())
            m_transitionOverlay->cancel();
        const QPixmap oldFrame = grab();
        m_transitionOverlay->setGeometry(rect());
        m_transitionOverlay->start(transition, oldFrame, [this, path, fromSlideshow]() {
            performDisplayPath(path, fromSlideshow);
            if (m_transitionOverlay)
                m_transitionOverlay->raise();
        });
        return;
    }
    if (m_transitionOverlay && m_transitionOverlay->isRunning())
        m_transitionOverlay->cancel();
    performDisplayPath(path, fromSlideshow);
}

void Wallpaper::performDisplayPath(const QString &path, bool fromSlideshow)
{
    Q_UNUSED(fromSlideshow);
    m_activePath = path;

    if (isWebWallpaper(path)) {
        m_usingImageMedia = false;
        if (m_imageWidget) {
            m_imageWidget->stop();
            m_imageWidget->hide();
        }
        if (m_media) {
            m_leftLayout->removeWidget(m_media);
            m_media->pause();
            delete m_media;
            m_media = nullptr;
        }
        if (!m_webView) {
            m_webView = new webWidget(this);
            m_webView->setContextMenuPolicy(Qt::NoContextMenu);
        }
        if (QFileInfo(path).isFile())
            m_webView->load(QUrl::fromLocalFile(path));
        else
            m_webView->load(QUrl(path));
        m_webView->show();
        if (m_playbackController)
            m_playbackController->requestStop();
        if (m_media2)
            m_media2->pause();
        dApp->m_currentIsPlay = false;
        return;
    }

    if (m_webView) {
        m_leftLayout->removeWidget(m_webView);
        delete m_webView;
        m_webView = nullptr;
    }

    const WallpaperMediaKind kind = WallpaperTypes::classifyPath(path);
    if (WallpaperTypes::isQtImageKind(kind)) {
        if (!m_imageWidget) {
            m_imageWidget = new ImageWallpaperWidget(this);
            m_imageWidget->setGeometry(rect());
        }
        if (m_media) {
            m_media->stop();
            m_media->hide();
        }
        if (m_media2)
            m_media2->hide();
        m_usingImageMedia = true;
        m_imageWidget->setGeometry(rect());
        m_imageWidget->setFillMode(RenderEffectsStore::loadFillMode());
        m_imageWidget->setRenderEffects(RenderEffectsStore::loadEffects());
        m_imageWidget->show();
        const bool ok = m_imageWidget->setFile(path);
        if (ok) {
            if (m_iconView)
                m_iconView->raise();
            rendererClearStaticFallback();
            if (m_playbackController)
                m_playbackController->setFilePath(path);
            return;
        }
        // Qt 解码失败：退回 mpv 再尝试一次（如部分不常见的图片/动图格式）
        m_imageWidget->hide();
        m_usingImageMedia = false;
    } else {
        if (m_imageWidget) {
            m_imageWidget->stop();
            m_imageWidget->hide();
        }
        m_usingImageMedia = false;
    }

    // 视频 / APNG：现有 mpv 路径
    if (!m_media) {
        m_media = new MediaPluginWidget(this);
        connect(m_media, &MediaPluginWidget::decodeFailed, this, [this]() {
            if (m_playbackController)
                m_playbackController->onDecodeError();
        });
        m_media->setGeometry(rect());
        m_media->show();
    }
    m_media->show();
    m_media->setFillMode(RenderEffectsStore::loadFillMode());
    m_media->setRenderEffects(RenderEffectsStore::loadEffects());
    m_media->setFile(path);
    m_media->pause();
    rendererClearStaticFallback();
    if (m_playbackController)
        m_playbackController->setFilePath(path);
    if (m_iconView)
        m_iconView->raise();
}

QString Wallpaper::playbackState() const
{
    if (m_playbackController)
        return m_playbackController->stateKey();
    return QStringLiteral("unknown");
}

QString Wallpaper::pauseReason() const
{
    if (m_playbackController)
        return pauseReasonKey(m_playbackController->pauseReason());
    return QStringLiteral("none");
}

void Wallpaper::rendererPlay()
{
    if (m_webView)
        return;
    if (m_usingImageMedia && m_imageWidget) {
        m_imageWidget->show();
        m_imageWidget->play();
        if (m_media2) {
            m_media2->show();
            m_media2->play();
        }
        dApp->m_currentIsPlay = true;
        return;
    }
    if (m_media) {
        m_media->show();
        m_media->play();
    }
    if (m_media2) {
        m_media2->show();
        m_media2->play();
    }
    dApp->m_currentIsPlay = true;
}

void Wallpaper::rendererPause()
{
    dApp->m_currentIsPlay = false;
    if (m_usingImageMedia && m_imageWidget)
        m_imageWidget->pause();
    if (m_media)
        m_media->pause();
    if (m_media2)
        m_media2->pause();
}

void Wallpaper::rendererStop()
{
    dApp->m_currentIsPlay = false;
    if (m_usingImageMedia && m_imageWidget)
        m_imageWidget->stop();
    if (m_media)
        m_media->stop();
    if (m_media2)
        m_media2->stop();
}

bool Wallpaper::rendererSetFpsLimit(int fps)
{
    if (m_usingImageMedia)
        return true; // 图片/动图无帧率滤镜，不算不支持
    if (!m_media)
        return true; // 尚未加载视频时不报"不支持"
    const bool ok = m_media->setFpsLimit(fps);
    if (m_media2)
        m_media2->setFpsLimit(fps);
    return ok;
}

double Wallpaper::rendererPosition() const
{
    if (m_usingImageMedia)
        return -1.0;
    if (m_media)
        return m_media->positionSeconds();
    return -1.0;
}

bool Wallpaper::rendererReload(bool disableHardwareDecoding)
{
    if (m_usingImageMedia && m_imageWidget && !m_activePath.isEmpty()) {
        const bool ok = m_imageWidget->setFile(m_activePath);
        if (ok)
            m_imageWidget->play();
        return ok;
    }
    if (!m_media)
        return false;
    const bool ok = m_media->reload(disableHardwareDecoding);
    if (m_media2)
        m_media2->reload(disableHardwareDecoding);
    return ok;
}

bool Wallpaper::rendererSeek(double seconds)
{
    if (m_usingImageMedia)
        return false;
    if (!m_media)
        return false;
    return m_media->seek(seconds);
}

void Wallpaper::rendererShowStaticFallback(const QString &path)
{
    if (!m_staticLabel) {
        m_staticLabel = new QLabel(this);
        m_staticLabel->setAlignment(Qt::AlignCenter);
        m_staticLabel->setStyleSheet(QStringLiteral("background-color:#0b1220;"));
        m_staticLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_staticLabel->setScaledContents(true);
    }
    QPixmap pix;
    if (qobject_cast<Application *>(QCoreApplication::instance()))
        pix = dApp->getThumbnail(path);
    if (pix.isNull()) {
        // 品牌占位：深色渐变 + 文件名 + 说明
        const QSize target = size().isEmpty() ? QSize(1920, 1080) : size();
        pix = QPixmap(target);
        pix.fill(QColor(11, 18, 32));
        QPainter painter(&pix);
        painter.setRenderHint(QPainter::Antialiasing);
        QLinearGradient gradient(0, 0, target.width(), target.height());
        gradient.setColorAt(0.0, QColor(11, 18, 32));
        gradient.setColorAt(0.55, QColor(18, 30, 52));
        gradient.setColorAt(1.0, QColor(28, 44, 74));
        painter.fillRect(pix.rect(), gradient);

        const int titleSize = qMax(16, target.width() / 42);
        QFont titleFont = painter.font();
        titleFont.setPixelSize(titleSize);
        titleFont.setBold(true);
        painter.setFont(titleFont);
        painter.setPen(QColor(243, 247, 253));
        const QString fileName = QFileInfo(path).fileName();
        const QRect titleRect(0, target.height() / 2 - titleSize * 2, target.width(), titleSize * 2);
        painter.drawText(titleRect, Qt::AlignCenter,
                         fileName.isEmpty() ? tr("静态壁纸") : fileName);

        QFont hintFont = painter.font();
        hintFont.setPixelSize(qMax(12, titleSize / 2));
        hintFont.setBold(false);
        painter.setFont(hintFont);
        painter.setPen(QColor(160, 178, 204));
        const QRect hintRect(0, target.height() / 2 + titleSize / 2, target.width(), titleSize * 2);
        painter.drawText(hintRect, Qt::AlignCenter, tr("无法播放，已切换为静态显示"));
    }
    m_staticLabel->setPixmap(pix);
    m_staticLabel->setGeometry(rect());
    m_staticLabel->show();
    m_staticLabel->raise();
}

void Wallpaper::rendererClearStaticFallback()
{
    if (m_staticLabel)
        m_staticLabel->hide();
}
