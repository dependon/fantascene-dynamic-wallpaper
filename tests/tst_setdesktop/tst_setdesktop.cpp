/*
 * tst_setdesktop - X11 桌面窗口枚举的纯 Wayland 安全回归
 *
 * 背景：纯 Wayland（无 XWayland / DISPLAY 不可用）下，CheckSystem() 曾无条件调用
 * getAllDesktopWindows()，XOpenDisplay 返回空指针后被解引用导致启动即 SIGSEGV。
 */
#include <QtTest>
#include <QByteArray>

#ifdef Q_OS_LINUX
#include "setdesktop.h"
#endif

class TstSetDesktop : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void smoke()
    {
        QVERIFY(true);
    }

#ifdef Q_OS_LINUX
    void noXDisplayIsSafe();
#endif
};

#ifdef Q_OS_LINUX
void TstSetDesktop::noXDisplayIsSafe()
{
    const QByteArray oldDisplay = qgetenv("DISPLAY");
    const bool hadDisplay = qEnvironmentVariableIsSet("DISPLAY");
    qunsetenv("DISPLAY");

    // XOpenDisplay 返回空时不能崩溃，应返回空列表
    const std::vector<WindowInfo> windows = getAllDesktopWindows();
    QVERIFY(windows.empty());

    // 同样不能解引用空 Display
    X11MatchingPid match(1);
    QVERIFY(match.result().empty());
    QVERIFY(match.allresult().empty());

    if (hadDisplay)
        qputenv("DISPLAY", oldDisplay);
}
#endif

QTEST_APPLESS_MAIN(TstSetDesktop)
#include "tst_setdesktop.moc"
