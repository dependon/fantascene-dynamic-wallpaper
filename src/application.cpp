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


#include "application.h"
#include "runtime/presenceservice.h"

#include <QIcon>
#include <QGuiApplication>
#include <QUrl>
#include <QMutexLocker>
#include <QWindow>
#include <QDebug>
#include <QCryptographicHash>
#include <QTimer>
#include <QPainter>
#include <QProcess>
#include <QDateTime>
#include <QScreen>
#include <QDBusInterface>
#include <QDBusPendingCall>
#include <QStyleFactory>
#include <QPalette>
#include <QDir>
#include <QDirIterator>
#include <QLockFile>
#include <QTranslator>
#include <QFontDatabase>
#include <QImage>

#include "ini/inimanager.h"
#include "utils/clientutils.h"
#include <QMessageBox>
#include <QTextStream>
#include <QFile>

#include "db/dbmanager.h"

#include "setdesktop.h"

#ifndef Q_OS_WIN
#include <X11/Xlib.h>
#include <xcb/xcb.h>

#include "./utils/gxde_utils.h"

Display *display = nullptr;
xcb_connection_t *connection = nullptr;
/**
 * @brief 按进程名在 /proc 中查找进程 PID，找到后写入 foundpid
 * @param ProcName 进程名
 * @param foundpid 输出进程 ID（找到时写入）
 * @return 整数结果
 */
int find_pid_by_name1(char *ProcName, int *foundpid)
{
    DIR             *dir;
    struct dirent   *d;
    int             pid, i;
    char            *s;
    int pnlen;

    i = 0;
    foundpid[0] = 0;
    pnlen = strlen(ProcName);

    /* Open the /proc directory. */
    dir = opendir("/proc");
    if (!dir) {
        printf("cannot open /proc");
        return -1;
    }

    /* Walk through the directory. */
    while ((d = readdir(dir)) != NULL) {

        char exe [PATH_MAX + 1];
        char path[PATH_MAX + 1];
        int len;
        int namelen;

        /* See if this is a process */
        if ((pid = atoi(d->d_name)) == 0)       continue;

        snprintf(exe, sizeof(exe), "/proc/%s/exe", d->d_name);
        if ((len = readlink(exe, path, PATH_MAX)) < 0)
            continue;
        path[len] = '\0';

        /* Find ProcName */
        s = strrchr(path, '/');
        if (s == NULL) continue;
        s++;

        /* we don't need small name len */
        namelen = strlen(s);
        if (namelen < pnlen)     continue;

        if (!strncmp(ProcName, s, pnlen)) {
            /* to avoid subname like search proc tao but proc taolinke matched */
            if (s[pnlen] == ' ' || s[pnlen] == '\0') {
                foundpid[i] = pid;
                i++;
            }
        }
    }

    foundpid[i] = 0;
    closedir(dir);

    return  0;

}
#endif

/**
 * @brief 读取 /etc/os-release 中指定字段的值，并去掉首尾引号
 * @param key 字段名（如 ID、NAME、PRETTY_NAME、ID_LIKE、VERSION_ID）
 * @return 字段值，失败或不存在时返回空字符串
 */
static QString osReleaseValue(const QString &key)
{
    QFile file(QStringLiteral("/etc/os-release"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }

    const QString prefix = key + QLatin1Char('=');
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.startsWith(prefix)) {
            QString value = line.mid(prefix.size()).trimmed();
            if (value.size() >= 2 &&
                ((value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"'))) ||
                 (value.startsWith(QLatin1Char('\'')) && value.endsWith(QLatin1Char('\''))))) {
                value = value.mid(1, value.size() - 2);
            }
            return value;
        }
    }

    return QString();
}

