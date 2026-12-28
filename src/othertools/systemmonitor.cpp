#include "systemmonitor.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <string.h>
#include "application.h"
#include "inimanager.h"
#include <QRegularExpression>
#include "qtcompat.h"

#ifdef Q_OS_WIN
#include "windows.h"
#include <pdh.h>
#include <pdhmsg.h>
#pragma comment(lib, "pdh.lib")
// 性能计数器句柄
PDH_HQUERY queryPDH;
PDH_HCOUNTER rxCounterPDH;
PDH_HCOUNTER txCounterPDH;
#endif

SystemMonitor* SystemMonitor::instance = nullptr;

/**
 * @brief 返回系统监控单例
 * @return 处理结果
 */
SystemMonitor* SystemMonitor::getInstance()
{
    if (instance == nullptr) {
        instance = new SystemMonitor();
    }
    return instance;
}

SystemMonitor::SystemMonitor(QObject *parent) : QObject(parent)
{
    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &SystemMonitor::updateUsage);
    timer->start(1000); // 每秒更新一次

    cpuUsageData.fill(0.0, 61);
    memoryUsageData.fill(0.0, 61);
    uploadSpeedData.fill(0.0, 61);
    downloadSpeedData.fill(0.0, 61);

    cpuModel = getCpuModel();
    getMemoryUsage(); // 同步初始化 m_memoryStats 与 memoryInfo（不改历史数组）
}

// 删除多余的析构函数
// SystemMonitor::~SystemMonitor()
// {
//     // 这里可以添加析构时需要执行的代码，如果原代码有相关逻辑可补充进来
// }

double SystemMonitor::getCpuUsage()
{
#ifdef Q_OS_WIN
    // Windows系统
    static FILETIME prevIdleTime, prevKernelTime, prevUserTime;
    FILETIME idleTime, kernelTime, userTime;
    if (GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
        ULARGE_INTEGER prevIdle, prevKernel, prevUser;
        ULARGE_INTEGER idle, kernel, user;

        prevIdle.LowPart = prevIdleTime.dwLowDateTime;
        prevIdle.HighPart = prevIdleTime.dwHighDateTime;
        prevKernel.LowPart = prevKernelTime.dwLowDateTime;
        prevKernel.HighPart = prevKernelTime.dwHighDateTime;
        prevUser.LowPart = prevUserTime.dwLowDateTime;
        prevUser.HighPart = prevUserTime.dwHighDateTime;

        idle.LowPart = idleTime.dwLowDateTime;
        idle.HighPart = idleTime.dwHighDateTime;
        kernel.LowPart = kernelTime.dwLowDateTime;
        kernel.HighPart = kernelTime.dwHighDateTime;
        user.LowPart = userTime.dwLowDateTime;
        user.HighPart = userTime.dwHighDateTime;

        ULONGLONG idleDiff = idle.QuadPart - prevIdle.QuadPart;
        ULONGLONG kernelDiff = kernel.QuadPart - prevKernel.QuadPart;
        ULONGLONG userDiff = user.QuadPart - prevUser.QuadPart;
        ULONGLONG totalDiff = kernelDiff + userDiff;

        prevIdleTime = idleTime;
        prevKernelTime = kernelTime;
        prevUserTime = userTime;

        if (totalDiff > 0) {
            return (1.0 - (double)idleDiff / totalDiff) * 100.0;
        }
    }
    return 0.0;
#else
    // Linux系统
    QFile file("/proc/stat");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
        QString line = in.readLine();
        const QStringList parts = line.simplified().split(QLatin1Char(' '), FS_SKIP_EMPTY_PARTS);
        if (parts.size() >= 5) {
            static qint64 prevIdle = 0;
            static qint64 prevTotal = 0;

            // /proc/stat: cpu user nice system idle iowait irq softirq steal ...
            const int fieldCount = qMin(parts.size(), 9);
            qint64 total = 0;
            for (int i = 1; i < fieldCount; ++i) {
                total += parts.at(i).toLongLong();
            }
            qint64 idle = parts.at(4).toLongLong();
            if (parts.size() > 5) {
                idle += parts.at(5).toLongLong(); // iowait 计入空闲
            }

            qint64 idleDiff = idle - prevIdle;
            qint64 totalDiff = total - prevTotal;

            prevIdle = idle;
            prevTotal = total;

            if (totalDiff > 0) {
                return (1.0 - (double)idleDiff / totalDiff) * 100.0;
            }
        }
        file.close();
    }
    return 0.0;
