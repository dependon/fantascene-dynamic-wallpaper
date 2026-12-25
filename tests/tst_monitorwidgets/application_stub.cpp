#include "../../src/application.h"
// 测试环境最小桩：构造真实 Application 实例，使 dApp 信号连接可在 QSignalSpy/槽中生效
Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)
{
}

Application::~Application() = default;
