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
#include "settingwindow.h"

#include "ui_settingwindow.h"
#include "setdesktop.h"
#include <QSystemTrayIcon>
#include <QMenu>
#include <QMainWindow>
#include <QProcess>
#include <QThread>
#include <QSettings>
#include <QCoreApplication>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QDesktopServices>
#include <QStringList>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QScrollArea>
#include <QPushButton>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLayout>
#include <QLayoutItem>
#include <QPointer>
#include <QScreen>

#include <QDropEvent>
#include <QMimeData>
#include <QDebug>
#include <QScreen>
#include "inimanager.h"

#include <QMutexLocker>
#include <QPair>

#include "listview/historywidget.h"
#include "listview/localwidget.h"
#include "listview/wallpaperengineplugin.h"
#include "help/helpdialog.h"
#include "download/downloadwidget.h"
#include "db/dbmanager.h"
#include "othertools/othersetdialog.h"
#include "listview/onlineclient.h"
#include "moresetting.h"
#include "utils/inpageui.h"

#ifdef Q_OS_LINUX
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <xcb/shape.h>
#include <xcb/xcb.h>
#include <xcb/xproto.h>

/**
 * @brief 调用 gsettings 设置 MATE 桌面壁纸路径（参数列表方式，避免 shell 拼接）
 * @param value 壁纸路径
 */
static void setMateBackgroundPicture(const QString &value)
{
    QProcess process;
    process.start(QStringLiteral("gsettings"),
                  QStringList() << QStringLiteral("set")
                                << QStringLiteral("org.mate.background")
                                << QStringLiteral("picture-filename")
                                << value);
    if (!process.waitForStarted(2000)) {
        qWarning() << "Failed to start gsettings:" << process.errorString();
        return;
    }
    if (!process.waitForFinished(3000)) {
        process.kill();
        process.waitForFinished(1000);
        qWarning() << "gsettings set timed out";
    }
}

/**
 * @brief 去掉 gsettings get 输出外层引号
 * @param value 原始输出
 * @return 去除引号后的值
 */
static QString stripOuterQuotes(QString value)
{
    value = value.trimmed();
    if (value.size() >= 2 &&
            ((value.startsWith(QLatin1Char('\'')) && value.endsWith(QLatin1Char('\''))) ||
             (value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"'))))) {
        value = value.mid(1, value.size() - 2);
    }
    return value;
}
#endif


settingWindow::settingWindow(QWidget *parent, QWidget *mainWindow) :
    QWidget(parent),
    m_parentMainWindow(mainWindow),
    ui(new Ui::settingWindow)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    setWindowTitle(tr("星火壁纸"));

    // 多屏模式下拉框使用固定的 itemData 做逻辑判断，不依赖翻译后的界面文本
    ui->comboBox->setItemData(0, QStringLiteral("Copy"));
    ui->comboBox->setItemData(1, QStringLiteral("Extend"));
    ui->comboBox->setItemData(2, QStringLiteral("Manual"));

    // 自动暂停轮询：在 GUI 线程定时检查前台窗口状态（保留原有 2000ms 间隔）
    m_autoCheckTimer = new QTimer(this);
    m_autoCheckTimer->setInterval(2000);
    connect(m_autoCheckTimer, &QTimer::timeout, this, &settingWindow::checkAutoPlayState);

    // ---- QSS v2：变体属性 / 图标 ----
    m_navButtons = { ui->localBtn, ui->history, ui->downBtn, ui->liveBtn,
                     ui->otherToolsBtn, ui->pluginBtn, ui->moreSettingBtn, ui->helpBtn };
    const QStringList navIcons = { ":/icons/nav-local.svg", ":/icons/nav-history.svg", ":/icons/nav-hub.svg",
                                   ":/icons/nav-download.svg", ":/icons/nav-tools.svg", ":/icons/nav-plugin.svg",
                                   ":/icons/nav-settings.svg", ":/icons/nav-help.svg" };
    for (int i = 0; i < m_navButtons.size(); ++i) {
        m_navButtons[i]->setProperty("variant", "navItem");
        m_navButtons[i]->setIcon(QIcon(navIcons.at(i)));
        m_navButtons[i]->setIconSize(QSize(18, 18));
        m_navButtons[i]->setCheckable(true);
        m_navButtons[i]->setCursor(Qt::PointingHandCursor);
    }
    ui->setBtn->setProperty("variant", "primary");
    ui->setBtn->setIcon(QIcon(":/icons/check-white.svg"));
    ui->startBtn->setProperty("variant", "primary");
    ui->startBtn->setIcon(QIcon(":/icons/play-white.svg"));
    ui->pauseBtn->setIcon(QIcon(":/icons/pause.svg"));
    ui->pathBtn->setIcon(QIcon(":/icons/folder.svg"));
    ui->pathBtn2->setIcon(QIcon(":/icons/folder.svg"));
    ui->setBtn2->setIcon(QIcon(":/icons/check.svg"));
    ui->setManual->setIcon(QIcon(":/icons/check.svg"));
    ui->cancelBtn->setIcon(QIcon(":/icons/hide.svg"));
    ui->closeBtn->setProperty("variant", "ghostDanger");
    ui->closeBtn->setIcon(QIcon(":/icons/close-red.svg"));
    for (QPushButton *b : { ui->pathBtn, ui->pathBtn2, ui->setBtn, ui->setBtn2, ui->startBtn, ui->pauseBtn,
                            ui->setManual, ui->cancelBtn, ui->closeBtn, ui->videoBZDY }) {
        b->setIconSize(QSize(15, 15));
    }
    for (QPushButton *b : m_navButtons + QList<QPushButton *>{ ui->setBtn, ui->setBtn2, ui->startBtn, ui->pauseBtn,
                                                             ui->cancelBtn, ui->closeBtn, ui->pathBtn, ui->pathBtn2,
                                                             ui->videoBZDY, ui->setManual }) {
        b->style()->unpolish(b);
        b->style()->polish(b);
    }

    // 右侧显示区改为页内页面栈：侧栏点击不再打开独立窗口
    setupPageContainer();
    // 主窗口允许自由缩放：最小尺寸按主页布局的最小需求计算，避免卡片被压扁裁切
    if (m_parentMainWindow && m_homePage && m_homePage->layout()) {
        const QSize homeMin = m_homePage->layout()->minimumSize();
        const int sideW = ui->sideNav->maximumWidth();
        const QMargins cm = ui->contentLayout->contentsMargins();
        const QSize minSize(sideW + cm.left() + cm.right() + homeMin.width(),
                            TITLEBAR_HEIGHT + cm.top() + cm.bottom() + homeMin.height());
        m_parentMainWindow->setMinimumSize(minSize.expandedTo(QSize(880, 640)));
    }
    InPageUi::attach(ui->contentArea);
    m_inPageLayer = InPageUi::layerWidget();
    if (m_inPageLayer) {
        m_inPageLayer->installEventFilter(this);
    }

    //读配置之前需要判断是否有可以支持的原生桌面
    dApp->CheckSystem();
    // 自启动副本自愈：升级后安装版 desktop 可能已变化，先刷新过期副本
    syncAutoStartEntry();
    readSettings();
    // readSettings 中会加载翻译，返回栏文字需在翻译就绪后同步一次
    if (m_backBtn) {
        m_backBtn->setText(tr("返回"));
    }

    // 透明度滑杆按设计稿显示在「播放与显示」卡片
    /*qApp->*/installEventFilter(this);
    ui->pathEdit->installEventFilter(this);
    ui->pathEdit->setAcceptDrops(true);
    setAcceptDrops(true);

    bool isPath2 = dApp->m_isPath2 && QGuiApplication::screens().size() > 1;
    ui->pathBtn2->setVisible(isPath2);
    ui->pathEdit2->setVisible(isPath2);
    ui->pixThumbnail2->setVisible(isPath2);
    ui->setBtn2->setVisible(isPath2);
    ui->rowSource2->setVisible(isPath2);
    ui->dividerSource->setVisible(isPath2);
    ui->checkBox2Inde->setVisible(QGuiApplication::screens().size() > 1);


    m_traymenu = new QMenu();
    m_traymenu->setWindowFlags(m_traymenu->windowFlags() | Qt::FramelessWindowHint);
    m_traymenu->setAttribute(Qt::WA_TranslucentBackground);

    QAction *exitAction = new QAction(m_traymenu);
    exitAction->setText(tr("Exit"));
    connect(exitAction, &QAction::triggered, this, &settingWindow::quitApp);
    connect(dApp, &Application::quitApp, this, &settingWindow::quitApp, Qt::DirectConnection);
    connect(dApp, &Application::sigWallpaperAction, this,[=]
    {
        showMe();
    });

    QAction *setMpvPlayAction = new QAction(m_traymenu);
    setMpvPlayAction->setText(tr("Play"));
    connect(setMpvPlayAction, &QAction::triggered, this, [ = ] {
        Q_EMIT dApp->setMpvPlay();
        dApp->m_isNoMpvPause = true;
    });

    QAction *setScreenshotAction = new QAction(m_traymenu);
    setScreenshotAction->setText(tr("Screenshot"));
    connect(setScreenshotAction, &QAction::triggered, this, [ = ] {
        Q_EMIT dApp->sigscreenshot();
    });
    QAction *setMpvpauseAction = new QAction(m_traymenu);
    setMpvpauseAction->setText(tr("Pause"));
    connect(setMpvpauseAction, &QAction::triggered, this, [ = ] {
        Q_EMIT dApp->setMpvpause();
        dApp->m_isNoMpvPause = false;
    });

    QAction *setHistoryAction = new QAction(m_traymenu);
    setHistoryAction->setText(tr("Wallpaper History"));
    connect(setHistoryAction, &QAction::triggered, this, &settingWindow::on_history_clicked);

    QAction *setMainViewAction = new QAction(m_traymenu);
    setMainViewAction->setText(tr("Main View"));
    connect(setMainViewAction, &QAction::triggered, this, [ = ] {
        showPage(Page::Home);
    });

    QAction *setHubAction = new QAction(m_traymenu);
    setHubAction->setText(tr("Spark Hub"));
    connect(setHubAction, &QAction::triggered, this, [=]
    {
        on_downBtn_clicked();
    });


    QAction *maingithub;
    QLocale locale = QLocale::system();
    QString language = locale.name();
    if (language == "zh_CN" || language == "zh_TW" || language == "zh_HK") {
        // 当前语言环境是中文
        maingithub = new QAction(m_traymenu);
        maingithub->setText(tr("Help"));
        connect(maingithub, &QAction::triggered, this, [ = ] {
            showPage(Page::Help);
        });
    } else {
        // 当前语言环境不是中文
        maingithub = new QAction(m_traymenu);
        maingithub->setText(tr("Help"));
        connect(maingithub, &QAction::triggered, this, [ = ] {
            QDesktopServices::openUrl(QUrl(QLatin1String("https://www.fantacy.online/en/")));
        });
    }


    m_traymenu->addAction(setMainViewAction);
    m_traymenu->addAction(setHistoryAction);
    m_traymenu->addAction(setHubAction);
    m_traymenu->addAction(setMpvPlayAction);
    m_traymenu->addAction(setMpvpauseAction);
    m_traymenu->addAction(setScreenshotAction);
    m_traymenu->addAction(maingithub);
    m_traymenu->addAction(exitAction);

    m_trayIcon = new QSystemTrayIcon(this);
    m_trayIcon->setContextMenu(m_traymenu);
    m_trayIcon->setToolTip(tr("Double click to open the configuration interface"));
    m_trayIcon->setIcon(QIcon(":/install/wallpaper.png"));
    m_trayIcon->show();

    //void activated(QSystemTrayIcon::ActivationReason reason);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, [ = ](QSystemTrayIcon::ActivationReason reason) {
        if (QSystemTrayIcon::Trigger == reason) {
            this->show();
            showMe();
        }
    });

    connect(dApp, &Application::pathChanged, this, &settingWindow::pathChanged);
    connect(dApp, &Application::pathChanged2, this, &settingWindow::pathChanged2);
    connect(dApp, &Application::setWallPaper, this, &settingWindow::slotWallPaper);
    connect(dApp, &Application::setWallPaper2, this, &settingWindow::slotWallPaper2);

    connect(dApp, &Application::saveSetting, this, &settingWindow::saveSettings);

    connect(dApp, &Application::moreSettingSave, this, &settingWindow::slotMoreSettingSave);

    connect(dApp, &Application::sigActiveWindow, this, &settingWindow::activeWindow);
    connect(dApp, &Application::sigDesktopActive, this, [ = ] {
        this->show();
        showMe();
    });

    connect(dApp, &Application::sigReadPlayerConfig, this, [ = ] {
        if (m_voiceVolume >= 0 && m_voiceVolume < 100)
        {
            ui->Slider->setValue(m_voiceVolume);
            on_Slider_valueChanged(m_voiceVolume);
        }
    }, Qt::DirectConnection);

    if (m_parentMainWindow) {
        m_aboutMenu = new QMenu();

        QAction *aboutMe = new QAction(m_aboutMenu);
        aboutMe->setText(tr("Latest version"));
        connect(aboutMe, &QAction::triggered, this, [ = ] {
            QDesktopServices::openUrl(QUrl(QLatin1String("https://github.com/dependon/fantascene-dynamic-wallpaper/releases")));
        });

        m_aboutMenu->addAction(aboutMe);

    }
