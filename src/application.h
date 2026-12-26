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
#ifndef APPLICATION_H
#define APPLICATION_H

#include <QApplication>
#include <QCoreApplication>
#include <QString>
#include <QObject>
#include <QThread>

#include <QRect>
#include <QScreen>
#include <QWindow>
#include <QMutex>
#include <QVector>
#include <QDir>

#include "data.h"
#include "runtime/presencestatus.h"

const QString PIC_DIR_PATH =   QDir::homePath() +
                               "/.config/fantascene-dynamic-wallpaper/.thumbnail";

/* Translation file path */
#define TRANSALTION_PATH "/usr/share/fantascene-dynamic-wallpaper/translations"

#define dApp (static_cast<Application*>(QCoreApplication::instance()))

#define APP_VERSION "2.1.7"

#define TITLEBAR_HEIGHT 36
#define MAINWINDOWWIDTH 1060
#define MAINWINDOWHEIGHT 720
#define LOCALWINDOWWIDTH 900
#define LOCALWINDOWHEIGHT 600
#define HISTORYWINDOWWIDTH 1180
#define HISTORYWINDOWHEIGHT 620
#define ENGINEWINDOWWIDTH 680
#define ENGINEWINDOWHEIGHT 380
#define DOWNLOADWINDOWWIDTH 760
#define DOWNLOADWINDOWHEIGHT 540
#define OTHERSETWINDOWWIDTH 1040
#define OTHERSETWINDOWHEIGHT 650

class xcb_connection_t;
class PresenceService;

class Application : public QApplication
{
    Q_OBJECT
public:
    Application(int &argc, char **argv);
    ~Application();

    const QString thumbnailCachePath();
    const QPixmap getThumbnail(const QString &path);
    const QPixmap reloadThumbnail(const QString &path);
    const QPixmap setNewThumbnail(const QString &path,const QString &thumbnailPath);
    QString getThumbnailPath(const QString &path);
    const QPixmap getThumbnailText(const QString &path);

    void setDesktopTransparent();

    bool setThumbnail(const QString &path);

    void setPlayListTimer(int s);
    void setisPlayList(bool bRet);

    //特殊桌面的处理
    void setSpecialDesktop();

    bool addLocalPaths(QStringList strList);
    bool removeLocalPaths(QStringList strList);
    bool clearLocalPaths();
    bool addPlayListaths(QStringList strList);
    bool removePlayListPaths(QStringList strList);
    bool clearPlayListPaths();

    //检查配置,寻求最大帮助
    void CheckSystem();

    //改变原始的透明度
    void changePidOpacity(const double &opacity );

    //改变自身进程的透明度
    void changeMeOpacity(const double &opacity );

    QSet<QString> convertQStringListToSet(const QStringList &list);

#ifndef Q_OS_WIN
    xcb_connection_t *getXcb_connection_t();
    void  *getDisplay();
#endif
    //set app color
    void setAppColor(const QString & strColor);



    /**
     * @brief 解析可用的翻译目录
     * @details 优先使用应用目录下的 translations，但仅当其中确实存在对应语言的 .qm 文件时才采用，
     *          避免空的或不完整的 translations 目录屏蔽系统安装目录中的翻译文件。
     * @param code 语言代码，例如 zh_CN、en；为空时只要存在任意 .qm 即可
     * @return 翻译目录的绝对路径
     */
    static QString resolveTranslationPath(const QString &code = QString());

    void load_translation_sys_files(const QString path);

    void load_translation_files(const QString path,const QString code);

    PresenceService *presenceService() const { return m_presence; }

    /** 汇总桌面事实快照（全屏 / 锁屏 / 电池）供设置页状态胶囊展示；无服务时返回默认值。 */
    PresenceStatus presenceStatus() const;

Q_SIGNALS:
    void setPlayPath(const QString &PATH);
    void setPlayPath2(const QString &PATH);
    void setMpvPlay();
    void setMpvpause();
    void setMpvstop();
    void setMpvVolume(const qint32 volume);
    void setMpvValue(const QString &key, const QString &value);

    void setScreen(const int &index);
    void pathChanged(const QString &);
    void pathChanged2(const QString &);
    void refreshPix(const QPixmap &);
    void setScreenMode(const QString &);
    void sigupdateGeometry();
    void quitApp();

    void setWallPaper(const QString &path);
    void setWallPaper2(const QString &path);
    void saveSetting();

    void addPaperView(const QString &path);//加入全部播放列表

    void addplaylist(const QString &path);//加入自定义播放列表

    void removePaperView(const QString &path);

    void sigscreenshot();

    void moreSettingSave();

    void sigActiveWindow();

    void sigDesktopActive();

    void sigSetTransparency(const int value);

    void sigReadPlayerConfig();

    void sigWallpaperAction();

    void sigWallpaperTopChanged(bool);

    void sigWallpaperEventChanged(bool);

    void sigSetDownloadIng(bool bRet);

    void sigDownloadError();