// 按当前桌面环境设置原生桌面相关标记（原先放在 IniManager 构造中，
// 现移到 Application，避免 IniManager 依赖 dApp，便于单独做单元测试）。
static void detectDesktopEnvironment()
{
    const QString desktop = qgetenv("XDG_CURRENT_DESKTOP");
    const QString session = qgetenv("DESKTOP_SESSION");
    const QString osId = osReleaseValue(QStringLiteral("ID"));
    const QString osIdLike = osReleaseValue(QStringLiteral("ID_LIKE"));
    const QString osNameStr = osReleaseValue(QStringLiteral("NAME"));
    const QString osPretty = osReleaseValue(QStringLiteral("PRETTY_NAME"));
    qDebug() << "Detect desktop:" << desktop << "session:" << session
             << "OS:" << osId << osNameStr << osPretty;

    // GXDE 基于 Deepin，其 ID_LIKE 可能含 deepin，须优先于 Deepin/UOS 泛化判断
    if (osNameStr.contains("GXDE", Qt::CaseInsensitive) ||
            osId.contains("gxde", Qt::CaseInsensitive) ||
            desktop.contains("GXDE", Qt::CaseInsensitive)) {
        dApp->m_isGXDE = true;
        dApp->m_moreData.isShowDesktopIcon = false;
        dApp->m_moreData.isTop = false;
        return;
    }

    // Deepin / UOS 系桌面识别：
    // 不能只依赖 XDG_CURRENT_DESKTOP（开机自启时该环境变量可能尚未就绪），
    // 也不能只依赖 VERSION_ID >= 23（Deepin 20 与 UOS 的版本号更低，且写法不一）。
    // 以 /etc/os-release 为可靠依据，结合会话环境变量综合判断。
    const bool isDeepinUos =
            osId.contains("deepin", Qt::CaseInsensitive) ||
            osId.contains("uos", Qt::CaseInsensitive) ||
            osIdLike.contains("deepin", Qt::CaseInsensitive) ||
            osIdLike.contains("uos", Qt::CaseInsensitive) ||
            osNameStr.contains("deepin", Qt::CaseInsensitive) ||
            osNameStr.contains("uos", Qt::CaseInsensitive) ||
            osPretty.contains("deepin", Qt::CaseInsensitive) ||
            osPretty.contains("uos", Qt::CaseInsensitive) ||
            desktop.contains("DDE", Qt::CaseInsensitive) ||
            desktop.contains("deepin", Qt::CaseInsensitive) ||
            desktop.contains("uos", Qt::CaseInsensitive) ||
            session.contains("deepin", Qt::CaseInsensitive) ||
            session.contains("uos", Qt::CaseInsensitive);

    // m_isDDE23 复用为「是否 Deepin/UOS 系桌面」标志，供 setSpecialDesktop 等使用
    if (isDeepinUos) {
        dApp->m_isDDE23 = true;
        dApp->m_moreData.isShowDesktopIcon = false;
        dApp->m_moreData.isTop = false;
        qDebug() << "Detected Deepin/UOS desktop environment";
        return;
    }

    if (desktop.contains("GNOME", Qt::CaseInsensitive)) {
        dApp->m_moreData.isShowDesktopIcon = false;
        dApp->m_moreData.isTop = false;
    } else if (desktop.contains("UKUI", Qt::CaseInsensitive)) {
        dApp->m_isUKUI = true;
        dApp->m_moreData.isShowDesktopIcon = false;
        dApp->m_moreData.isTop = false;
    } else if (desktop.contains("Lingmo", Qt::CaseInsensitive)) {
        dApp->m_isLingMo = true;
        dApp->m_moreData.isShowDesktopIcon = false;
        dApp->m_moreData.isTop = false;
    }
}

Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)
{
    detectDesktopEnvironment();
    QString theme = IniManager::instance()->value("WallPaper/theme").toString();

    // 供 delegate / 自绘控件判断深浅主题
    qApp->setProperty("sparkDark", theme == "dark");

    // 从外部文件加载QSS样式表
    QFile styleFile;
    if (theme == "dark")
    {
        styleFile.setFileName(":/style/MainQss-DarkTheme.qss");
    }
    else
    {
        styleFile.setFileName(":/style/MainQss.qss");
    }

    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        // 处理文件无法打开的错误
        qDebug() << "no qss";
        QTextStream styleStream(&styleFile);
        QString styleSheet = styleStream.readAll();
        styleFile.close();
        qApp->setStyleSheet(styleSheet);
    }

    //加载字体
    QFontDatabase::addApplicationFont(":/font/Winter_Trendy.ttf");
    QFontDatabase::addApplicationFont(":/font/Carnevalee Freakshow.ttf");
    QFontDatabase::addApplicationFont(":/font/CHERL___.TTF");
    QFontDatabase::addApplicationFont(":/font/Doodle Gum.ttf");
    QFontDatabase::addApplicationFont(":/font/Fighting Spirit 2 bold.otf");
    QFontDatabase::addApplicationFont(":/font/Finger Printed.ttf");
    QFontDatabase::addApplicationFont(":/font/FlowerGirl-Regular.ttf");
    QFontDatabase::addApplicationFont(":/font/Galaksi.ttf");
    QFontDatabase::addApplicationFont(":/font/Moonstar.ttf");
    QFontDatabase::addApplicationFont(":/font/Pokemon Hollow.ttf");
    QFontDatabase::addApplicationFont(":/font/Pokemon Solid.ttf");
    QFontDatabase::addApplicationFont(":/font/Sawer.otf");
    QFontDatabase::addApplicationFont(":/font/SHADSER.TTF");
    QFontDatabase::addApplicationFont(":/font/spacetime-regular.ttf");
    QFontDatabase::addApplicationFont(":/font/Story Milky.ttf");
    QFontDatabase::addApplicationFont(":/font/Super Morning.ttf");
    QFontDatabase::addApplicationFont(":/font/Super Shiny.ttf");
    QFontDatabase::addApplicationFont(":/font/SuperMario256.ttf");
    QFontDatabase::addApplicationFont(":/font/Winter Half.otf");
    QFontDatabase::addApplicationFont(":/font/Winter Selfie.otf");


    this->setApplicationName(tr("fantascene-dynamic-wallpaper"));
    this->setApplicationDisplayName(tr("fantascene-dynamic-wallpaper"));

    this->setWindowIcon(QIcon(":/install/wallpaper.png"));

    m_currentScreenNum = screens().size();
    m_pplaylistTimer = new QTimer(this);
    connect(m_pplaylistTimer, &QTimer::timeout, this, [ = ] {
        if (m_isPlayList && m_playlistPath.contains(m_currentPath))
        {
            int index = m_playlistPath.indexOf(m_currentPath);
            if (index < m_playlistPath.count() - 1) {
                setWallPaper(m_playlistPath[index + 1]);
            } else {
                setWallPaper(m_playlistPath[0]);
            }
        }
    });
    m_pplaylistTimer->start(1000 * m_PlaylistTimer);

    const int removedLegacy = ClientUtils::cleanupLegacyPlaceholderThumbnails(PIC_DIR_PATH);
    if (removedLegacy > 0)
        qDebug() << "Removed legacy placeholder thumbnails:" << removedLegacy;

    setQuitOnLastWindowClosed(false);

    m_presence = new PresenceService(this);
    connect(m_presence, &PresenceService::fullscreenChanged, this, [this](bool, const QString &) {
        Q_EMIT presenceChanged();
    });
    connect(m_presence, &PresenceService::lockChanged, this, [this](bool) {
        Q_EMIT presenceChanged();
    });
    connect(m_presence, &PresenceService::sleepChanged, this, [this](bool) {
        Q_EMIT presenceChanged();
    });
    connect(m_presence, &PresenceService::batteryChanged, this, [this](bool, bool, int) {
        Q_EMIT presenceChanged();
    });
    connect(m_presence, &PresenceService::availabilityChanged, this, [this]() {
        Q_EMIT presenceChanged();
    });
    m_presence->start();
}