#ifdef Q_OS_LINUX
    initAtom();
#endif
    initWallpaperWidget();
    executeSettings();

    //新增设置版本
    ui->label_version->setText(APP_VERSION);
    updateSourceInfo();
}

/**
 * @brief 刷新壁纸来源信息显示
 */
void settingWindow::updateSourceInfo()
{
    const QPair<QLabel *, QLabel *> items[2] = {
        { ui->label_sourceName1, ui->label_sourceMeta1 },
        { ui->label_sourceName2, ui->label_sourceMeta2 }
    };
    const QString paths[2] = { ui->pathEdit->text().trimmed(), ui->pathEdit2->text().trimmed() };
    for (int i = 0; i < 2; ++i) {
        if (paths[i].isEmpty()) {
            items[i].first->setText(tr("未选择壁纸"));
            items[i].second->clear();
            continue;
        }
        QFileInfo fi(paths[i]);
        QString name = fi.completeBaseName();
        items[i].first->setText(name.isEmpty() ? paths[i] : name);
        if (fi.exists() && fi.isFile()) {
            const double mb = fi.size() / 1048576.0;
            items[i].second->setText(mb >= 1024.0 ? QString("%1 GB").arg(mb / 1024.0, 0, 'f', 2)
                                                  : QString("%1 MB").arg(mb, 0, 'f', 1));
        } else if (paths[i].startsWith("http")) {
            items[i].second->setText("URL");
        } else {
            items[i].second->clear();
        }
    }
}
/**
 * @brief 响应主壁纸路径编辑框变化
 * @param path 路径
 */
void settingWindow::pathChanged(const QString &path)
{
    dApp->m_currentPath = path;
    if (!dApp->m_currentPath.isEmpty()) {
        ui->pathEdit->setText(dApp->m_currentPath);
        QPixmap pix = dApp->getThumbnail(dApp->m_currentPath);
        if (!pix.isNull()) {
            ui->pixThumbnail->setPixmap(pix);
        }
    }
    updateSourceInfo();
}

/**
 * @brief 响应副屏壁纸路径编辑框变化
 * @param path 路径
 */
void settingWindow::pathChanged2(const QString &path)
{
    dApp->m_currentPath2 = path;
    if (!dApp->m_currentPath2.isEmpty()) {
        ui->pathEdit2->setText(dApp->m_currentPath2);
        QPixmap pix = dApp->getThumbnail(dApp->m_currentPath2);
        if (!pix.isNull()) {
            ui->pixThumbnail2->setPixmap(pix);
        }
    }
    updateSourceInfo();
}

settingWindow::~settingWindow()
{
    if (m_history) {
        m_history->deleteLater();
        m_history = nullptr;
    }
    delete ui;
}

/**
 * @brief 读取桌面图标视图设置
 */
void settingWindow::readSettings()
{
    dApp->m_currentPath = IniManager::instance()->value("WallPaper/CurrentPath").toString();
    dApp->m_isPath2 = IniManager::instance()->value("WallPaper/IsPath2").toBool();
    dApp->m_currentPath2 = IniManager::instance()->value("WallPaper/CurrentPath2").toString();
    m_crrenNumber = IniManager::instance()->value("WallPaper/ScrrenNumber").toInt(); //1-2
    m_isAutoStart = IniManager::instance()->value("WallPaper/isAutoStart").toInt();
    int widthPY = IniManager::instance()->value("WallPaper/widthPY").toInt();
    int heightPY = IniManager::instance()->value("WallPaper/heightPY").toInt();
    int width = IniManager::instance()->value("WallPaper/width").toInt();
    int height = IniManager::instance()->value("WallPaper/height").toInt();
    m_currentMode = IniManager::instance()->value("WallPaper/Mode").toString();
    m_voiceVolume = IniManager::instance()->value("WallPaper/voiceVolume").toInt();
    m_videoAspect = IniManager::instance()->value("WallPaper/videoAspect").toDouble();
    m_videoASpectStr = IniManager::instance()->value("WallPaper/videoAspectStr").toString();

    dApp->m_moreData.isAuto = IniManager::instance()->value("WallPaper/videoAutoMode").toInt();
    dApp->m_moreData.fps = IniManager::instance()->value("WallPaper/fps").toInt();
    dApp->m_moreData.hwdec = IniManager::instance()->value("WallPaper/hwdec").toString().trimmed();
    if (dApp->m_moreData.hwdec.isEmpty() || dApp->m_moreData.hwdec == "gpu" ||
            dApp->m_moreData.hwdec == "gpu-next") {
        dApp->m_moreData.hwdec = "auto-safe";
    }
    dApp->m_moreData.vo = IniManager::instance()->value("WallPaper/vo").toString();
    dApp->m_wallpaperEnginePath = IniManager::instance()->value("WallPaper/wallpaperEnginePath").toString();
    if(IniManager::instance()->contains("WallPaper/isPlayList")){
        dApp->m_isPlayList = IniManager::instance()->value("WallPaper/isPlayList").toBool();
    }
    dApp->m_PlaylistTimer = IniManager::instance()->value("WallPaper/playlistTimer").toInt();
    if(IniManager::instance()->contains("WallPaper/desktopShow")){
        dApp->m_moreData.isShowDesktopIcon = IniManager::instance()->value("WallPaper/desktopShow").toBool();
    }
    if(IniManager::instance()->contains("WallPaper/topDefault")){
        dApp->m_moreData.isTop = IniManager::instance()->value("WallPaper/topDefault").toBool();
    }
    if(IniManager::instance()->contains("Wallpaper/EventPenetration"))
    {
        dApp->m_moreData.isEventPenetration = IniManager::instance()->value("Wallpaper/EventPenetration").toBool();
    }
    if(IniManager::instance()->contains("Wallpaper/DesktopFontColor"))
    {
        dApp->m_moreData.fontColor =IniManager::instance()->value("Wallpaper/DesktopFontColor").toString();
        dApp->setAppColor(dApp->m_moreData.fontColor);
    }

    if(IniManager::instance()->contains("Wallpaper/Language"))
    {
        dApp->m_moreData.language =IniManager::instance()->value("Wallpaper/Language").toString();
        dApp->load_translation_files(Application::resolveTranslationPath(dApp->m_moreData.language), dApp->m_moreData.language);
    }
    dApp->m_moreData.theme = IniManager::instance()->value("WallPaper/theme").toString();
    dApp->m_moreData.defaultPath1 = IniManager::instance()->value("WallPaper/defaultPath1").toString();
    dApp->m_moreData.defaultPath2 = IniManager::instance()->value("WallPaper/defaultPath2").toString();


    dApp->setSpecialDesktop();

    dApp->setisPlayList(dApp->m_isPlayList);
    dApp->setPlayListTimer(dApp->m_PlaylistTimer);

    if (dApp->m_moreData.hwdec.isEmpty()) {
        dApp->m_moreData.hwdec = "auto-safe";
    }
    if(IniManager::instance()->contains("WallPaper/DesktopTransparency"))
    {
        dApp->m_moreData.m_DesktopTransparency = IniManager::instance()->value("WallPaper/DesktopTransparency").toDouble();
        dApp->changePidOpacity(dApp->m_moreData.m_DesktopTransparency);
    }
    if(IniManager::instance()->contains("WallPaper/WallpaperTransparency"))
    {
        dApp->m_moreData.m_WallpaperTransparency = IniManager::instance()->value("WallPaper/WallpaperTransparency").toDouble();
        dApp->changeMeOpacity(dApp->m_moreData.m_WallpaperTransparency);
    }
    {
        const int transPercent = qBound(1, qRound(dApp->m_moreData.m_WallpaperTransparency * 100.0), 100);
        QSignalBlocker blocker(ui->tansparency_slider);
        ui->tansparency_slider->setValue(transPercent);
        ui->label_transValue->setText(QString::number(transPercent) + "%");
    }

    ui->videoBLEdit->setText(QString::number(m_videoAspect));
    ui->videoBLCombox->setCurrentText(m_videoASpectStr);

    QStringList strList = DBManager::instance()->getAllPath();
    if(strList.count()>0)
    {
        for(QString strLocalPath: strList)
        {
            if (!dApp->m_allPath.contains(strLocalPath)) {
                dApp->m_allPath.push_back(strLocalPath);
                Q_EMIT dApp->addPaperView(strLocalPath);
            }
        }

        QStringList playList = DBManager::instance()->getAllPlayList();
        for(QString strPlaylistPath: playList)
        {
            if (!dApp->m_playlistPath.contains(strPlaylistPath))
            {
                dApp->m_playlistPath.push_back(strPlaylistPath);
                Q_EMIT dApp->addplaylist(strPlaylistPath);
            }
        }
    }
    else
    {
        //取值本地地址
        QString strLocalPath;
        int localIndex = 1;
        QList <WallpaperData> listData;
        do {
            QString key = "Movie/localPath" + QString::number(localIndex++);
            strLocalPath = IniManager::instance()->value(key).toString();

            if (nullptr != strLocalPath) {
                if (!dApp->m_allPath.contains(strLocalPath)) {
                    dApp->m_allPath.push_back(strLocalPath);
                    Q_EMIT dApp->addPaperView(strLocalPath);
                    WallpaperData data;
                    data.path = strLocalPath;
                    data.name = QFileInfo(strLocalPath).completeBaseName();
                    listData << data;
                }
            }
            IniManager::instance()->remove(key);
        } while (nullptr != strLocalPath);
        //加入数据库
        DBManager::instance()->addDatas(listData);
        //取值本地地址
        QString strPlaylistPath;
        int playlistIndex = 1;
        do {
            QString key = "Movie/playlistPath" + QString::number(playlistIndex++);
            strPlaylistPath = IniManager::instance()->value(key).toString();
            if (nullptr != strPlaylistPath) {
                if (!dApp->m_playlistPath.contains(strPlaylistPath)) {
                    dApp->m_playlistPath.push_back(strPlaylistPath);
                    Q_EMIT dApp->addplaylist(strPlaylistPath);
                }
            }
            IniManager::instance()->remove(key);
        } while (nullptr != strPlaylistPath);

        //加入数据库
        DBManager::instance()->addPlayList(dApp->m_playlistPath);
    }
    if(dApp->m_isPath2 && dApp->m_currentScreenNum > 1)
    {
        ui->checkBox2Inde->setChecked(true);
        ui->pathBtn2->setVisible(true);
        ui->pathEdit2->setVisible(true);
        ui->pixThumbnail2->setVisible(true);
        ui->setBtn2->setVisible(true);
    }
    else
    {
        ui->checkBox2Inde->setChecked(false);
        ui->pathBtn2->setVisible(false);
        ui->pathEdit2->setVisible(false);
        ui->pixThumbnail2->setVisible(false);
        ui->setBtn2->setVisible(false);
    }

    if(width <= 0)
    {
        width = 1;
    }
    if(height <= 0)
    {
        height = 1;
    }
    dApp->m_manual.setRect(widthPY, heightPY, width, height);
}