    // 设置时间控件字体的接口
    void setTimeFontFamily(const QString &fontFamily);
    // 设置时间控件字体大小的接口
    void setTimeFontPointSize(int size);
    // 设置时间控件字体颜色的接口
    void setTimeFontColor(const QColor &color);
    // 设置时间控件位置
    void setTimeMove(int,int);
    // 设置时间控件格式
    void setTimeFormat(const QString &format);
    // 设置时间控件显示
    void setTimeVisible(bool bVisble);
    // 设置时间控件透明度
    void setTimeTransparent(int value);
    // 时间控件卡片背景独立开关与背景色
    void setTimeCardEnabled(bool enabled);
    void setTimeBackgroundColor(const QColor &color);
    // 设置视频播放插件
    void sigSetMeidaType(VideoWidgetType type);

    // 设置Cpu控件显示
    void setCpuVisible(bool bVisble);
    // 设置控件位置
    void setCpuMove(int,int);
    // 设置控件大小
    void setCpuSize(int,int);
    // 设置控件颜色的接口
    void setCpuColor(const QColor &color);
    void setCpuFontColor(const QColor &color);
    void setCpuBackgroundColor(const QColor &color);
    // 设置控件透明度
    void setCpuTransparent(int value);
    // CPU 控件卡片背景独立开关
    void setCpuCardEnabled(bool enabled);

    // 设置内存控件显示
    void setMemoryVisible(bool bVisble);
    // 设置控件位置
    void setMemoryMove(int,int);
    // 设置控件大小
    void setMemorySize(int,int);
    // 设置控件字体颜色的接口
    void setMemoryColor(const QColor &color);
    void setMemoryFontColor(const QColor &color);
    void setMemoryBackgroundColor(const QColor &color);
    // 设置控件透明度
    void setMemoryTransparent(int value);
    // 内存控件卡片背景独立开关
    void setMemoryCardEnabled(bool enabled);

    //设置网速控件显示
    void setNetworkVisible(bool bVisble);
    // 设置控件位置
    void setNetworkMove(int,int);
    // 设置控件大小
    void setNetworkSize(int,int);
    // 设置上行字体
    void setNetworkUpFontColor(const QColor &color);
    // 设置下行字体
    void setNetworkDownFontColor(const QColor &color);
    // 设置控件透明度
    void setNetworkTransparent(int value);
    // 网速控件卡片背景独立开关与背景色
    void setNetworkCardEnabled(bool enabled);
    void setNetworkBackgroundColor(const QColor &color);

    // 音频可视化控件
    void setAudioVisible(bool bVisible);
    void setAudioStyle(int style);
    void setAudioPalette(int palette);
    void setAudioCustomColors(const QColor &colorA, const QColor &colorB);
    void setAudioColumns(int columns);
    void setAudioSensitivity(double percent);
    void setAudioSmooth(int level);
    void setAudioOpacity(int percent);
    void setAudioSize(int width, int height);
    // 音频控件卡片背景独立开关与背景色
    void setAudioCardEnabled(bool enabled);
    void setAudioBackgroundColor(const QColor &color);
    // 采集状态提示（空串表示正常，隐藏提示）
    void audioStatusChanged(const QString &message);
    // 设置页打开时请求音频控件重新广播当前采集状态提示（避免先前已进入 Unavailable 时漏提示）
    void requestAudioStatus();
    // 播放策略/省电/锁屏设置已更新，通知控制器热加载
    void playbackSettingsChanged();
    // 桌面事实（全屏 / 锁屏 / 休眠 / 电池）发生变化，供设置页刷新状态胶囊
    void presenceChanged();
    // 控件锚点布局已更新，桌面控件按新布局重新定位
    void layoutChanged();
    // 画面效果/填充模式已更新，壁纸实时重应用
    void renderEffectsChanged();
    // 图片轮播或切换过渡设置已更新，壁纸重新加载轮播
    void slideshowChanged();

public:

    QRect m_manual{0, 0, 1, 1};
    ScreenMode m_cuurentMode{IdCopyScreen};
    int m_currentScreenNum{0};

    QStringList m_allPath;
    QStringList m_playlistPath;
    QMutex mutex;

    QVector <unsigned long> m_screenWid;
    QVector <unsigned long> m_screenDesktopWid;
    bool m_isNoMpvPause{true};
    bool m_isPlayList{false};
    int m_PlaylistTimer{600}; //s
    QTimer *m_pplaylistTimer{nullptr};

    MoreSetData m_moreData;
//    int m_isAutoMode{0};
    QString m_currentPath; //主屏壁纸
    bool m_isPath2{false};  //是否副屏显示其他壁纸
    QString m_currentPath2; //副屏壁纸

    bool m_currentIsPlay{false};


    QString m_wallpaperEnginePath;

    QString m_currentDesktopName;

    QList<QWindow> m_DesktopWindow;

    bool m_isLingMo =false;//是否是LingMo
    bool m_isUKUI =false;//是否是ukui
    QString m_UKUICurrentWallpaper;
    bool m_isDDE23 =false;//是否是dde23
    bool m_isGXDE = false;//是否是GXDE
    QThread * m_startDesktop = nullptr;

    int m_onlineCount{0};//当前搜索的总个数

    QTranslator *m_translator{nullptr};

    PresenceService *m_presence{nullptr};
};

#endif // APPLICATION_H
