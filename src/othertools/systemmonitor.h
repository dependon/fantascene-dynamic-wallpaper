#ifndef SYSTEMMONITOR_H
#define SYSTEMMONITOR_H

#include <QObject>
#include <QTimer>
#include <QProcess>
#include <QFile>
#include <QTextStream>
#include <QDebug>
#include "monitorformat.h"

class SystemMonitor : public QObject
{
    Q_OBJECT
public:
    static SystemMonitor* getInstance();
    explicit SystemMonitor(QObject *parent = nullptr);

    //Cpu
    double getCpuUsage();
    QString getCpuModel();
    QString cpuModel;
    QVector<double> cpuUsageData;

    //Memory
    double getMemoryUsage();
    QString getMemoryInfo();
    QString memoryInfo;
    // 最近一次采样的统一内存统计（百分比与 GB 同口径）
    MonitorFormat::MemoryStats getMemoryStats() const { return m_memoryStats; }
    QVector<double> memoryUsageData;

    //NETWORK
    double getUploadSpeed();
    double getDownloadSpeed();
    void updateNetworkSpeed();
    QVector<double> uploadSpeedData;
    QVector<double> downloadSpeedData;


    bool m_readCpu = true;
    bool m_readMemory = true;
    bool m_readNetwork = true;

Q_SIGNALS:
    void cpuUsageChanged(const QVector<double>& usage);
    void memoryUsageChanged(const QVector<double>& usage);

    void uploadSpeedChanged(const QVector<double>& speed);
    void downloadSpeedChanged(const QVector<double>& speed);

private Q_SLOTS:
    void updateUsage();

private:
    QTimer *timer;

    static SystemMonitor* instance;

    double uploadSpeed{0.0};
    double downloadSpeed{0.0};
    qint64 lastBytesSent{0};
    qint64 lastBytesReceived{0};
    bool m_netInitialized{false};
    MonitorFormat::MemoryStats m_memoryStats;

    // 将采样值压入固定长度队列（去掉首部，尾部追加）
    static void pushSample(QVector<double> &buf, double value, int maxSize) {
        buf.append(value);
        while (buf.size() > maxSize && !buf.isEmpty()) {
            buf.removeFirst();
        }
    }


};

#endif // SYSTEMMONITOR_H