/**
 * @brief 按已读取的设置初始化界面与运行状态
 */
void settingWindow::executeSettings()
{

    if (!m_currentMode.isEmpty()) {
        int modeIndex = ui->comboBox->findData(m_currentMode);
        if (modeIndex < 0) {
            // 兼容旧配置中保存的界面文本（可能是翻译后的文案）
            modeIndex = ui->comboBox->findText(m_currentMode);
        }
        if (modeIndex >= 0) {
            ui->comboBox->setCurrentIndex(modeIndex);
            setScreenMode(ui->comboBox->itemData(modeIndex).toString());
        }
    }
    if (!dApp->m_currentPath.isEmpty()) {
        ui->pathEdit->setText(dApp->m_currentPath);
        QPixmap pix = dApp->getThumbnail(dApp->m_currentPath);
        if (!pix.isNull()) {
            ui->pixThumbnail->setPixmap(pix);
        }
    }
    if (!dApp->m_currentPath2.isEmpty()) {
        ui->pathEdit2->setText(dApp->m_currentPath2);
        QPixmap pix = dApp->getThumbnail(dApp->m_currentPath2);
        if (!pix.isNull()) {
            ui->pixThumbnail2->setPixmap(pix);
        }
    }

    ui->widthPY->setText(QString::number(dApp->m_manual.x()));
    ui->heightPY->setText(QString::number(dApp->m_manual.y()));
    ui->width->setText(QString::number(dApp->m_manual.width()));
    ui->height->setText(QString::number(dApp->m_manual.height()));

    if (m_voiceVolume >= 0 && m_voiceVolume < 100) {
        ui->Slider->setValue(m_voiceVolume);
        on_Slider_valueChanged(m_voiceVolume);
    }
    if (!m_currentMode.isEmpty()) {
        int modeIndex = ui->comboBox->findData(m_currentMode);
        if (modeIndex < 0) {
            // 兼容旧配置中保存的界面文本（可能是翻译后的文案）
            modeIndex = ui->comboBox->findText(m_currentMode);
        }
        if (modeIndex >= 0) {
            ui->comboBox->setCurrentIndex(modeIndex);
            setScreenMode(ui->comboBox->itemData(modeIndex).toString());
        }
    }
    if (m_crrenNumber > 1) {
        //        ui->autoisMScreen->setCheckState(Qt::Checked);
    }
    // 以 autostart 条目的实际状态为准（副本可能被用户或系统工具删除/禁用），ini 仅作缓存
    {
        QSignalBlocker blocker(ui->autoStartBox);
        m_isAutoStart = autoStartEntryEnabled() ? 1 : 0;
        IniManager::instance()->setValue("WallPaper/isAutoStart", m_isAutoStart);
        if (m_isAutoStart > 0) {
            ui->autoStartBox->setCheckState(Qt::Checked);
        }
    }

    on_videoBLCombox_activated(m_videoASpectStr);



    if (dApp->m_moreData.isAuto == 1) {

    }
    if (!dApp->m_moreData.hwdec.isEmpty()) {
        dApp->setMpvValue("hwdec", dApp->m_moreData.hwdec);
    }
    on_checkBox_stateChanged(dApp->m_moreData.isAuto);

    if (m_wallpaper) {
        m_wallpaper->setIconVisble(dApp->m_moreData.isShowDesktopIcon);
    }
    ui->label_volValue->setText(QString::number(ui->Slider->value()) + "%");
    updateSourceInfo();

}

/**
 * @brief 将当前设置保存到配置文件
 */
void settingWindow::saveSettings()
{
    if(!m_timerSave){
        m_timerSave=new QTimer(this);
        connect(m_timerSave,&QTimer::timeout,this,&settingWindow::slotTimerSaveSettings);
    }
    m_timerSave->setSingleShot(true);
    m_timerSave->start(1000);
}

/**
 * @brief 返回当前播放的壁纸路径
 * @return 字符串结果，失败时返回空字符串
 */
QString settingWindow::getCurrentPath()
{
    return dApp->m_currentPath;
}

/**
 * @brief 返回当前屏幕编号
 * @return 整数结果
 */
int settingWindow::getCurrentNumber()
{
    return m_crrenNumber;
}

/**
 * @brief 返回是否启用开机自启动
 * @return 整数结果
 */
int settingWindow::isAutoStart()
{
    return m_isAutoStart;
}
#ifdef Q_OS_LINUX
/**
 * @brief 返回当前工作区的窗口 ID 列表（X11）
 * @return 结果列表
 */
QVector <WId> settingWindow::currentWorkWindow()
{
    QList<WId> currentApplicationList;
    const QWindowList &list = qApp->allWindows();
    currentApplicationList.reserve(list.size());
    for (auto window : list) {
        if (window->property("_q_foreignWinId").isValid()) continue;

        currentApplicationList.append(window->winId());
    }
    QVector<quint32> winList;
    winList = getCurrentWorkspaceWindows();

    for (WId wid : winList) {
        if (currentApplicationList.contains(wid)) {
            continue;
        }
        if (m_windowList.contains(wid)) {
            continue;
        }
        m_windowList.push_back(wid);
    }
    return m_windowList;
}
#endif

/**
 * @brief 设置壁纸显示模式（填充/拉伸/适应等）
 * @param arg 参数值
 */
void settingWindow::setScreenMode(const QString &arg)
{
    Q_EMIT dApp->setScreenMode(arg);
}

/**
 * @brief 显示并激活设置窗口
 */
void settingWindow::showMe()
{
    if (m_parentMainWindow)
    {
        applyPageWindowSize();
        m_parentMainWindow->show();
        m_parentMainWindow->activateWindow();
    }
}

/**
 * @brief 响应界面元素「pathBtn」点击的槽函数：文件操作
 */
void settingWindow::on_pathBtn_clicked()
{
    QString path ;
    if(dApp->m_isNoMpvPause)
    {
        Q_EMIT dApp->setMpvpause();
        dApp->m_isNoMpvPause = false;
        InPageUi::FileRequest req;
        req.preset = InPageUi::FileRequest::Preset::WallpaperVideo;
        req.startDir = ui->pathEdit->text();
        path = InPageUi::pickFile(this, req);

        Q_EMIT dApp->setMpvPlay();
        dApp->m_isNoMpvPause = true;
    }

    if (!path.isEmpty()) {
        ui->pathEdit->setText(path);
        QPixmap pix = dApp->getThumbnail(path);
        if (!pix.isNull()) {
            ui->pixThumbnail->setPixmap(pix);
        }
    }
}

/**
 * @brief 响应界面元素「setBtn」点击的槽函数
 */
void settingWindow::on_setBtn_clicked()
{
    if (!ui->pathEdit->text().isEmpty()) {
        dApp->m_currentPath = ui->pathEdit->text();
        dApp->m_currentPath = dApp->m_currentPath.replace("file://", "");
        Q_EMIT dApp->setPlayPath(ui->pathEdit->text());
        if(QGuiApplication::screens().size() > 1 && !dApp->m_isPath2)
        {
            Q_EMIT dApp->setPlayPath2(ui->pathEdit->text());
        }
        Q_EMIT dApp->setMpvPlay();
        dApp->m_isNoMpvPause = true;
        saveSettings();
        Q_EMIT dApp->addPaperView(dApp->m_currentPath);
        QPixmap pix = dApp->getThumbnail(dApp->m_currentPath);
        if (!pix.isNull()) {
            ui->pixThumbnail->setPixmap(pix);
        }
        dApp->addLocalPaths(QStringList(dApp->m_currentPath));
    }
}

/**
 * @brief 响应界面元素「cancelBtn」点击的槽函数
 */