PresenceStatus Application::presenceStatus() const
{
    PresenceStatus status;
    if (!m_presence)
        return status;
    status.fullscreenSupported = m_presence->fullscreenSupported();
    status.fullscreenBackend = m_presence->fullscreenBackendName();
    status.fullscreenActive = m_presence->fullscreenActive();
    status.fullscreenApp = m_presence->fullscreenAppName();
    status.locked = m_presence->locked();
    status.sleeping = m_presence->sleeping();
    status.batteryDetected = m_presence->batteryDetected();
    status.onBattery = m_presence->onBattery();
    status.batteryPercent = m_presence->batteryPercent();
    return status;
}

Application::~Application()
{
#ifndef Q_OS_WIN
    if(display)
    {
        XCloseDisplay(display);
        display = nullptr;
    }
    if(connection)
    {
        xcb_disconnect(connection);
        connection = nullptr;
    }
#endif
    Q_EMIT quitApp();
}

/**
 * @brief 返回缩略图缓存目录（优先使用环境变量指定的路径）
 * @return 字符串结果，失败时返回空字符串
 */
const QString Application::thumbnailCachePath()
{
    QString cacheP = qEnvironmentVariable("XDG_CACHE_HOME");
    cacheP = cacheP.isEmpty() ? (QDir::homePath() + "/.cache") : cacheP;

    // Check specific size dir
    const QString thumbCacheP = cacheP + "/thumbnails";
    QDir().mkpath(thumbCacheP + "/normal");
    QDir().mkpath(thumbCacheP + "/large");
    QDir().mkpath(thumbCacheP + "/fail");

    return thumbCacheP;
}

/**
 * @brief 为视频文件生成缩略图并缓存，返回是否成功
 * @param path 路径
 * @return 操作成功返回 true，否则返回 false
 */
bool Application::setThumbnail(const QString &path)
{
    QUrl url;
    if (!path.contains("file://")) {
        url = QUrl::fromLocalFile(path);
    } else {
        url = QUrl(path);
    }
    const QString md5s = ClientUtils::md5Hex(url.toString(QUrl::FullyEncoded).toLocal8Bit());
    const QString thumPath = PIC_DIR_PATH + "/" + md5s + ".png";

    if (QFileInfo(thumPath).isFile()) {
        return true;
    }
    if (path.isEmpty()) {
        return false;
    }

#ifdef Q_OS_WIN
    const QString program = QCoreApplication::applicationDirPath() + "/ffmpeg.exe";
#else
    const QString program = QStringLiteral("ffmpeg");
#endif
    const QStringList args = {
        QStringLiteral("-y"),
        QStringLiteral("-i"), path,
        QStringLiteral("-ss"), QStringLiteral("00:00:00.000"),
        QStringLiteral("-vframes"), QStringLiteral("1"),
        QStringLiteral("-vf"), QStringLiteral("scale=256:144"),
        thumPath
    };
    qDebug() << program << args;
    QProcess process;
    process.start(program, args);
    if (!process.waitForStarted(5000)) {
        qWarning() << "Failed to start ffmpeg:" << process.errorString();
        return false;
    }
    if (!process.waitForFinished(10000)) {
        process.kill();
        process.waitForFinished(1000);
        qWarning() << "ffmpeg timed out while generating thumbnail for" << path;
        return false;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        qWarning() << "ffmpeg failed to generate thumbnail:" << process.readAllStandardError();
        return false;
    }
    return QFileInfo(thumPath).isFile();
}

/**
 * @brief 设置播放列表自动切换间隔（秒）
 * @param s 秒数
 */
void Application::setPlayListTimer(int s)
{
    m_PlaylistTimer = s; //s
    if (m_PlaylistTimer < 10) {
        m_PlaylistTimer = 600;
    }
    m_pplaylistTimer->start(1000 * m_PlaylistTimer);
}

/**
 * @brief 设置是否启用播放列表模式
 * @param bRet 是否启用
 */
void Application::setisPlayList(bool bRet)
{
    m_isPlayList = bRet;
}

/**
 * @brief 调用 gsettings 设置 MATE 桌面壁纸路径（使用参数列表，避免 shell 拼接）
 * @param value 壁纸路径
 */
static void runGsettingsSet(const QString &value)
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
 * @brief 去掉 gsettings get 输出外层的引号
 * @param value 原始输出
 * @return 去除引号后的字符串
 */
