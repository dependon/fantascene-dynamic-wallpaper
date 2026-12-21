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
#include <malloc.h>

#include "loadTranslation.h"
#include "application.h"
#include "wallpaper.h"
#include "dbuswallpaperservice.h"
#include "settingwindow.h"
#include "utils/inpageui.h"
#include "utils/customtitlebar.h"
#ifdef HAVE_LAYER_SHELL_QT
#include "utils/wayland_utils.h"
#endif

#include <QObject>
#include <QMainWindow>
#include <QProcess>
#include <QThread>
#include <QLockFile>
#include <QDBusInterface>
#include <QDBusPendingCall>

#include <QDebug>
#include <QCoreApplication>
#include <QFile>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QScreen>
#include <QTextStream>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QMutex>
#include <QDate>


/* instance lock path */
#define INSTANCE_LOCK_PATH ".cache/fantascene"

/* instance lock name */
#define INSTANCE_LOCK "single"

#include <QHostAddress>

/**
 * @brief 自定义 Qt 日志处理器：将日志写入应用缓存目录并按时间命名
 * @param type 类型
 * @param context 上下文
 * @param msg 消息
 */
void customMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    Q_UNUSED(context)
    QString txt;
    QString timestampS = QDateTime::currentDateTime().toString("yyyy_MM_dd_HH:mm:ss");
    switch (type) {
    case QtDebugMsg:
        txt = timestampS + QString(" Debug: %1").arg(msg);
        break;
    case QtInfoMsg:
        txt = timestampS + QString(" Info: %1").arg(msg);
        break;
    case QtWarningMsg:
        txt = timestampS + QString(" Warning: %1").arg(msg);
        break;
    case QtCriticalMsg:
        txt = timestampS + QString(" Critical: %1").arg(msg);
        break;
    case QtFatalMsg:
        txt = timestampS + QString(" Fatal: %1").arg(msg);
        break;
    }

    QString timestamp = QDateTime::currentDateTime().toString("yyyy_MM_dd");
#ifdef Q_OS_LINUX
    QString logFolder = QDir::homePath() + "/"+INSTANCE_LOCK_PATH +"/log";
    QString logFileName = QString("%1/log/log_%2.txt").arg(QDir::homePath() + "/"+INSTANCE_LOCK_PATH ).arg(timestamp);
#else
    QString logFolder = "log";
    QString logFileName = QString("%1/log/log_%2.txt").arg(QCoreApplication::applicationDirPath()).arg(timestamp);
#endif

    // 日志器可能被多个线程同时调用：加锁并缓存目录准备/清理状态，
    // 避免每条日志都 mkpath、扫描目录与删除旧文件
    static QMutex logMutex;
    QMutexLocker locker(&logMutex);
    static QString preparedFolder;
    static QDate lastCleanupDate;
    if (preparedFolder != logFolder) {
        QDir().mkpath(logFolder);
        preparedFolder = logFolder;
        lastCleanupDate = QDate();
    }

    {
        QFile outFile(logFileName);
        if (outFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            QTextStream textStream(&outFile);
            textStream << txt << '\n';
        }
    }

    // 删除10天前的日志文件（每个自然日只扫描一次）
    if (lastCleanupDate != QDate::currentDate()) {
        lastCleanupDate = QDate::currentDate();
        QDir logDir(logFolder);
        logDir.setNameFilters(QStringList() << "log_*.txt");
        const QFileInfoList fileList = logDir.entryInfoList();
        const QDateTime now = QDateTime::currentDateTime();
        for (const QFileInfo &fileInfo : fileList) {
            if (fileInfo.lastModified().daysTo(now) > 10) {
                QFile::remove(fileInfo.absoluteFilePath());
            }
        }
    }
}

/**
 * @brief 应用入口：初始化平台插件、翻译、单实例锁与窗口
 * @param argc 命令行参数个数
 * @param argv 命令行参数数组
 * @return 整数结果
 */