void settingWindow::on_cancelBtn_clicked()
{
    if (m_parentMainWindow) {
        m_parentMainWindow->close();
    }
}

/**
 * @brief 响应界面元素「pauseBtn」点击的槽函数
 */
void settingWindow::on_pauseBtn_clicked()
{
    Q_EMIT dApp->setMpvpause();
    dApp->m_isNoMpvPause = false;
}

/**
 * @brief 响应界面元素「stopBtn」点击的槽函数
 */
void settingWindow::on_stopBtn_clicked()
{
    Q_EMIT dApp->setMpvstop();
    dApp->m_isNoMpvPause = false;
}

/**
 * @brief 响应界面元素「Slider」数值变化的槽函数：持久化配置
 * @param value 值
 */
void settingWindow::on_Slider_valueChanged(int value)
{
    ui->label_volValue->setText(QString::number(value) + "%");
    Q_EMIT dApp->setMpvVolume(value);
    m_voiceVolume = value;
    IniManager::instance()->setValue("WallPaper/voiceVolume", m_voiceVolume);
    saveSettings();
}

/**
 * @brief 响应界面元素「startBtn」点击的槽函数
 */
void settingWindow::on_startBtn_clicked()
{
    Q_EMIT dApp->setMpvPlay();
    dApp->m_isNoMpvPause = true;
}

/**
 * @brief 响应界面元素「startScreen」点击的槽函数
 */
void settingWindow::on_startScreen_clicked()
{
    if (index == 1) {
        index = 2;
    } else {
        index = 1;
    }
    Q_EMIT dApp->setScreen(index);
    on_setBtn_clicked();
    on_setBtn2_clicked();
    on_startBtn_clicked();

}

/**
 * @brief autoStartEntryPath：
 * @return 字符串结果，失败时返回空字符串
 */
QString settingWindow::autoStartEntryPath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
           + "/.config/autostart/fantascene-dynamic-wallpaper.desktop";
}

/**
 * @brief installedDesktopPath：
 * @return 字符串结果，失败时返回空字符串
 */
QString settingWindow::installedDesktopPath() const
{
    return QStringLiteral("/usr/share/applications/fantascene-dynamic-wallpaper.desktop");
}

// 系统工具（gnome-tweaks、启动项管理等）通过这些键禁用自启动条目
static bool autoStartEntryDisabled(const QByteArray &content)
{
    const QList<QByteArray> lines = content.split('\n');
    for (const QByteArray &line : lines) {
        const QByteArray trimmed = line.trimmed();
        if (trimmed.compare("Hidden=true", Qt::CaseInsensitive) == 0)
            return true;
        if (trimmed.compare("X-GNOME-Autostart-enabled=false", Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}

/**
 * @brief autoStartEntryEnabled：文件操作
 * @return 操作成功返回 true，否则返回 false
 */
bool settingWindow::autoStartEntryEnabled() const
{
    QFile entry(autoStartEntryPath());
    if (!entry.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    return !autoStartEntryDisabled(entry.readAll());
}

/**
 * @brief syncAutoStartEntry：文件操作
 */
void settingWindow::syncAutoStartEntry()
{
    QFile entry(autoStartEntryPath());
    if (!entry.open(QIODevice::ReadOnly | QIODevice::Text))
        return; // 副本不存在：用户未开启自启动，无需处理

    const QByteArray current = entry.readAll();
    entry.close();
    if (autoStartEntryDisabled(current))
        return; // 副本已被系统工具禁用：尊重用户选择，不刷新也不重新启用

    QFile source(installedDesktopPath());
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text))
        return; // 非 deb 安装（无源 desktop），无法校准

    const QByteArray installed = source.readAll();
    source.close();
    if (installed.isEmpty() || current == installed)
        return;

    // 副本与安装版本不一致（升级后 Exec/字段变化）：原地刷新过期副本
    if (!entry.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        qWarning() << "syncAutoStartEntry: cannot refresh" << autoStartEntryPath()
                   << entry.errorString();
        return;
    }
    if (entry.write(installed) != installed.size()) {
        qWarning() << "syncAutoStartEntry: incomplete write" << autoStartEntryPath();
        return;
    }
    qInfo() << "syncAutoStartEntry: refreshed stale autostart entry" << autoStartEntryPath();
}

/**
 * @brief 写入AutoStartEntry：文件操作
 * @param error 错误对象
 * @return 操作成功返回 true，否则返回 false
 */
bool settingWindow::writeAutoStartEntry(QString *error)
{
    QFile source(installedDesktopPath());
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = tr("未找到已安装的启动项文件 %1，无法设置开机自启动").arg(installedDesktopPath());
        return false;
    }
    const QByteArray content = source.readAll();
    source.close();
    if (content.isEmpty()) {
        if (error)
            *error = tr("启动项文件 %1 内容为空").arg(installedDesktopPath());
        return false;
    }

    const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
                            + "/.config/autostart";
    QDir dir(dirPath);
    if (!dir.exists() && !dir.mkpath(dirPath)) {
        if (error)
            *error = tr("无法创建自启动目录 %1").arg(dirPath);
        return false;
    }

    // 覆盖写入，保证副本始终与安装版本一致（而非仅在缺失时复制一次）
    QFile entry(autoStartEntryPath());
    if (!entry.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        if (error)
            *error = tr("无法写入自启动条目 %1：%2").arg(autoStartEntryPath(), entry.errorString());
        return false;
    }
    if (entry.write(content) != content.size()) {
        if (error)
            *error = tr("自启动条目写入不完整 %1").arg(autoStartEntryPath());
        return false;
    }
    return true;
}

/**
 * @brief 响应界面元素「autoStart」点击的槽函数：持久化配置，弹窗提示
 */
void settingWindow::on_autoStart_clicked()
{
    QString error;
    if (!writeAutoStartEntry(&error)) {
        // 写入失败：回滚勾选框与配置，避免“界面显示已开启但实际不自启”
        m_isAutoStart = 0;
        IniManager::instance()->setValue("WallPaper/isAutoStart", m_isAutoStart);
        {
            QSignalBlocker blocker(ui->autoStartBox);
            ui->autoStartBox->setCheckState(Qt::Unchecked);
        }
        InPageUi::warning(tr("开机自启动"), error);
        return;
    }
}

/**
 * @brief 响应界面元素「noAutoStart」点击的槽函数：文件操作
 */
void settingWindow::on_noAutoStart_clicked()
{
    QFile::remove(autoStartEntryPath());
}

/**
 * @brief 响应界面元素「autoStartBox」状态变化的槽函数
 * @param arg1 参数一
 */
void settingWindow::on_autoStartBox_stateChanged(int arg1)
{
    if (arg1 == 0) {
        m_isAutoStart = 0;
        on_noAutoStart_clicked();
    } else {
        m_isAutoStart = 1;
        on_autoStart_clicked();
    }
    saveSettings();
}

/**
 * @brief 响应界面元素「comboBox」选中的槽函数
 * @param arg1 参数一
 */
void settingWindow::on_comboBox_activated(const QString &arg1)
{
    Q_UNUSED(arg1)
    const QString mode = ui->comboBox->currentData().toString();
    setScreenMode(mode);
    saveSettings();
}

/**
 * @brief 响应界面元素「setManual」点击的槽函数
 */
void settingWindow::on_setManual_clicked()
{
    int widthPY = ui->widthPY->text().toInt();
    int heightPY = ui->heightPY->text().toInt();
    int width = ui->width->text().toInt();
    int height = ui->height->text().toInt();
    if(width <= 0)
    {
        width = 1;
    }
    if(height <= 0)
    {
        height = 1;
    }
    dApp->m_manual.setRect(widthPY, heightPY, width, height);
    if (ui->comboBox->currentData().toString() == QLatin1String("Manual")) {
        Q_EMIT dApp->sigupdateGeometry();
    }
    saveSettings();
}

/**
 * @brief 退出应用并清理托盘图标
 */
void settingWindow::quitApp()
{


    //#ifdef QT_NO_DEBUG
    //    QProcess::execute("killall dde-desktop");
    //    if (0 != dApp->m_processId) {
    //        QProcess::execute("kill " + QString::number(dApp->m_processId));
    //    }
    //    QThread *th = QThread::create([ = ]() {
    //        QProcess::execute("dde-desktop");
    //    });
    //    th->start();
    //    saveSettings();
    //#else
    slotTimerSaveSettings();
    //#endif
    //dbus关闭壁纸透明

    //    system("qdbus --literal com.deepin.dde.desktop /com/deepin/dde/desktop com.deepin.dde.desktop.EnableBackground true");
    m_autoCheckTimer->stop();

    if(!dApp->m_moreData.isShowDesktopIcon && !dApp->m_moreData.isTop )
    {
        //kylin os quit!
        if(dApp->m_isUKUI)
        {
            if(!dApp->m_UKUICurrentWallpaper.isEmpty())
            {
                setMateBackgroundPicture(stripOuterQuotes(dApp->m_UKUICurrentWallpaper));
            }
            else
            {
                setMateBackgroundPicture(QString());
            }
        }
        else if(dApp->m_isGXDE)
        {
            QDBusInterface iface("com.deepin.dde.desktop",
                                 "/com/deepin/dde/desktop",
                                 "com.deepin.dde.desktop",
                                 QDBusConnection::sessionBus());
            iface.asyncCall("EnableBackground", true);
        }
        else if(dApp->m_isLingMo)
        {
            QDBusInterface iface("com.lingmo.Settings",
                                 "/Theme",
                                 "com.lingmo.Theme",
                                 QDBusConnection::sessionBus());
            iface.asyncCall("setBackgroundVisible", true);
        }
        //deepinv23 quit!
        else if(dApp->m_isDDE23)
        {
            QDBusInterface iface("com.deepin.daemon.Appearance",
                                 "/com/deepin/daemon/Appearance",
                                 "com.deepin.daemon.Appearance",
                                 QDBusConnection::sessionBus());
            iface.asyncCall("SetCurrentWorkspaceBackground", "");

            //dde25更新了接口
            QDBusInterface iface2("org.deepin.dde.Appearance1",
                                  "/org/deepin/dde/Appearance1",
                                  "org.deepin.dde.Appearance1",
                                  QDBusConnection::sessionBus());
            iface2.asyncCall("SetCurrentWorkspaceBackground", "");
//             if(dApp->m_startDesktop)
//             {
//                 //dde-dconfig --set -a org.deepin.dde.file-manager -r org.deepin.dde.file-manager.plugins -k desktop.blackList -v "[]"
//                 QStringList arguments;
//                 arguments << "--set" << "-a" << "org.deepin.dde.file-manager" << "-r" << "org.deepin.dde.file-manager.plugins" << "-k" << "desktop.blackList" << "-v" << "[]";
//                 QProcess process;
//                 process.start("dde-dconfig", arguments);
//                 process.waitForFinished(-1);
//                 qDebug()<<"dde-dconfig end";
// #if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
//                 QThread * thread = QThread::create([ = ]() {
//                     QProcess::execute("killall dde-desktop");
//                     QString strPath = QString("dde-desktop");
//                     QProcess pro;
//                     pro.startDetached(strPath);
//                     qDebug() << "启动失败: " ;
//                 });
//                 thread->start();
// #endif
//             }
        }
    }
    dApp->exit();
}



/**
 * @brief 响应界面元素「mainWeb」点击的槽函数
 */
void settingWindow::on_mainWeb_clicked()
{
    QDesktopServices::openUrl(QUrl(QLatin1String("https://github.com/dependon/fantascene-dynamic-wallpaper")));
}

/**
 * @brief 响应界面元素「history」点击的槽函数
 */
void settingWindow::on_history_clicked()
{
    showPage(Page::History);
}

/**
 * @brief 文件选择对话框返回后设置主壁纸路径
 * @param path 路径
 */
void settingWindow::slotWallPaper(const QString &path)
{
    if (!path.isEmpty()) {
        dApp->m_currentPath = path;
        ui->pathEdit->setText(path);
        Q_EMIT dApp->setPlayPath(ui->pathEdit->text());
        if(QGuiApplication::screens().size() > 1 && !dApp->m_isPath2)
        {
            Q_EMIT dApp->setPlayPath2(ui->pathEdit->text());
        }
        QPixmap pix = dApp->getThumbnail(path);
        if (!pix.isNull()) {
            ui->pixThumbnail->setPixmap(pix);
        }
        Q_EMIT dApp->setMpvPlay();
        dApp->m_isNoMpvPause = true;
        dApp->addLocalPaths(QStringList(dApp->m_currentPath));
        dApp->m_allPath = dApp->convertQStringListToSet( dApp->m_allPath).values();

        saveSettings();
        on_Slider_valueChanged(m_voiceVolume);
    }
}
/**
 * @brief 文件选择对话框返回后设置副屏壁纸路径
 * @param path 路径
 */
void settingWindow::slotWallPaper2(const QString &path)
{
    if (!path.isEmpty()) {
        dApp->m_currentPath2 = path;
        ui->pathEdit2->setText(path);
        Q_EMIT dApp->setPlayPath2(ui->pathEdit2->text());
        QPixmap pix = dApp->getThumbnail(path);
        if (!pix.isNull()) {
            ui->pixThumbnail2->setPixmap(pix);
        }
        Q_EMIT dApp->setMpvPlay();
        dApp->m_isNoMpvPause = true;
        dApp->addLocalPaths(QStringList(dApp->m_currentPath2));
        dApp->m_allPath = dApp->convertQStringListToSet( dApp->m_allPath).values();
        saveSettings();
        on_Slider_valueChanged(m_voiceVolume);

        ui->checkBox2Inde->setChecked(true);
        ui->pathBtn2->setVisible(true);
        ui->pathEdit2->setVisible(true);
        ui->pixThumbnail2->setVisible(true);
        ui->setBtn2->setVisible(true);
    }
}

/**
 * @brief 响应界面元素「videoBLCombox」选中的槽函数
 * @param arg1 参数一
 */
void settingWindow::on_videoBLCombox_activated(const QString &arg1)
{
    ui->videoBLEdit->setVisible(false);
    ui->videoBZDY->setVisible(false);
    double value = -1.0;
    if (arg1 == tr("default")) {
        value = -1.0;
    } else if (arg1.contains("4:3")) {
        value = 1.33333333;
    } else if (arg1.contains("16:9")) {
        value = 1.77777777;
    } else if (arg1.contains("16:10")) {
        value = 1.6;
    } else if (arg1.contains("1.85:1")) {
        value = 1.85;
    } else if (arg1.contains("2.35:1")) {
        value = 2.35;
    } else if (arg1 == tr("custom")) {
        ui->videoBLEdit->setVisible(true);
        ui->videoBZDY->setVisible(true);
        value = ui->videoBLEdit->text().toDouble();
    }
    ui->videoBLEdit->setText(QString::number(value));
    m_videoAspect = value;
    m_videoASpectStr = arg1;
    Q_EMIT dApp->setMpvValue("video-aspect", QString::number(value));

    saveSettings();
}

/**
 * @brief 响应界面元素「videoBZDY」点击的槽函数
 */
void settingWindow::on_videoBZDY_clicked()
{
    double value = ui->videoBLEdit->text().toDouble();
    m_videoAspect = value;
    Q_EMIT dApp->setMpvValue("video-aspect", QString::number(value));
    saveSettings();
}

/**
 * @brief 事件过滤器：处理拖放与键盘快捷键
 * @param obj 对象
 * @param event 事件
 * @return 操作成功返回 true，否则返回 false
 */
bool settingWindow::eventFilter(QObject *obj, QEvent *event)
{
    // 页内浮层（确认卡片/颜色选择/面板）显示时禁用侧栏，避免切换页面
    if (m_inPageLayer && obj == m_inPageLayer
            && (event->type() == QEvent::Show || event->type() == QEvent::Hide)) {
        const bool modal = (event->type() == QEvent::Show);
        for (QPushButton *b : m_navButtons) {
            if (b) {
                b->setEnabled(!modal);
            }
        }
        return false;
    }
    if (obj->objectName() == "pathEdit") {
        if (event->type() == QEvent::DragEnter) {
            ui->pathEdit->setText("");
            return true;
        }
        event->accept();
    }
    if (event->type() == QEvent::Drop) {

    }
    if (event->type() == QEvent::DragMove) {
        event->accept();
    }
    if (event->type() == QEvent::DragEnter) {
        QList<QUrl> urls = static_cast<QDropEvent *>(event)->mimeData()->urls();
        if (urls.isEmpty()) {
            return false;
        }

        QStringList paths;
        for (QUrl url : urls) {
            const QString path = url.toLocalFile();
            paths << path;
        }

        if (!paths.isEmpty()) {
            //            ui->mainImageView->openImage(paths.at(0));
            //            ui->basicImageView->openImage(paths.at(0));
            ui->pathEdit->setText(paths.at(0));
            QPixmap pix = dApp->getThumbnail(paths.at(0));
            if (!pix.isNull()) {
                ui->pixThumbnail->setPixmap(pix);
            }
        }

        event->accept();
        return true;
    }

    if (event->type() == QEvent::Resize && this->isVisible()) {

    }

    return false;
}

/**
 * @brief 处理 Qt 事件（主要是语言/主题变更事件）
 * @param event 事件
 */
void settingWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        ui->retranslateUi(this);
        // 返回栏按钮在构造函数中提前创建（早于翻译加载），语言切换时需同步更新
        if (m_backBtn) {
            m_backBtn->setText(tr("返回"));
        }
    }
    QWidget::changeEvent(event);
}

