#include "../../src/application.h"
// 测试环境最小桩：仅提供 vtable 所需析构定义，避免拖入 application.cpp 依赖链
Application::~Application() = default;