int main(int argc, char *argv[])
{

#ifdef Q_OS_LINUX
#ifdef HAVE_LAYER_SHELL_QT
    const bool nativeWaylandSession =
        qEnvironmentVariable("XDG_SESSION_TYPE") == QLatin1String("wayland")
        || !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY");

    // Older desktop files always appended "--platform xcb".  That overrides
    // QT_QPA_PLATFORM during QApplication construction and forces a Wayland
    // session through XWayland, bypassing the layer-shell backend.  Keep an
    // explicit QT_QPA_PLATFORM=xcb as the supported opt-out, but migrate the
    // obsolete launcher argument in-place so existing autostart copies work.
    if (nativeWaylandSession &&
            qgetenv("QT_QPA_PLATFORM") != QByteArrayLiteral("xcb")) {
        for (int i = 1; i + 1 < argc; ++i) {
            const QByteArray option(argv[i]);
            if ((option == QByteArrayLiteral("--platform") ||
                    option == QByteArrayLiteral("-platform")) &&
                    QByteArray(argv[i + 1]) == QByteArrayLiteral("xcb")) {
                for (int j = i; j + 2 < argc; ++j) {
                    argv[j] = argv[j + 2];
                }
                argc -= 2;
                argv[argc] = nullptr;
                --i;
            }
        }
    }

    const QByteArray requestedPlatform = qgetenv("QT_QPA_PLATFORM");
    const bool platformAllowsWayland = requestedPlatform.isEmpty()
        || requestedPlatform.contains("wayland");
    const bool waylandSession = platformAllowsWayland
        && (requestedPlatform.startsWith("wayland") || nativeWaylandSession);

    // Enforce Wayland platform under Wayland so LayerShell sets correctly.
    if (waylandSession) {
        qputenv("QT_QPA_PLATFORM", "wayland");
    } else if (requestedPlatform.isEmpty()) {
        qputenv("QT_QPA_PLATFORM", "xcb");
    }
#else
    // Qt 5 builds retain the established X11 backend.
    // While Qt6 builds gain LayerShellQt6 support (I have to pick one from
    // LayerShellQt5 and LayerShellQt6 because those two are conflict on Debian)
    qputenv("QT_QPA_PLATFORM", "xcb");
#endif
    mallopt(M_ARENA_MAX, 1);
#endif
    Application a(argc, argv);
    a.setApplicationVersion(QStringLiteral("2.1.7"));

    bool layerShellUnavailable = false;
#ifdef HAVE_LAYER_SHELL_QT
    if (QGuiApplication::platformName() == QLatin1String("wayland")) {
        Utils::LayerShell::DetectLayerShellSupport();
        layerShellUnavailable = !Utils::LayerShell::IsLayerShellAvailable();
    }
#endif
#ifndef QT_DEBUG
    // 安装自定义的消息处理程序
    qInstallMessageHandler(customMessageHandler);
#endif
    qDebug()<<"start " <<QGuiApplication::platformName();

    qDebug()<< QApplication::applicationDirPath();
    a.load_translation_sys_files(Application::resolveTranslationPath(QLocale::system().name()));

    setlocale(LC_NUMERIC, "C");

    /*
     * Check if there are multiple instances
     * If there are multiple instances, exit now.
    */
#ifdef Q_OS_WIN
    const QString lock = QApplication::applicationDirPath() + "/"+INSTANCE_LOCK;
#else
    const QString lock = QDir::homePath() + "/" + INSTANCE_LOCK_PATH + INSTANCE_LOCK;
#endif
    QLockFile lockFile(lock);

    if (!lockFile.tryLock(300))
    {
        qDebug() << "The application is already running!";
        QDBusInterface iface("com.deepin.dde.fantascene",
                             "/com/deepin/dde/fantascene",
                             "com.deepin.dde.fantascene",
                             QDBusConnection::sessionBus());
        iface.asyncCall("activeWindow");
        return 0;
    }

    QMainWindow *mainwindw = new QMainWindow();
    settingWindow *window = new settingWindow(mainwindw, mainwindw);
    mainwindw->setCentralWidget(window);
    mainwindw->setWindowTitle(QObject::tr("星火壁纸"));
    mainwindw->setWindowIcon(QIcon(":/install/wallpaper.png"));
    CustomTitleBar *mainTitleBar = FramelessWindowHelper::installOnMainWindow(mainwindw, mainwindw->windowTitle());
    // 自绘标题栏的关闭按钮改为触发页内确认卡片（不再直接退出）
    if (mainTitleBar) {
        if (QPushButton *titleClose = mainTitleBar->findChild<QPushButton *>(QStringLiteral("titleCloseBtn"))) {
            titleClose->disconnect();
            QObject::connect(titleClose, &QPushButton::clicked, window, [window]() {
                QMetaObject::invokeMethod(window, "on_closeBtn_clicked", Qt::DirectConnection);
            });
        }
    }
    mainwindw->move(QGuiApplication::primaryScreen()->geometry().center() - mainwindw->rect().center());

    if (layerShellUnavailable) {
        QTimer::singleShot(0, mainwindw, [mainwindw]() {
            mainwindw->show();
            // 启动提示显示在主窗口右侧显示区内，不再弹出独立消息框
            InPageUi::warning(
                QObject::tr("Wayland compositor is not supported"),
                QObject::tr("The current Wayland compositor does not provide "
                    "zwlr_layer_shell_v1. Dynamic wallpaper surfaces have been "
                    "disabled to prevent an ordinary fullscreen window from being "
                    "created. GNOME Wayland requires a GNOME Shell extension or "
                    "another compatible backend."));
        });
    }

    QString envName("DDE_SESSION_PROCESS_COOKIE_ID");
    QByteArray cookie = qgetenv(envName.toUtf8().data());
    qunsetenv(envName.toUtf8().data());
    if (cookie.isEmpty()) {
        QDBusInterface iface("com.deepin.SessionManager",
                             "/com/deepin/SessionManager",
                             "com.deepin.SessionManager",
                             QDBusConnection::sessionBus());
        iface.asyncCall("Register", QString(cookie));
    }


    return a.exec();
}