/**
 * @brief 窗口显示事件：同步界面状态
 * @param event 事件
 */
void settingWindow::showEvent(QShowEvent *event)
{
    applyPageWindowSize();
    QWidget::showEvent(event);
}

/**
 * @brief 应用“更多设置”对话框的修改
 */
void settingWindow::slotMoreSettingSave()
{
    on_checkBox_stateChanged(dApp->m_moreData.isAuto);

    dApp->setMpvValue("hwdec", dApp->m_moreData.hwdec);
    slotShowDesktopIcon(dApp->m_moreData.isShowDesktopIcon);
    on_setBtn_clicked();
    on_setBtn2_clicked();
    saveSettings();

}

/**
 * @brief 响应界面元素「pathEdit」文本变化的槽函数
 * @param arg1 参数一
 */
void settingWindow::on_pathEdit_textChanged(const QString &arg1)
{
    QPixmap pix = dApp->getThumbnail(arg1);
    if (!pix.isNull()) {
        ui->pixThumbnail->setPixmap(pix);
    }
    updateSourceInfo();
}

/**
 * @brief 响应界面元素「checkBox」状态变化的槽函数
 * @param arg1 参数一
 */
void settingWindow::on_checkBox_stateChanged(int arg1)
{

    // 如果平台不是x11,则退出
    if ( QGuiApplication::platformName() != QLatin1String("xcb")) {
        return ;
    }
#ifdef Q_OS_LINUX
    if (arg1 == 0) {
        dApp->m_moreData.isAuto = 0;
        m_autoCheckTimer->stop();
        if (dApp->m_isNoMpvPause) {
            dApp->setMpvPlay();
        }
    } else {
        dApp->m_moreData.isAuto = 1;
        if (!m_autoCheckTimer->isActive()) {
            // 保留原有延时语义：启动后立即检测一次，之后每 2000ms 检测一次
            m_autoCheckTimer->start();
            checkAutoPlayState();
        }
    }
    saveSettings();
#endif
}

/**
 * @brief 定时检测前台全屏/最大化窗口，自动暂停或恢复动态壁纸播放
 * 由 m_autoCheckTimer 在主线程中每 2000ms 触发一次
 */
void settingWindow::checkAutoPlayState()
{
    if (!dApp->m_isNoMpvPause) {
        return;
    }

    const int screenwidth = QGuiApplication::primaryScreen()->geometry().width() - 150;
    const int screenheight = QGuiApplication::primaryScreen()->geometry().height() - 150;
    int index = 0;

    for (auto wid : currentWorkWindow()) {
        QRect rect = geometry(wid);
        Qt::WindowState state = getWindowState(wid);

        if (state == Qt::WindowState::WindowMaximized || state == Qt::WindowState::WindowFullScreen) {
            int wwidth = rect.width();
            int wheight = rect.height();

            if (wwidth > screenwidth && wheight > screenheight) {
                index++;
            }
        }
    }

    if (0 == index && !dApp->m_currentIsPlay && dApp->m_isNoMpvPause) {
        dApp->setMpvPlay();
    } else if (0 != index && dApp->m_currentIsPlay) {
        dApp->setMpvpause();
    }
}


#include "moresetting.h"
/**
 * @brief 响应界面元素「moreSettingBtn」点击的槽函数
 */
void settingWindow::on_moreSettingBtn_clicked()
{
    showPage(Page::MoreSettings);
}

/**
 * @brief 响应界面元素「pluginBtn」点击的槽函数
 */
void settingWindow::on_pluginBtn_clicked()
{
    showPage(Page::Plugin);
}

/**
 * @brief 激活并展示应用主窗口（DBus 接口）
 */
