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
#ifndef SETTINGWINDOW_H
#define SETTINGWINDOW_H

#include <QWidget>
#include <QHash>
#include <QList>
#include <QPointer>
#include "application.h"
#include <QFileDialog>
#include <QWindow>
#include <QTimer>

#include <qnamespace.h>
#include "wallpaper.h"
#include "dbuswallpaperservice.h"

#ifdef Q_OS_LINUX
#include <xcb/xcb_ewmh.h>
#endif



class QSystemTrayIcon;
class QMenu;
class QStackedWidget;
class QScrollArea;
class QPushButton;
class OtherSetDialog;
class HelpDialog;
class historyWidget;
class QThread;
class MoreSetting;
class wallpaperEnginePlugin;
class LocalWidget;
class DownloadWidget;
class OnlineClient;

namespace Ui {
class settingWindow;
}

class settingWindow : public QWidget
{
    Q_OBJECT

public:
    /** @brief 右侧显示区页面：主页与各侧栏入口 */
    enum class Page {
        Home = 0,
        Local,
        History,
        Online,
        Download,
        OtherTools,
        Plugin,
        MoreSettings,
        Help
    };

    explicit settingWindow(QWidget *parent = nullptr, QWidget *mainWindow = nullptr);
    ~settingWindow();

    /**
     * @brief 切换右侧显示区页面（不再弹出独立窗口）
     * @param page 目标页面；对非主页重复调用当前页会返回主页
     */
    void showPage(Page page);

    void readSettings();

    void executeSettings();

    QString getCurrentPath();

    int getCurrentNumber();

    int isAutoStart();

    void setScreenMode(const QString &arg);

    void showMe();

#ifdef Q_OS_LINUX

    QVector<WId> currentWorkWindow();
    //获取当前工作的窗口wid
    QVector<uint> getCurrentWorkspaceWindows();
    static xcb_atom_t internAtom(xcb_connection_t *connection, const char *name, bool only_if_exists = true);
    QVector<xcb_window_t> getWindows() const;
    qint32 getWorkspaceForWindow(quint32 WId,xcb_connection_t *connection);

    //通过wid获取窗口尺寸
    QRect geometry(WId id) const;
    //通过wid获取桌面状态
    Qt::WindowState getWindowState(WId id) ;
    //初始化atom
    void initAtom();
    //获得窗口属性,桌面，普通窗口等
    uint32_t searchWindowType(int wid);
#endif

    void initWallpaperWidget();
protected:
    bool eventFilter(QObject *obj, QEvent *event);

    void changeEvent(QEvent *event);

    void showEvent(QShowEvent *event);

private Q_SLOTS:

    void slotMoreSettingSave();

    void saveSettings();

    void on_pathBtn_clicked();

    void on_setBtn_clicked();

    void on_cancelBtn_clicked();

    void on_pauseBtn_clicked();

    void on_stopBtn_clicked();

    void on_Slider_valueChanged(int value);

    void on_startBtn_clicked();

    void on_startScreen_clicked();

    void on_autoStart_clicked();

    void on_noAutoStart_clicked();

    void on_autoStartBox_stateChanged(int arg1);

    void pathChanged(const QString &path);
    void pathChanged2(const QString &path);

    void on_comboBox_activated(const QString &arg1);

    void on_setManual_clicked();

    void quitApp();

    void on_mainWeb_clicked();

    void on_history_clicked();

    void slotWallPaper(const QString &path);
    void slotWallPaper2(const QString &path);

    void on_videoBLCombox_activated(const QString &arg1);

    void on_videoBZDY_clicked();

    void on_pathEdit_textChanged(const QString &arg1);

    void on_checkBox_stateChanged(int arg1);


    void on_moreSettingBtn_clicked();

    void on_pluginBtn_clicked();
    void on_tansparency_slider_valueChanged(int value);

    void slotShowDesktopIcon(bool isIcon);

    void slotTimerSaveSettings();

    void on_localBtn_clicked();

    void on_liveBtn_clicked();

    void on_checkBox2Inde_stateChanged(int arg1);

    void on_pathBtn2_clicked();

    void on_pathEdit2_textChanged(const QString &arg1);

    void on_setBtn2_clicked();


    void on_downBtn_clicked();

    void on_otherToolsBtn_clicked();

    void on_closeBtn_clicked();

    void on_helpBtn_clicked();

public Q_SLOTS:
    void activeWindow();
private:
    Ui::settingWindow *ui;
    QSystemTrayIcon *m_trayIcon{nullptr};
    QMenu *m_traymenu{nullptr};
    QWidget *m_parentMainWindow{nullptr};
    int index = 1;

    int m_crrenNumber{0};
    int m_isAutoStart{0};
    QString m_currentMode;
    int m_voiceVolume{0};

    historyWidget *m_history{nullptr};
    LocalWidget *m_local{nullptr};

    wallpaperEnginePlugin *m_wallpaperEnginePlugin{nullptr};

    QString m_videoASpectStr{"默认"};
    double m_videoAspect{1.33};

    QThread *m_x11thread{nullptr};
    QFuture<void> m_future;
    bool m_stopx11Thread{false};

    QMenu *m_aboutMenu{nullptr};
    MoreSetting *m_moreSetting{nullptr};

    QVector<WId> m_windowList;
#ifdef Q_OS_LINUX
    xcb_ewmh_connection_t m_ewmh_connection;
#endif
    QMutex m_mutex;

    Wallpaper *m_wallpaper{nullptr};
    QTimer *m_timerSave{nullptr};

    void updateSourceInfo();

    // ---- 右侧显示区页面栈 ----
    void setupPageContainer();                                   // 构建返回栏 + 页面栈
    QWidget *ensurePage(Page page);                              // 懒加载页面并加入栈
    QWidget *wrapPage(QWidget *content, const QSize &naturalSize); // 页面外包裹滚动容器
    QPushButton *navButtonForPage(Page page) const;              // 页面 -> 侧栏按钮
    void applyPageWindowSize(bool expandToPage = false);          // 按当前页面适配主窗口尺寸（仅放大，不固定）

    // ---- 开机自启动条目管理（XDG autostart）----
    QString autoStartEntryPath() const;      // ~/.config/autostart/ 下的副本
    QString installedDesktopPath() const;    // 系统安装的源 desktop 文件
    bool autoStartEntryEnabled() const;      // 条目存在且未被禁用标记关闭
    void syncAutoStartEntry();               // 启动时自愈：刷新与安装版本不一致的过期副本
    bool writeAutoStartEntry(QString *error = nullptr); // 以安装版本覆写副本（可选返回错误信息）
    DownloadWidget * m_downloadWidget{nullptr};
    OnlineClient * m_onlineWidget{nullptr};
    OtherSetDialog *m_otherSet{nullptr};
    HelpDialog *m_helpDialog{nullptr};

    QStackedWidget *m_pageStack{nullptr};
    QWidget *m_homePage{nullptr};
    QWidget *m_backBar{nullptr};
    QPushButton *m_backBtn{nullptr};
    QList<QPushButton *> m_navButtons;
    QHash<int, QWidget *> m_pageWraps;
    QHash<int, QWidget *> m_pageContents;
    QPointer<QWidget> m_inPageLayer;
};




#endif // SETTINGWINDOW_H
