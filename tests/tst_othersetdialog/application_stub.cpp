#include "../../src/application.h"

// 测试环境最小桩：提供 QCoreApplication::instance() 所需的 Application 构造/析构，
// 使 dApp 指向真实 Application 实例，从而可用 QSignalSpy 观测设置页广播的信号。
Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)
{
}

Application::~Application() = default;