void settingWindow::activeWindow()
{
    this->show();
    if (m_parentMainWindow) {
        applyPageWindowSize();
        m_parentMainWindow->show();
        m_parentMainWindow->activateWindow();
    }
}

/**
 * @brief 响应界面元素「tansparency slider」数值变化的槽函数：持久化配置
 * @param value 值
 */
void settingWindow::on_tansparency_slider_valueChanged(int value)
{
    const double opacity = value / 100.0;
    dApp->changeMeOpacity(opacity);
    dApp->m_moreData.m_WallpaperTransparency = opacity;
    IniManager::instance()->setValue("WallPaper/WallpaperTransparency", QString::number(opacity));
    ui->label_transValue->setText(QString::number(value) + "%");
}

/**
 * @brief 显示/隐藏桌面图标
 * @param isIcon 是否为图标
 */
void settingWindow::slotShowDesktopIcon(bool isIcon)
{
    if (m_wallpaper) {
        m_wallpaper->setIconVisble(isIcon);
    }
}

/**
 * @brief 定时保存设置的槽函数
 */
void settingWindow::slotTimerSaveSettings()
{
    int iconSize = 0;
    int iSort= 0;

    if(IniManager::instance()->contains("WallPaper/IconSize"))
    {
        iconSize = IniManager::instance()->value("WallPaper/IconSize").toInt();
    }
    if(IniManager::instance()->contains("WallPaper/SortFilter"))
    {
        iSort = IniManager::instance()->value("WallPaper/SortFilter").toInt();
    }

    IniManager::instance()->setValue("WallPaper/ScrrenNumber", m_crrenNumber);
    IniManager::instance()->setValue("WallPaper/isAutoStart", m_isAutoStart);

    IniManager::instance()->setValue("WallPaper/CurrentPath", dApp->m_currentPath);
    IniManager::instance()->setValue("WallPaper/IsPath2", dApp->m_isPath2);
    IniManager::instance()->setValue("WallPaper/CurrentPath2", dApp->m_currentPath2);

    IniManager::instance()->setValue("WallPaper/Mode", ui->comboBox->currentData().toString());
    IniManager::instance()->setValue("WallPaper/widthPY", dApp->m_manual.x());
    IniManager::instance()->setValue("WallPaper/heightPY", dApp->m_manual.y());
    IniManager::instance()->setValue("WallPaper/width", dApp->m_manual.width());
    IniManager::instance()->setValue("WallPaper/height", dApp->m_manual.height());
    IniManager::instance()->setValue("WallPaper/voiceVolume", m_voiceVolume);
    IniManager::instance()->setValue("WallPaper/videoAspect", m_videoAspect);
    IniManager::instance()->setValue("WallPaper/videoAspectStr", m_videoASpectStr);
    IniManager::instance()->setValue("WallPaper/videoAutoMode", dApp->m_moreData.isAuto);
    IniManager::instance()->setValue("WallPaper/fps", dApp->m_moreData.fps);
    IniManager::instance()->setValue("WallPaper/hwdec", dApp->m_moreData.hwdec);
    IniManager::instance()->setValue("WallPaper/vo", dApp->m_moreData.vo);
    IniManager::instance()->setValue("WallPaper/desktopShow", dApp->m_moreData.isShowDesktopIcon);
    IniManager::instance()->setValue("WallPaper/topDefault", dApp->m_moreData.isTop);
    IniManager::instance()->setValue("WallPaper/wallpaperEnginePath", dApp->m_wallpaperEnginePath);
    IniManager::instance()->setValue("WallPaper/isPlayList", dApp->m_isPlayList);
    IniManager::instance()->setValue("WallPaper/playlistTimer", dApp->m_PlaylistTimer);

    if(iconSize>0)
    {
        IniManager::instance()->setValue("WallPaper/IconSize", iconSize);
    }
    if(iSort>=0)
    {
        IniManager::instance()->setValue("WallPaper/SortFilter", iSort);
    }

    IniManager::instance()->setValue("Wallpaper/EventPenetration",dApp->m_moreData.isEventPenetration);

    IniManager::instance()->setValue("Wallpaper/DesktopFontColor",dApp->m_moreData.fontColor);
    dApp->setAppColor(dApp->m_moreData.fontColor);

    IniManager::instance()->setValue("Wallpaper/Language",dApp->m_moreData.language);
    dApp->load_translation_files(Application::resolveTranslationPath(dApp->m_moreData.language), dApp->m_moreData.language);
    if (m_backBtn) {
        m_backBtn->setText(tr("返回"));
    }

    int indexLocal = 1;
//    //去重
//    dApp->m_allPath = dApp->convertQStringListToSet( dApp->m_allPath).values();
//    for (QString str : dApp->m_allPath) {
//        IniManager::instance()->setValue("Movie/localPath" + QString::number(indexLocal++), str);
//    }

//    //去重
//    int playlistIndex = 1;
//    dApp->m_playlistPath = dApp->m_playlistPath.toSet().toList();
//    for (QString str : dApp->m_playlistPath) {
//        IniManager::instance()->setValue("Movie/playlistPath" + QString::number(playlistIndex++), str);
//    }
}

#ifdef Q_OS_LINUX
/**
 * @brief 获取或创建 X11 原子
 * @param connection X11 连接句柄
 * @param name 名称
 * @param only_if_exists 是否仅查询已有原子
 * @return 处理结果
 */
xcb_atom_t settingWindow::internAtom(xcb_connection_t *connection, const char *name, bool only_if_exists)
{
    if (!name || *name == 0)
        return XCB_NONE;

    xcb_intern_atom_cookie_t cookie = xcb_intern_atom(connection, only_if_exists, strlen(name), name);
    xcb_intern_atom_reply_t *reply = xcb_intern_atom_reply(connection, cookie, 0);

    if (!reply)
        return XCB_NONE;

    xcb_atom_t atom = reply->atom;
    free(reply);

    return atom;
}

/**
 * @brief 返回当前桌面上的窗口列表
 * @return 结果列表
 */
QVector<xcb_window_t> settingWindow::getWindows() const
{
    QVector<xcb_window_t> window_list_stacking;
    XDefaultRootWindow(static_cast<Display *>(dApp->getDisplay()));

    xcb_window_t root /*= XDefaultRootWindow(display)->primaryScreen()->root()*/;
    int offset = 0;
    int remaining = 0;

    do {
        xcb_atom_t atomtt = internAtom(dApp->getXcb_connection_t(), "_NET_CLIENT_LIST_STACKING");
        xcb_get_property_cookie_t cookie = xcb_get_property(dApp->getXcb_connection_t(), false,  XDefaultRootWindow(static_cast<Display *>(dApp->getDisplay())),
                                                            atomtt,
                                                            XCB_ATOM_WINDOW, offset, 1024);
        xcb_get_property_reply_t *reply = xcb_get_property_reply(dApp->getXcb_connection_t(), cookie, NULL);
        if (!reply)
            break;

        remaining = 0;

        if (reply->type == XCB_ATOM_WINDOW && reply->format == 32) {
            int len = xcb_get_property_value_length(reply) / sizeof(xcb_window_t);
            xcb_window_t *windows = (xcb_window_t *)xcb_get_property_value(reply);
            int s = window_list_stacking.size();
            window_list_stacking.resize(s + len);
            memcpy(window_list_stacking.data() + s, windows, len * sizeof(xcb_window_t));

            remaining = reply->bytes_after;
            offset += len;
        }

        free(reply);
    } while (remaining > 0);

    return window_list_stacking;
}
/**
 * @brief 返回指定窗口所在的工作区编号
 * @param WId 窗口 ID
 * @param connection X11 连接句柄
 * @return 整数结果
 */
qint32 settingWindow::getWorkspaceForWindow(quint32 WId, xcb_connection_t *connection)
{
    xcb_get_property_cookie_t cookie = xcb_get_property(connection, false, WId,
                                                        internAtom(connection, "_NET_WM_DESKTOP"), XCB_ATOM_CARDINAL, 0, 1);
    QScopedPointer<xcb_get_property_reply_t, QScopedPointerPodDeleter> reply(
                xcb_get_property_reply(connection, cookie, NULL));
    if (reply && reply->type == XCB_ATOM_CARDINAL && reply->format == 32 && reply->value_len == 1) {
        return *(qint32 *)xcb_get_property_value(reply.data());
    }

    return 0;
}

/**
 * @brief 返回当前工作区的所有窗口
 * @return 结果列表
 */
QVector<uint> settingWindow::getCurrentWorkspaceWindows()
{

    qint32 current_workspace = 0;

    xcb_get_property_cookie_t cookie = xcb_get_property(dApp->getXcb_connection_t(), false,
                                                        winId(),
                                                        internAtom(dApp->getXcb_connection_t(), "_NET_CURRENT_DESKTOP"), XCB_ATOM_CARDINAL, 0, 1);
    QScopedPointer<xcb_get_property_reply_t, QScopedPointerPodDeleter> reply(
                xcb_get_property_reply(dApp->getXcb_connection_t(), cookie, NULL));
    if (reply && reply->type == XCB_ATOM_CARDINAL && reply->format == 32 && reply->value_len == 1) {
        current_workspace = *(qint32 *)xcb_get_property_value(reply.data());
    }

    QVector<uint> windows;

    for (uint32_t WId : getWindows()) {
        qint32 ws = getWorkspaceForWindow(WId,dApp->getXcb_connection_t());

        if (ws < 0 || ws == current_workspace) {
            windows << WId;
        }
    }

    return windows;
}

/**
 * @brief 返回指定窗口的几何区域
 * @param id 标识符
 * @return 处理结果
 */
QRect settingWindow::geometry(WId id) const
{
    QRect rect;
    Display *display = static_cast<Display *>(dApp->getDisplay());
    if (!display) {
        return rect;
    }
    XWindowAttributes bute;
    memset(&bute, 0, sizeof(bute));
    if (XGetWindowAttributes(display, id, &bute)) {
        rect.setX(bute.x);
        rect.setY(bute.y);
        rect.setWidth(bute.width);
        rect.setHeight(bute.height);
    }
    return rect;
}

/**
 * @brief 返回指定窗口的状态（最大化/最小化/正常）
 * @param id 标识符
 * @return 处理结果
 */