static QString stripShellQuotes(QString value)
{
    value = value.trimmed();
    if (value.size() >= 2 &&
            ((value.startsWith(QLatin1Char('\'')) && value.endsWith(QLatin1Char('\''))) ||
             (value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"'))))) {
        value = value.mid(1, value.size() - 2);
    }
    return value;
}

/**
 * @brief 根据当前桌面环境配置壁纸显示方式
 */
void Application::setSpecialDesktop()
{
#ifndef Q_OS_WIN
    QString currentDir =  QCoreApplication::applicationDirPath();
    QString toumingCurr = currentDir+"/touming.png";
    if(!dApp->m_moreData.isShowDesktopIcon && !dApp->m_moreData.isTop )
    {
        if(dApp->m_isUKUI)
        {
            m_UKUICurrentWallpaper = "";
            QString currentWallpaper1;
            QString currentWallpaper2;
            QProcess getProcess;
            getProcess.start(QStringLiteral("gsettings"),
                             QStringList() << QStringLiteral("get")
                                           << QStringLiteral("org.mate.background")
                                           << QStringLiteral("picture-filename"));
            if (getProcess.waitForStarted(2000) && getProcess.waitForFinished(3000)) {
                currentWallpaper1 = stripShellQuotes(QString::fromLocal8Bit(getProcess.readAllStandardOutput()));
            } else {
                getProcess.kill();
                getProcess.waitForFinished(1000);
            }
            currentWallpaper2 = QString::fromLocal8Bit(getProcess.readAllStandardError()).trimmed();

            if(!currentWallpaper1.isEmpty())
            {
                m_UKUICurrentWallpaper = currentWallpaper1;
            }
            else if (!currentWallpaper2.isEmpty())
            {
                m_UKUICurrentWallpaper = currentWallpaper2;
            }

           if(QFile::exists("/usr/share/fantascene-dynamic-wallpaper/normal/touming.png"))
           {
               runGsettingsSet(QStringLiteral("/usr/share/fantascene-dynamic-wallpaper/normal/touming.png"));
           }
           else if(QFile::exists(toumingCurr))
           {
               runGsettingsSet(toumingCurr);
           }
           else
           {
               runGsettingsSet(QString());
               runGsettingsSet(QStringLiteral("none"));
           }
        }
        else if(dApp->m_isGXDE)
        {
            QDBusInterface iface("com.deepin.dde.desktop",
                                 "/com/deepin/dde/desktop",
                                 "com.deepin.dde.desktop",
                                 QDBusConnection::sessionBus());
            iface.asyncCall("EnableBackground", false);
            //设置desktop透明
            char str[12] = "dde-desktop";
            int pid_t[128];
            find_pid_by_name1(str, pid_t);
            int pid = pid_t[0];
            Display *display = XOpenDisplay(0);
            X11MatchingPid match( pid);
            const std::list<Window> &result = match.result();
            for (Window id : result) {
                QWindow *window = QWindow::fromWinId((unsigned long)id);
                if (window != nullptr) {
                    window->setOpacity(0.99);
                    window->raise();
                }
                if (!m_screenWid.contains(id)) {
                    m_screenWid.push_back(id);
                }
            }

            // 针对GXDE-Wlcom不做deepin-kwin --replace
            // 否则GXDE-Wlcom的XWayland会被KWin接管，导致XWayland程序不显示
            // Closes: #IK9JEQ
            //直接屏蔽掉deepin-kwin --replace &，现在已经不清楚是否还有用处
//            if (!Utils::GXDE::IsGXWM()) {
//                QTimer::singleShot(500, []() {
//                    system("deepin-kwin --replace &");
//                });
//            }


        }
        else if(dApp->m_isLingMo)
        {
            QDBusInterface iface("com.lingmo.Settings",
                                 "/Theme",
                                 "com.lingmo.Theme",
                                 QDBusConnection::sessionBus());
            iface.asyncCall("setBackgroundVisible", false);
        }
        else if(dApp->m_isDDE23)
        {
            // 检测 dde-desktop 进程是否在运行中
            bool findDDe = false;
            int findCount = 0;
            while(!findDDe)
            {
                QProcess process;
                process.start("pgrep", QStringList() << "-x" << "dde-desktop");
                if (!process.waitForFinished(2000)) {
                    process.kill();
                    process.waitForFinished(1000);
                }
                QByteArray result = process.readAllStandardOutput();

                if (result.isEmpty() && m_screenDesktopWid.isEmpty())
                {
                    qDebug() << "dde-desktop no find ,wait 1s continue find";
                    QThread::sleep(1);
                    findCount++;
                }
                else
                {
                    findDDe = true;
                }
                if(findCount > 5 )
                {
                    findDDe = true;
                }
            }
            //设置默认不屏蔽插件
            QStringList arguments;
            arguments << "--set" << "-a" << "org.deepin.dde.file-manager" << "-r" << "org.deepin.dde.file-manager.plugins" << "-k" << "desktop.blackList" << "-v" << "[]";
            QProcess process;
            process.start("dde-dconfig", arguments);
            if (!process.waitForFinished(5000)) {
                process.kill();
                process.waitForFinished(1000);
            }


            //dde21旧
            QDBusInterface iface("com.deepin.daemon.Appearance",
                                 "/com/deepin/daemon/Appearance",
                                 "com.deepin.daemon.Appearance",
                                 QDBusConnection::sessionBus());

            //dde25更新了接口
            QDBusInterface iface2("org.deepin.dde.Appearance1",
                                 "/org/deepin/dde/Appearance1",
                                 "org.deepin.dde.Appearance1",
                                 QDBusConnection::sessionBus());
            QString toumingPath;
            if(QFile::exists("/usr/share/fantascene-dynamic-wallpaper/normal/touming.png"))
            {
                toumingPath = QStringLiteral("/usr/share/fantascene-dynamic-wallpaper/normal/touming.png");
            }
            else if(QFile::exists("/usr/share/fantascene-dynamic-wallpaper/normal/deepin/touming.png"))
            {
                toumingPath = QStringLiteral("/usr/share/fantascene-dynamic-wallpaper/normal/deepin/touming.png");
            }
            else if(QFile::exists(toumingCurr))
            {
                toumingPath = toumingCurr;
            }
            if (!toumingPath.isEmpty()) {
                iface.asyncCall("SetCurrentWorkspaceBackground", toumingPath);
                iface2.asyncCall("SetCurrentWorkspaceBackground", toumingPath);
                // 开机自启时 Appearance / dde-desktop 服务可能尚未就绪，
                // 延迟再设一次，避免首次设置静默失败导致没有壁纸
                QTimer::singleShot(2000, [toumingPath]() {
                    QDBusInterface deferredIface("com.deepin.daemon.Appearance",
                                                 "/com/deepin/daemon/Appearance",
                                                 "com.deepin.daemon.Appearance",
                                                 QDBusConnection::sessionBus());
                    QDBusInterface deferredIface2("org.deepin.dde.Appearance1",
                                                  "/org/deepin/dde/Appearance1",
                                                  "org.deepin.dde.Appearance1",
                                                  QDBusConnection::sessionBus());
                    deferredIface.asyncCall("SetCurrentWorkspaceBackground", toumingPath);
                    deferredIface2.asyncCall("SetCurrentWorkspaceBackground", toumingPath);
                });
            }
// #if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
//             dApp->m_startDesktop  = QThread::create([ = ]()
//             {
//                 QStringList argumentsGet;
//                 argumentsGet << "--get" << "-a" << "org.deepin.dde.file-manager" << "-r" << "org.deepin.dde.file-manager.plugins" << "-k" << "desktop.blackList";
//                 QProcess processGet;
//                 processGet.start("dde-dconfig", argumentsGet);
//                 if(processGet.waitForFinished(-1))
//                 {
//                     QByteArray result = processGet.readAllStandardOutput();
//                     QString output(result);
//                     if(output.contains( "desktop.blackList"))
//                     {
//                         return ;
//                     }
//                     QByteArray resultError = processGet.readAllStandardError();
//                     QString outputError(resultError);
//                     if(outputError.contains( "desktop.blackList"))
//                     {
//                         return ;
//                     }

//                 }

//                 QStringList arguments;
//                 arguments << "--set" << "-a" << "org.deepin.dde.file-manager" << "-r" << "org.deepin.dde.file-manager.plugins" << "-k" << "desktop.blackList" << "-v" << "[\"ddplugin-background\"]";

//                 QProcess process;
//                 process.start("dde-dconfig", arguments);
//                 process.waitForFinished(-1);
//                 QProcess::execute("killall dde-desktop");

//                 QProcess pro;
//                 QString strPath = QString("dde-desktop");
//                 qDebug()<<"dde no background start!";
//                 pro.startDetached(strPath);
//             });
//             dApp->m_startDesktop->start();
// #endif
        }
    }
    else
    {
        //kylin os quit!
        if(dApp->m_isUKUI)
        {
            if(!m_UKUICurrentWallpaper.isEmpty())
            {
                runGsettingsSet(stripShellQuotes(m_UKUICurrentWallpaper));
            }
            else
            {
                runGsettingsSet(QString());
            }
        }
    }
#endif
}

/**
 * @brief 生成带文字水印的缩略图
 * @param path 路径
 * @return 图片对象
 */
const QPixmap Application::getThumbnailText(const QString &path)
{
    QString text;
    if (path.isEmpty()) {
        text = "ERROR!!";
    } else if (QFileInfo(path).isFile()) {
        text = QFileInfo(path).completeBaseName();
    } else {
        text = path;
    }
    // v2 占位缩略图：中性浅灰底 + 13px 灰字（原为白底大号红字，观感差）
    QImage image(256, 144, QImage::Format_RGB32);
    image.fill(QColor("#E9EEF6"));

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    QFont font;
    font.setPixelSize(13);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(QColor("#7A8597"));

    QFontMetrics fm(font);
    QString shown = fm.elidedText(text, Qt::ElideMiddle, 216);
    painter.drawText(QRect(20, 0, 216, 144), Qt::AlignCenter, shown);

    return QPixmap::fromImage(image);
}

/**
 * @brief 向本地壁纸路径列表添加路径（去重）
 * @param strList 字符串列表
 * @return 操作成功返回 true，否则返回 false
 */
bool Application::addLocalPaths(QStringList strList)
{
    bool bRet =false;
    QList< WallpaperData >listData;
    for(QString path : strList)
    {
        if(!m_allPath.contains(path))
        {
            WallpaperData data;
            data.path = path;
            data.name = QFileInfo(path).completeBaseName();
            listData << data;
            m_allPath.push_back(path);
        }
    }
    if(listData.size()>0)
    {
        bRet = DBManager::instance()->addDatas(listData);
    }
    return bRet;

}

/**
 * @brief 从本地壁纸路径列表移除路径
 * @param strList 字符串列表
 * @return 操作成功返回 true，否则返回 false
 */
bool Application::removeLocalPaths(QStringList strList)
{
    for(QString str : strList)
    {
        m_allPath.removeOne(str);
    }
    return DBManager::instance()->deleteLocalPaths(strList);
}

/**
 * @brief 清空本地壁纸路径列表
 * @return 操作成功返回 true，否则返回 false
 */
bool Application::clearLocalPaths()
{
    m_allPath.clear();
    return DBManager::instance()->clearLocalPaths();
}

/**
 * @brief 向播放列表路径集合添加路径
 * @param strList 字符串列表
 * @return 操作成功返回 true，否则返回 false
 */
bool Application::addPlayListaths(QStringList strList)
{
    QStringList  addlist;
    for (QString str : strList)
    {
        if(!m_playlistPath.contains(str))
        {
            m_playlistPath.push_back(str);
            addlist << str;
        }
    }
    return DBManager::instance()->addPlayList(addlist);
}

/**
 * @brief 从播放列表路径集合移除路径
 * @param strList 字符串列表
 * @return 操作成功返回 true，否则返回 false
 */
bool Application::removePlayListPaths(QStringList strList)
{
    for(QString str : strList)
    {
        m_playlistPath.removeOne(str);
    }
    return DBManager::instance()->deletePlayList(strList);
}

/**
 * @brief 清空播放列表路径集合
 * @return 操作成功返回 true，否则返回 false
 */
bool Application::clearPlayListPaths()
{
    m_playlistPath.clear();
    return DBManager::instance()->clearPlayList();
}


/**
 * @brief 检测当前桌面环境与显示服务器类型（X11/Wayland）
 */
void Application::CheckSystem()
{
#if !defined(Q_OS_WIN)
    // 桌面窗口枚举属于 X11 逻辑；Wayland LayerShell 会话没有 X11 桌面窗口，
    // 纯 Wayland（无 XWayland）下 XOpenDisplay 返回空，继续调用会直接崩溃。
    if (QGuiApplication::platformName() != QLatin1String("xcb")) {
        return;
    }
    //add one no wallpaper delay
    std::vector<WindowInfo>  list = getAllDesktopWindows();
    if(list.size() <= 0 )
    {
        QThread::sleep(2);
        list = getAllDesktopWindows();
        if(list.size() <= 0 )
        {
            QThread::sleep(2);
            list = getAllDesktopWindows();
        }
    }
    if(list.size()>0)
    {
        for(WindowInfo info : list)
        {
            if(m_currentDesktopName.length() == 0)
            {
                m_currentDesktopName = info.name.c_str();
            }
            else if ( m_currentDesktopName.length() < info.name.length())
            {
                m_currentDesktopName = info.name.c_str();
            }
            QWindow *window = QWindow::fromWinId(info.wid);
            if (window != nullptr) {
                window->setOpacity(0.99);
            }
            if (!m_screenDesktopWid.contains(info.wid)) {
                m_screenDesktopWid.push_back(info.wid);
            }
        }
    }
    else
    {
        qDebug()<< QDateTime::currentMSecsSinceEpoch();
        QStringList DesktopList;
        DesktopList << "peony-qt-desktop";
        DesktopList << "dde-desktop";
        DesktopList << "nautilus-desktop";
        DesktopList << "yoyo-desktop";
        DesktopList << "cutefish-desktop";
        DesktopList << "plasmashell";
        DesktopList << "pcmanfm-qt";
        DesktopList << "caja";
        DesktopList << "xfdesktop";
        for(QString desktopStr : DesktopList)
        {
            int pid_t[128];
            find_pid_by_name1(desktopStr.toLatin1().data(), pid_t);
            int pid = pid_t[0];
            if(pid > 0)
            {
                if(desktopStr.contains("nautilus-desktop"))
                {
                    //存在,使用默认桌面,初始化参数改变,如果后续修改,依配置文件为准
                    m_moreData.isShowDesktopIcon = false ;
                    m_moreData.isTop = false ;
                }
                m_currentDesktopName = desktopStr;

                X11MatchingPid match( pid);
                const std::list<unsigned long> &result = match.result();
                for (unsigned long id : result) {
                    QWindow *window = QWindow::fromWinId(id);
                    if (window != nullptr) {
                        window->setOpacity(0.99);
                    }
                    if (!m_screenDesktopWid.contains(id)) {
                        m_screenDesktopWid.push_back(id);
                    }
                }
            }
        }
        qDebug()<< QDateTime::currentMSecsSinceEpoch();
    }
#endif
}

/**
 * @brief 调整指定进程窗口的透明度
 * @param opacity 不透明度
 */
void Application::changePidOpacity( const double &opacity)
{
    if(m_screenDesktopWid.size()>0)
    {
        m_moreData.m_DesktopTransparency = opacity;
        for (unsigned long id : m_screenDesktopWid) {
            QWindow *window = QWindow::fromWinId(id);
            if (window != nullptr) {
                window->setOpacity(opacity);
            }
        }
        return ;
    }
}

/**
 * @brief 调整本程序窗口的透明度
 * @param opacity 不透明度
 */
void Application::changeMeOpacity(const double &opacity)
{
    if(m_screenDesktopWid.size()>0)
    {
        m_moreData.m_WallpaperTransparency = opacity;
        for (unsigned long id : m_screenWid) {
            QWindow *window = QWindow::fromWinId(id);
            if (window != nullptr) {
                window->setOpacity(opacity);
            }
        }
        return ;
    }

}

/**
 * @brief 将 QStringList 转换为去重集合
 * @param list 列表
 * @return 字符串结果，失败时返回空字符串
 */
QSet<QString> Application::convertQStringListToSet(const QStringList &list) {
    QSet<QString> set;
    for (const QString &str: list) {
        set.insert(str);
    }
    return set;
}

#ifndef Q_OS_WIN
xcb_connection_t *Application::getXcb_connection_t()
{
    if(!connection)
    {
        connection = xcb_connect(NULL, NULL);
    }
    return connection;
}

void *Application::getDisplay()
{
    if(!display)
    {
        display = XOpenDisplay(NULL);
    }
    return display;
}
#endif

/**
 * @brief 设置应用主题色并持久化
 * @param strColor 颜色字符串
 */
void Application::setAppColor(const QString &strColor)
{
    // 设置文本颜色为红色
    QPalette palette = qApp->palette();

    if(strColor.contains("default"))
    {
        palette.setColor(QPalette::Text, Qt::darkGray);
    }
    else if (strColor.contains("white"))
    {
        palette.setColor(QPalette::Text, Qt::white);
    }
    else if (strColor.contains("black"))
    {
        palette.setColor(QPalette::Text, Qt::black);
    }
    else if (strColor.contains("darkGray"))
    {
        palette.setColor(QPalette::Text, Qt::darkGray);
    }
    else if (strColor.contains("gray"))
    {
        palette.setColor(QPalette::Text, Qt::gray);
    }
    else if (strColor.contains("lightGray"))
    {
        palette.setColor(QPalette::Text, Qt::lightGray);
    }
    else if (strColor.contains("red"))
    {
        palette.setColor(QPalette::Text, Qt::red);
    }
    else if (strColor.contains("green"))
    {
        palette.setColor(QPalette::Text, Qt::green);
    }
    else if (strColor.contains("blue"))
    {
        palette.setColor(QPalette::Text, Qt::blue);
    }
    else if (strColor.contains("cyan"))
    {
        palette.setColor(QPalette::Text, Qt::cyan);
    }
    else if (strColor.contains("magenta"))
    {
        palette.setColor(QPalette::Text, Qt::magenta);
    }
    else if (strColor.contains("yellow"))
    {
        palette.setColor(QPalette::Text, Qt::yellow);
    }
    else if (strColor.contains("darkRed"))
    {
        palette.setColor(QPalette::Text, Qt::darkRed);
    }
    else if (strColor.contains("darkGreen"))
    {
        palette.setColor(QPalette::Text, Qt::darkGreen);
    }
    else if (strColor.contains("darkBlue"))
    {
        palette.setColor(QPalette::Text, Qt::darkBlue);
    }
    else if (strColor.contains("darkCyan"))
    {
        palette.setColor(QPalette::Text, Qt::darkCyan);
    }
    else if (strColor.contains("darkMagenta"))
    {
        palette.setColor(QPalette::Text, Qt::darkMagenta);
    }
    else if (strColor.contains("darkYellow"))
    {
        palette.setColor(QPalette::Text, Qt::darkYellow);
    }
    else if (strColor.contains("transparent"))
    {
        palette.setColor(QPalette::Text, QColor(0, 0, 0, 0));
    }

    qApp->setPalette(palette);
}

/**
 * @brief 加载系统安装目录下的翻译文件
 * @param path 路径
 */
QString Application::resolveTranslationPath(const QString &code)
{
    const QString appTransPath = QApplication::applicationDirPath() + QStringLiteral("/translations");
    const QDir appTransDir(appTransPath);
    if (appTransDir.exists()) {
        QStringList filters;
        if (code.isEmpty()) {
            filters << QStringLiteral("*.qm");
        } else {
            filters << QStringLiteral("*_%1.qm").arg(code) << QStringLiteral("%1.qm").arg(code);
        }
        if (!appTransDir.entryList(filters, QDir::Files).isEmpty()) {
            return appTransPath;
        }
    }
    return QStringLiteral(TRANSALTION_PATH);
}

void Application::load_translation_sys_files(const QString path)
{
    m_moreData.language = QLocale::system().name();
    load_translation_files(path,QLocale::system().name());
}

/**
 * @brief 从指定目录加载翻译文件
 * @param path 路径
 * @param code 错误码
 */
void Application::load_translation_files(const QString path, const QString code)
{
    QDir dir(path);
    qDebug()<<"event: "<<code;
    if (dir.exists())
    {
        QDirIterator qmIt(path, QStringList() << QString("*%1.qm").arg(code), QDir::Files);
        while (qmIt.hasNext())
        {
            qmIt.next();
            QFileInfo finfo = qmIt.fileInfo();
            QString tr_path = finfo.absolutePath();
            QString tr_file = finfo.baseName();
            if(m_translator)
            {
                qApp->removeTranslator(m_translator);
                delete m_translator;
                m_translator = nullptr;
            }
            m_translator = new QTranslator;

            if (!m_translator->load(tr_file,tr_path)) {
                qWarning() << "Failed to load " + tr_path, + "/" + tr_file + " ,fallback to default!";
            }
            if (!qApp->installTranslator(m_translator)) {
                qWarning() << "Failed to install translation!";
            }
        }
    }
}

/**
 * @brief 获取视频缩略图，必要时生成
 * @param path 路径
 * @return 图片对象
 */
const QPixmap Application::getThumbnail(const QString &path)
{
    QMutexLocker locker(&mutex);
    QFileInfo info(path);
    //mkdir PIC_DIR_PATH
    QDir dir(PIC_DIR_PATH);
    if (!dir.exists()) {
        QDir dir;
        dir.mkdir(PIC_DIR_PATH);
    }

    const QString cacheP = thumbnailCachePath();
    QUrl url;
    if (!path.contains("file://")) {
        url = QUrl::fromLocalFile(path);
    } else {
        url = QUrl(path);
    }

    QPixmap  wallPix(QFileInfo(path).path() + "/" + "preview.jpg");
    if (!wallPix.isNull()) {
        return wallPix.scaled(256, 144);
    }
    const QString md5s = ClientUtils::md5Hex(url.toString(QUrl::FullyEncoded).toLocal8Bit());
    const QString encodePath = cacheP + "/large/" + md5s + ".png";

    const QString thumPath = PIC_DIR_PATH + "/" + md5s + ".png";
    if (QFileInfo(thumPath).exists()) {
        QPixmap  a(thumPath);
        if (!a.isNull()) {
            return  a;
        }
    }
    if (QFileInfo(encodePath).exists()) {
        QPixmap  a(encodePath);
        if (!a.isNull()) {
            a.save(thumPath);
            return  a;
        }

    }
    if (QFileInfo(path).exists()) {
        qDebug() << "Fail-thumbnail exist, won't regenerate: " ;
        setThumbnail(path);
        QPixmap  a(thumPath);
        if (a.isNull()) {
            a = getThumbnailText(path);
            //a.save(thumPath);
        }
        return a;
    }
    QPixmap  tmpA = getThumbnailText(path);
    //tmpA.save(thumPath);
    return tmpA;
}

/**
 * @brief 清除并重新生成缩略图缓存
 * @param path 路径
 * @return 图片对象
 */
const QPixmap Application::reloadThumbnail(const QString &path)
{
    QFileInfo info(path);
    //mkdir PIC_DIR_PATH
    QDir dir(PIC_DIR_PATH);
    if (!dir.exists()) {
        QDir dir;
        dir.mkdir(PIC_DIR_PATH);
    }

    const QString cacheP = thumbnailCachePath();
    QUrl url;
    if (!path.contains("file://")) {
        url = QUrl::fromLocalFile(path);
    } else {
        url = QUrl(path);
    }
    const QString md5s = ClientUtils::md5Hex(url.toString(QUrl::FullyEncoded).toLocal8Bit());
    const QString thumPath = PIC_DIR_PATH + "/" + md5s + ".png";
    QFileInfo thumbInfo(thumPath);
    if (thumbInfo.exists())
    {
        QFile::remove(thumPath);
    }
    return getThumbnail(path);
}

/**
 * @brief 按新路径生成缩略图并更新缓存
 * @param path 路径
 * @param thumbnailPath 缩略图路径
 * @return 图片对象
 */
const QPixmap Application::setNewThumbnail(const QString &path, const QString &thumbnailPath)
{
    QMutexLocker locker(&mutex);
    QPixmap pix(thumbnailPath);
    QPixmap pixRe;
    if (!pix.isNull())
    {
        pixRe = pix.scaled(256, 144);
        QUrl url;
        if (!path.contains("file://")) {
            url = QUrl::fromLocalFile(path);
        } else {
            url = QUrl(path);
        }
        const QString md5s = ClientUtils::md5Hex(url.toString(QUrl::FullyEncoded).toLocal8Bit());
        const QString thumPath = PIC_DIR_PATH + "/" + md5s + ".png";
        QFileInfo thumbInfo(thumPath);
        if (thumbInfo.exists())
        {
            QFile::remove(thumPath);
        }
        pixRe.save(thumPath);

    }
    return pixRe;
}

/**
 * @brief 返回指定视频对应的缩略图文件路径
 * @param path 路径
 * @return 字符串结果，失败时返回空字符串
 */
QString Application::getThumbnailPath(const QString &path)
{
    QMutexLocker locker(&mutex);
    QFileInfo info(path);
    //mkdir PIC_DIR_PATH
    QDir dir(PIC_DIR_PATH);
    if (!dir.exists()) {
        QDir dir;
        dir.mkdir(PIC_DIR_PATH);
    }

    const QString cacheP = thumbnailCachePath();
    QUrl url;
    if (!path.contains("file://")) {
        url = QUrl::fromLocalFile(path);
    } else {
        url = QUrl(path);
    }

    QPixmap  wallPix(QFileInfo(path).path() + "/" + "preview.jpg");
    if (!wallPix.isNull()) {
        return QFileInfo(path).path() + "/" + "preview.jpg";
    }
    else
    {
        const QString md5s = ClientUtils::md5Hex(url.toString(QUrl::FullyEncoded).toLocal8Bit());
        const QString thumPath = PIC_DIR_PATH + "/" + md5s + ".png";
        return  thumPath;
    }
}

/**
 * @brief 设置桌面背景透明模式
 */
void Application::setDesktopTransparent()
{
//    //dbus开启壁纸透明
//    system("qdbus --literal com.deepin.dde.desktop /com/deepin/dde/desktop com.deepin.dde.desktop.EnableBackground false");
//    //设置desktop透明
//    char str[12] = "dde-desktop";
//    int pid_t[128];
//    find_pid_by_name1(str, pid_t);
//    int pid = pid_t[0];
//    Display *display = XOpenDisplay(0);
//    WindowsMatchingPid match(display, XDefaultRootWindow(display), pid);
//    const list<Window> &result = match.result();
//    for (Window id : result) {
//        QWindow *window = QWindow::fromWinId((unsigned long)id);
//        if (window != nullptr) {
//            window->setOpacity(0.99);
//        }
//        if (!m_screenWid.contains(id)) {
//            m_screenWid.push_back(id);
//        }
//    }
}