#endif
}

/**
 * @brief 返回当前内存使用率
 * @return 处理结果
 */
double SystemMonitor::getMemoryUsage()
{
    qint64 totalKb = 0;
    qint64 availKb = 0;
#ifdef Q_OS_WIN
    // Windows系统
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    if (GlobalMemoryStatusEx(&memInfo) && memInfo.ullTotalPhys > 0) {
        totalKb = static_cast<qint64>(memInfo.ullTotalPhys / 1024);
        availKb = static_cast<qint64>(memInfo.ullAvailPhys / 1024);
    }
#else
    // Linux系统：优先 MemAvailable，旧内核回退 MemFree
    QFile file("/proc/meminfo");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
        qint64 freeMemory = 0;
        qint64 availableMemory = 0;
        // 注意：procfs 文件 size()==0，Qt6 QTextStream::atEnd() 会立即为真，必须用 readLineInto 循环
        QString line;
        while (in.readLineInto(&line)) {
            const QStringList parts = line.simplified().split(QLatin1Char(' '), FS_SKIP_EMPTY_PARTS);
            if (parts.size() < 2) {
                continue;
            }
            const qint64 value = parts.at(1).toLongLong();
            if (parts.at(0) == QLatin1String("MemTotal:")) {
                totalKb = value;
            } else if (parts.at(0) == QLatin1String("MemFree:")) {
                freeMemory = value;
            } else if (parts.at(0) == QLatin1String("MemAvailable:")) {
                availableMemory = value;
            }
        }
        file.close();
        availKb = availableMemory > 0 ? availableMemory : freeMemory;
    }
#endif
    m_memoryStats = MonitorFormat::computeMemoryStats(totalKb, availKb);
    memoryInfo = MonitorFormat::memoryInfoString(m_memoryStats);
    return m_memoryStats.percent;
}

/**
 * @brief 返回 CPU 型号名称
 * @return 字符串结果，失败时返回空字符串
 */
QString SystemMonitor::getCpuModel()
{
#ifdef Q_OS_WIN
    SYSTEM_INFO sysInfo;
    GetSystemInfo(&sysInfo);
    char cpuBrand[49];
    __cpuid((int*)cpuBrand, 0x80000002);
    __cpuid((int*)&cpuBrand[16], 0x80000003);
    __cpuid((int*)&cpuBrand[32], 0x80000004);
    return QString::fromUtf8(cpuBrand);
#else
    std::ifstream file("/proc/cpuinfo");
    if (file.is_open()) {
        std::string line;
        while (std::getline(file, line)) {
            if (line.find("model name") != std::string::npos) {
                std::istringstream iss(line);
                std::string key;
                std::getline(iss, key, ':');
                std::string value;
                std::getline(iss, value);
                // 去除前后空格
                size_t start = value.find_first_not_of(" \t");
                size_t end = value.find_last_not_of(" \t");
                if (start != std::string::npos && end != std::string::npos) {
                    return QString::fromStdString(value.substr(start, end - start + 1));
                }
            }
        }
        file.close();
    }
    return "Unknown";
#endif
}

/**
 * @brief 返回内存总量与可用量信息
 * @return 字符串结果，失败时返回空字符串
 */