Qt::WindowState settingWindow::getWindowState(WId id)
{
    if (!dApp->getXcb_connection_t()) {
        return Qt::WindowNoState;
    }

    xcb_window_t window = id;
    Qt::WindowState newState = Qt::WindowNoState;
    const xcb_get_property_cookie_t get_cookie =
            xcb_get_property(dApp->getXcb_connection_t(), 0, window, m_ewmh_connection._NET_WM_STATE,
                             XCB_ATOM_ATOM, 0, 1024);

    xcb_get_property_reply_t *reply =
            xcb_get_property_reply(dApp->getXcb_connection_t(), get_cookie, NULL);

    if (reply) {
        const int len = xcb_get_property_value_length(reply) / static_cast<int>(sizeof(quint32));
        if (len > 0 && reply->format == 32) {
            const quint32 *data = static_cast<const quint32 *>(xcb_get_property_value(reply));
            bool fullscreen = false;
            bool maximized = false;
            bool hidden = false;
            for (int i = 0; i < len; ++i) {
                if (data[i] == m_ewmh_connection._NET_WM_STATE_FULLSCREEN) {
                    fullscreen = true;
                } else if (data[i] == m_ewmh_connection._NET_WM_STATE_MAXIMIZED_VERT
                           || data[i] == m_ewmh_connection._NET_WM_STATE_MAXIMIZED_HORZ) {
                    maximized = true;
                } else if (data[i] == m_ewmh_connection._NET_WM_STATE_HIDDEN) {
                    hidden = true;
                }
            }
            if (fullscreen) {
                newState = Qt::WindowFullScreen;
            } else if (maximized) {
                newState = hidden ? Qt::WindowMinimized : Qt::WindowMaximized;
            } else if (hidden) {
                newState = Qt::WindowMinimized;
            }
        }
        free(reply);
    }

    return newState;
}

/**
 * @brief 初始化 X11 EWMH 原子
 */
void settingWindow::initAtom()
{
    if(QGuiApplication::platformName() == "xcb") {
        xcb_intern_atom_cookie_t *cookie = xcb_ewmh_init_atoms(dApp->getXcb_connection_t(), &m_ewmh_connection);
        xcb_ewmh_init_atoms_replies(&m_ewmh_connection, cookie, NULL);
    }
    else
    {

    }
}


/**
 * @brief 查询窗口的 _NET_WM_WINDOW_TYPE 类型
 * @param wid 窗口 ID
 * @return 整数结果
 */
uint32_t settingWindow::searchWindowType(int wid)
{
    uint32_t reId = 0;
    QMutexLocker locker(&m_mutex);
    //    if (m_cookie) {

    xcb_get_property_cookie_t cooke = xcb_ewmh_get_wm_window_type(&m_ewmh_connection, wid);

    xcb_ewmh_get_atoms_reply_t name;
    xcb_generic_error_t *error_t = new xcb_generic_error_t;

    xcb_ewmh_get_wm_window_type_reply(&m_ewmh_connection, cooke, &name, &error_t);

    if (error_t) {
        delete error_t;
        error_t = NULL;
        return 381;
    } else {

    }
    if (name.atoms && name.atoms_len <= 10) {
        reId = name.atoms[0];
    }

    return reId;
}
#endif
/**
 * @brief 初始化壁纸显示组件
 */
void settingWindow::initWallpaperWidget()
{
    m_wallpaper = new Wallpaper(this->getCurrentPath(), this->getCurrentNumber());
    dApp->setDesktopTransparent();

    DBusWallpaperService *dbusInter = new DBusWallpaperService(m_wallpaper);
    Q_UNUSED(dbusInter);

    QDBusConnection::sessionBus().registerService("com.deepin.dde.fantascene");
    QDBusConnection::sessionBus().registerObject("/com/deepin/dde/fantascene", "com.deepin.dde.fantascene", m_wallpaper);
}



/**
 * @brief 响应界面元素「localBtn」点击的槽函数
 */
void settingWindow::on_localBtn_clicked()
{
    showPage(Page::Local);
}
#include "listview/onlineclient.h"
/**
 * @brief 响应界面元素「liveBtn」点击的槽函数
 */
void settingWindow::on_liveBtn_clicked()
{
    showPage(Page::Download);
}

/**
 * @brief 响应界面元素「checkBox2Inde」状态变化的槽函数：持久化配置
 * @param arg1 参数一
 */
void settingWindow::on_checkBox2Inde_stateChanged(int arg1)
{
    ui->pathBtn2->setVisible(arg1);
    ui->pathEdit2->setVisible(arg1);
    ui->pixThumbnail2->setVisible(arg1);
    ui->setBtn2->setVisible(arg1);
    ui->rowSource2->setVisible(arg1);
    ui->dividerSource->setVisible(arg1);

    dApp->m_isPath2 = arg1 ;
    IniManager::instance()->setValue("WallPaper/IsPath2", dApp->m_isPath2);
    if(dApp->m_isPath2 && !dApp->m_currentPath2.isEmpty())
    {
        Q_EMIT dApp->setPlayPath2(ui->pathEdit2->text());
    }
    else
    {
        Q_EMIT dApp->setPlayPath2(ui->pathEdit->text());
    }
}

/**
 * @brief 响应界面元素「pathBtn2」点击的槽函数：文件操作
 */
void settingWindow::on_pathBtn2_clicked()
{
    QString path ;
    if(dApp->m_isNoMpvPause)
    {
        Q_EMIT dApp->setMpvpause();
        dApp->m_isNoMpvPause = false;
        InPageUi::FileRequest req;
        req.preset = InPageUi::FileRequest::Preset::WallpaperVideo;
        req.startDir = ui->pathEdit2->text();
        path = InPageUi::pickFile(this, req);

        Q_EMIT dApp->setMpvPlay();
        dApp->m_isNoMpvPause = true;
    }
    if (!path.isEmpty()) {
        ui->pathEdit2->setText(path);
        QPixmap pix = dApp->getThumbnail(path);
        if (!pix.isNull()) {
            ui->pixThumbnail2->setPixmap(pix);
        }
    }
}

/**
 * @brief 响应界面元素「pathEdit2」文本变化的槽函数
 * @param arg1 参数一
 */
void settingWindow::on_pathEdit2_textChanged(const QString &arg1)
{
    QPixmap pix = dApp->getThumbnail(arg1);
    if (!pix.isNull()) {
        ui->pixThumbnail2->setPixmap(pix);
    }
    updateSourceInfo();
}

/**
 * @brief 响应界面元素「setBtn2」点击的槽函数：文件操作，弹窗提示
 */
void settingWindow::on_setBtn2_clicked()
{
    if (!ui->pathEdit2->text().isEmpty()) {
        dApp->m_currentPath2 = ui->pathEdit2->text();
        dApp->m_currentPath2 = dApp->m_currentPath2.replace("file://", "");
        bool isUrl = dApp->m_currentPath2.startsWith("http://") || dApp->m_currentPath2.startsWith("https://");
        if (!isUrl && !QFileInfo(dApp->m_currentPath2).exists())
        {
            InPageUi::info(tr("Tips"), tr("File ") + dApp->m_currentPath2 + tr(" does not exist"));
        }
        Q_EMIT dApp->setPlayPath2(ui->pathEdit2->text());
        Q_EMIT dApp->setMpvPlay();
        dApp->m_isNoMpvPause = true;
        saveSettings();
        Q_EMIT dApp->addPaperView(dApp->m_currentPath2);
        QPixmap pix = dApp->getThumbnail(dApp->m_currentPath2);
        if (!pix.isNull()) {
            ui->pixThumbnail2->setPixmap(pix);
        }
        dApp->addLocalPaths(QStringList(dApp->m_currentPath2));
    }
}

/**
 * @brief 响应界面元素「downBtn」点击的槽函数
 */
void settingWindow::on_downBtn_clicked()
{
    showPage(Page::Online);
}


/**
 * @brief 响应界面元素「otherToolsBtn」点击的槽函数
 */
void settingWindow::on_otherToolsBtn_clicked()
{
    showPage(Page::OtherTools);
}


/**
 * @brief 响应界面元素「closeBtn」点击的槽函数：弹窗提示
 */
void settingWindow::on_closeBtn_clicked()
{
    if (InPageUi::confirm(tr("Close!!"), tr("Close the App ?")))
    {
        quitApp();
    }
}

/**
 * @brief 响应界面元素「helpBtn」点击的槽函数
 */
void settingWindow::on_helpBtn_clicked()
{
    showPage(Page::Help);
}

/**
 * @brief 构建右侧显示区页面栈与返回栏
 *
 * 原主页内容整体移入 homePage；其余页面在首次点击侧栏时懒加载进页面栈，
 * 统一显示在右侧显示区，不再创建独立弹出窗口。
 */
void settingWindow::setupPageContainer()
{
    // 1. 把内容区原有主页控件整体移入 homePage，保持原布局与间距不变
    m_homePage = new QWidget(ui->contentArea);
    m_homePage->setObjectName("homePage");
    m_homePage->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *homeLayout = new QVBoxLayout(m_homePage);
    homeLayout->setContentsMargins(0, 0, 0, 0);
    homeLayout->setSpacing(ui->contentLayout->spacing());
    while (QLayoutItem *item = ui->contentLayout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            homeLayout->addWidget(w);
            delete item;
        } else if (QLayout *l = item->layout()) {
            // item 本身就是这个子布局（QLayout 继承自 QLayoutItem），
            // addLayout 之后不能再 delete，否则会把整个子布局删掉，
            // 导致标题/副标题/隐藏与关闭按钮脱离布局并叠在一起
            homeLayout->addLayout(l);
        } else {
            // 保留原来的弹性空白项，窗口拉高时主页内容保持顶部紧凑排列
            homeLayout->addItem(item);
        }
    }

    // 2. 返回栏：非主页页面时显示在右侧显示区顶部
    m_backBar = new QWidget(ui->contentArea);
    m_backBar->setObjectName("pageBackBar");
    m_backBar->setAttribute(Qt::WA_StyledBackground, true);
    m_backBar->setFixedHeight(34);
    QHBoxLayout *barLayout = new QHBoxLayout(m_backBar);
    barLayout->setContentsMargins(0, 0, 0, 0);
    barLayout->setSpacing(8);
    m_backBtn = new QPushButton(tr("返回"), m_backBar);
    m_backBtn->setObjectName("pageBackBtn");
    m_backBtn->setProperty("variant", "ghost");
    m_backBtn->setIcon(QIcon(":/icons/chevron-left.svg"));
    m_backBtn->setIconSize(QSize(15, 15));
    m_backBtn->setCursor(Qt::PointingHandCursor);
    barLayout->addWidget(m_backBtn);
    barLayout->addStretch(1);
    m_backBar->hide();
    connect(m_backBtn, &QPushButton::clicked, this, [this]() {
        showPage(Page::Home);
    });

    // 3. 页面栈
    m_pageStack = new QStackedWidget(ui->contentArea);
    m_pageStack->setObjectName("pageStack");
    m_pageStack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_pageStack->addWidget(m_homePage);

    ui->contentLayout->addWidget(m_backBar);
    ui->contentLayout->addWidget(m_pageStack, 1);
}

