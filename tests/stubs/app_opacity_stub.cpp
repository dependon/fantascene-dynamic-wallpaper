#include "../../src/application.h"

// 高级设置 / 主设置页测试共用的最小 Application 桩：
// 仅提供 QCoreApplication::instance() 所需构造/析构与被设置页调用的非信号方法记录。
double g_lastPidOpacity = -1.0;
double g_lastMeOpacity = -1.0;
int g_specialDesktopCalls = 0;
int g_playListTimerCalls = 0;

Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)
{
}

Application::~Application() = default;

void Application::changePidOpacity(const double &opacity)
{
    g_lastPidOpacity = opacity;
}

void Application::changeMeOpacity(const double &opacity)
{
    g_lastMeOpacity = opacity;
}

void Application::setSpecialDesktop()
{
    ++g_specialDesktopCalls;
}

void Application::setPlayListTimer(int s)
{
    m_PlaylistTimer = s;
    ++g_playListTimerCalls;
}

PresenceStatus Application::presenceStatus() const
{
    return PresenceStatus();
}