QString SystemMonitor::getMemoryInfo()
{
    // 统一复用 getMemoryUsage 的统计口径；不再偷偷修改 memoryUsageData（原实现存在副作用且与曲线口径不一致）
    getMemoryUsage();
    return memoryInfo;
}

/**
 * @brief 返回当前上传速度
 * @return 处理结果
 */
double SystemMonitor::getUploadSpeed()
{
    return uploadSpeedData.last();
}

/**
 * @brief 返回当前下载速度
 * @return 处理结果
 */
double SystemMonitor::getDownloadSpeed()
{
    return downloadSpeedData.last();
}

/**
 * @brief 更新网络速率采样
 */
void SystemMonitor::updateNetworkSpeed()
{
#ifdef Q_OS_WIN
    PDH_FMT_COUNTERVALUE rxValue;
    PDH_FMT_COUNTERVALUE txValue;
    if (PdhCollectQueryData(queryPDH) != ERROR_SUCCESS) {
        return ;
    }
    if (PdhGetFormattedCounterValue(rxCounterPDH, PDH_FMT_DOUBLE, nullptr, &rxValue) != ERROR_SUCCESS) {
        return ;
    }
    if (PdhGetFormattedCounterValue(txCounterPDH, PDH_FMT_DOUBLE, nullptr, &txValue) != ERROR_SUCCESS) {
        return ;
    }
    // rx = 接收 = 下载，tx = 发送 = 上传；直接赋值成员变量（原先局部变量遮蔽成员且收发写反）
    uploadSpeed = qMax(0.0, txValue.doubleValue / 1024.0);  // 转换为 KB/s
    downloadSpeed = qMax(0.0, rxValue.doubleValue / 1024.0);

#else
    QFile file("/proc/net/dev");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
        in.readLine(); // 跳过前两行标题
        in.readLine();

        qint64 newSent = 0;
        qint64 newReceived = 0;
        // procfs 的 size() 为 0，atEnd() 不可用于循环判断，改用 readLineInto
        QString line;
        while (in.readLineInto(&line)) {
            // 过滤 lo/lo0 回环网卡，避免本机互访流量计入网速
            MonitorFormat::addNetDevLine(line, newReceived, newSent);
        }

        if (!m_netInitialized) {
            // 首次采样只记录基线，速率从下一次差值开始，避免把开机以来累计字节当成 1 秒速率
            m_netInitialized = true;
            uploadSpeed = 0.0;
            downloadSpeed = 0.0;
        } else {
            uploadSpeed = MonitorFormat::networkDeltaKbps(newSent, lastBytesSent);
            downloadSpeed = MonitorFormat::networkDeltaKbps(newReceived, lastBytesReceived);
        }
        lastBytesSent = newSent;
        lastBytesReceived = newReceived;
    } else {
        return;
    }
#endif

    pushSample(uploadSpeedData, uploadSpeed, 61);
    pushSample(downloadSpeedData, downloadSpeed, 61);

    Q_EMIT uploadSpeedChanged(uploadSpeedData);
    Q_EMIT downloadSpeedChanged(downloadSpeedData);
}

/**
 * @brief 更新 CPU/内存占用采样
 */
void SystemMonitor::updateUsage()
{
    if(m_readCpu)
    {
        const double cpuUsage = getCpuUsage();
        pushSample(cpuUsageData, cpuUsage, 61);
        Q_EMIT cpuUsageChanged(cpuUsageData);
    }
    if(m_readMemory)
    {
        // getMemoryUsage 内部同步刷新 m_memoryStats 与 memoryInfo，此处统一压入百分比队列
        const double memUsage = getMemoryUsage();
        pushSample(memoryUsageData, memUsage, 61);
        Q_EMIT memoryUsageChanged(memoryUsageData);
    }
    if(m_readNetwork)
    {
        // 更新网络速度
        updateNetworkSpeed();
        double uploadSpeed = getUploadSpeed();
        double downloadSpeed = getDownloadSpeed();
    }
}