/**
 * @brief 懒加载指定页面的内容控件并包装为滚动容器加入页面栈
 * @param page 页面
 * @return 页面栈中的包装控件
 */
QWidget *settingWindow::ensurePage(Page page)
{
    if (page == Page::Home) {
        return m_homePage;
    }
    const int key = static_cast<int>(page);
    if (m_pageWraps.contains(key)) {
        return m_pageWraps.value(key);
    }

    QWidget *content = nullptr;
    QSize natural;
    switch (page) {
    case Page::Local:
        if (!m_local) {
            m_local = new LocalWidget(nullptr, true);
            connect(m_local, &LocalWidget::backRequested, this, [this]() {
                showPage(Page::Home);
            });
        }
        content = m_local;
        natural = QSize(LOCALWINDOWWIDTH, LOCALWINDOWHEIGHT);
        break;
    case Page::History:
        if (!m_history) {
            m_history = new historyWidget(nullptr, true);
            connect(m_history, &historyWidget::backRequested, this, [this]() {
                showPage(Page::Home);
            });
        }
        content = m_history;
        natural = QSize(HISTORYWINDOWWIDTH, HISTORYWINDOWHEIGHT);
        break;
    case Page::Online:
        if (!m_onlineWidget) {
            m_onlineWidget = new OnlineClient(nullptr, true);
        }
        content = m_onlineWidget;
        natural = QSize(1090, 700);
        break;
    case Page::Download:
        if (!m_downloadWidget) {
            m_downloadWidget = new DownloadWidget(nullptr, true);
            connect(m_downloadWidget, &DownloadWidget::backRequested, this, [this]() {
                showPage(Page::Home);
            });
        }
        content = m_downloadWidget;
        natural = QSize(760, 340);
        break;
    case Page::OtherTools:
        if (!m_otherSet) {
            m_otherSet = new OtherSetDialog(nullptr, true);
            connect(m_otherSet, &OtherSetDialog::backRequested, this, [this]() {
                showPage(Page::Home);
            });
        }
        content = m_otherSet;
        natural = QSize(1040, 670);
        break;
    case Page::Plugin:
        if (!m_wallpaperEnginePlugin) {
            m_wallpaperEnginePlugin = new wallpaperEnginePlugin(nullptr, true);
            connect(m_wallpaperEnginePlugin, &wallpaperEnginePlugin::backRequested, this, [this]() {
                showPage(Page::Home);
            });
        }
        content = m_wallpaperEnginePlugin;
        natural = QSize(680, 380);
        break;
    case Page::MoreSettings:
        if (!m_moreSetting) {
            m_moreSetting = new MoreSetting(nullptr, true);
            connect(m_moreSetting, &MoreSetting::backRequested, this, [this]() {
                showPage(Page::Home);
            });
        }
        content = m_moreSetting;
        natural = QSize(1000, 640);
        break;
    case Page::Help:
        if (!m_helpDialog) {
            m_helpDialog = new HelpDialog(nullptr, true);
            connect(m_helpDialog, &HelpDialog::backRequested, this, [this]() {
                showPage(Page::Home);
            });
        }
        content = m_helpDialog;
        natural = QSize(600, 640);
        break;
    default:
        return m_homePage;
    }

    QWidget *wrap = wrapPage(content, natural);
    m_pageContents.insert(key, content);
    m_pageWraps.insert(key, wrap);
    m_pageStack->addWidget(wrap);
    return wrap;
}

/**
 * @brief 给嵌入的页面套上无边框滚动容器（小屏幕时出现滚动条，不挤压原版式）
 * @param content 页面内容控件
 * @param naturalSize 页面设计尺寸
 * @return 放入页面栈的包装控件
 */
QWidget *settingWindow::wrapPage(QWidget *content, const QSize &naturalSize)
{
    content->setFixedSize(naturalSize);

    QScrollArea *scroll = new QScrollArea();
    scroll->setObjectName("pageScroll");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(false);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setWidget(content);
    scroll->setAlignment(Qt::AlignCenter);
    scroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    scroll->setMinimumSize(0, 0);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));

    QWidget *wrap = new QWidget();
    wrap->setObjectName("pageWrap");
    wrap->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    QGridLayout *grid = new QGridLayout(wrap);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(0);
    // 滚动区域铺满整个包装层，内容由 QScrollArea::setAlignment 居中；
    // 屏幕不足时才会出现滚动条（AlignedCenter 仅取 sizeHint 会导致内容被裁切）
    grid->addWidget(scroll, 0, 0);
    return wrap;
}

/**
 * @brief 页面对应的侧栏按钮
 * @param page 页面
 * @return 侧栏按钮；主页返回 nullptr
 */
QPushButton *settingWindow::navButtonForPage(Page page) const
{
    switch (page) {
    case Page::Local:
        return ui->localBtn;
    case Page::History:
        return ui->history;
    case Page::Online:
        return ui->downBtn;
    case Page::Download:
        return ui->liveBtn;
    case Page::OtherTools:
        return ui->otherToolsBtn;
    case Page::Plugin:
        return ui->pluginBtn;
    case Page::MoreSettings:
        return ui->moreSettingBtn;
    case Page::Help:
        return ui->helpBtn;
    default:
        return nullptr;
    }
}

/**
 * @brief 切换右侧显示区页面
 * @param page 目标页面；再次点击当前页面对应的侧栏按钮会返回主页
 */
void settingWindow::showPage(Page page)
{
    if (!m_pageStack) {
        return;
    }
    const int requested = static_cast<int>(page);
    if (page != Page::Home && m_pageWraps.contains(requested)
            && m_pageStack->currentWidget() == m_pageWraps.value(requested)) {
        page = Page::Home;
    }

    QWidget *target = ensurePage(page);
    if (!target) {
        return;
    }

    // 高级设置每次进入都重新载入当前配置，保持与原独立窗口一致的行为
    if (page == Page::MoreSettings && m_moreSetting) {
        m_moreSetting->setData(dApp->m_moreData);
    }

    const bool home = (page == Page::Home);
    m_backBar->setVisible(!home);
    m_pageStack->setCurrentWidget(target);

    for (QPushButton *b : m_navButtons) {
        if (b) {
            b->setChecked(false);
        }
    }
    if (QPushButton *nav = navButtonForPage(page)) {
        nav->setChecked(true);
    }

    // 切到具体页面时按页面自然尺寸放大窗口；回到主页保持用户当前窗口尺寸
    applyPageWindowSize(page != Page::Home);

    if (m_parentMainWindow) {
        if (!m_parentMainWindow->isVisible()) {
            m_parentMainWindow->show();
        }
        m_parentMainWindow->raise();
        m_parentMainWindow->activateWindow();
    }
}

/**
 * @brief 按当前右侧页面适配主窗口尺寸（只放大不缩小，不再固定窗口大小）
 *
 * 主窗口允许用户拖拽边缘自由缩放；切换页面时如果窗口小于当前页面所需
 * 尺寸，则扩大到适配尺寸，否则保持用户调整后的尺寸。放大结果会夹取到
 * 屏幕可用区域，并在窗口越出屏幕时回收位置。
 * @param expandToPage 是否允许为容纳当前页面而放大窗口；false 时仅保持当前尺寸
 */
void settingWindow::applyPageWindowSize(bool expandToPage)
{
    if (!m_parentMainWindow || !m_pageStack) {
        return;
    }
    QWidget *wrap = m_pageStack->currentWidget();
    if (!wrap) {
        return;
    }

    const QSize oldSize = m_parentMainWindow->size();
    QSize target = oldSize;

    if (expandToPage) {
        const int sideW = ui->sideNav->maximumWidth();
        const QMargins cm = ui->contentLayout->contentsMargins();
        QSize natural;

        if (wrap == m_homePage) {
            natural = QSize(MAINWINDOWWIDTH - sideW - cm.left() - cm.right(),
                            MAINWINDOWHEIGHT - cm.top() - cm.bottom());
        } else {
            QWidget *content = nullptr;
            for (auto it = m_pageWraps.constBegin(); it != m_pageWraps.constEnd(); ++it) {
                if (it.value() == wrap) {
                    content = m_pageContents.value(it.key());
                    break;
                }
            }
            natural = content ? content->size() : wrap->sizeHint();
        }

        int barH = 0;
        // 窗口隐藏时 isVisible() 为 false，这里用显式隐藏状态判断返回栏是否出现
        if (m_backBar && !m_backBar->isHidden()) {
            barH = m_backBar->sizeHint().height() + ui->contentLayout->spacing();
        }

        const int width = sideW + cm.left() + cm.right() + natural.width();
        const int height = TITLEBAR_HEIGHT + cm.top() + cm.bottom() + barH + natural.height();
        const int needW = qMax(MAINWINDOWWIDTH, width);
        const int needH = qMax(MAINWINDOWHEIGHT + TITLEBAR_HEIGHT, height);

        // 只在当前窗口小于页面需求时放大，绝不缩小用户已经调整好的窗口
        target.setWidth(qMax(target.width(), needW));
        target.setHeight(qMax(target.height(), needH));

        // 自动适配尺寸不超过屏幕可用区域（用户手动拖拽不受此限制）
        if (QScreen *screen = QGuiApplication::primaryScreen()) {
            const QRect avail = screen->availableGeometry();
            target.setWidth(qMin(target.width(), qMax(800, avail.width() - 16)));
            target.setHeight(qMin(target.height(), qMax(600, avail.height() - 72)));
        }
    }

    // 不小于窗口最小尺寸（由主页布局的最小需求决定）
    const QSize minSize = m_parentMainWindow->minimumSize();
    target.setWidth(qMax(target.width(), minSize.width()));
    target.setHeight(qMax(target.height(), minSize.height()));

    if (target != oldSize) {
        // 使用 resize 而非 setFixedSize：窗口尺寸仍可由用户继续缩放
        m_parentMainWindow->resize(target);
    }

    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        const QRect avail = screen->availableGeometry();
        if (avail.isValid()) {
            // 保持左上角不动；超出屏幕时向左/上回收
            const QPoint oldPos = m_parentMainWindow->pos();
            const QSize nowSize = m_parentMainWindow->size();
            int x = oldPos.x();
            int y = oldPos.y();
            if (x + nowSize.width() > avail.right() + 1) {
                x = avail.right() + 1 - nowSize.width();
            }
            if (y + nowSize.height() > avail.bottom() + 1) {
                y = avail.bottom() + 1 - nowSize.height();
            }
            x = qMax(avail.left(), x);
            y = qMax(avail.top(), y);
            if (QPoint(x, y) != oldPos) {
                m_parentMainWindow->move(x, y);
            }
        }
    }
}
