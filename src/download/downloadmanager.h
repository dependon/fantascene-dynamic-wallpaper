#ifndef DOWNLOADMANAGER_H
#define DOWNLOADMANAGER_H

#include <QObject>
#include <QThread>
#include <QDebug>
#include <QProcess>
#include "data.h"
#include <atomic>

class DownloadManager : public QObject
{
    Q_OBJECT
public:
    explicit DownloadManager(QObject *parent = nullptr);
    ~DownloadManager();

    // 线程安全入口：把任务投递到 DownloadManager 所在的工作线程
    void enqueue(const DownloadInfo &data);

Q_SIGNALS:
    void downloadStarted(const DownloadInfo &data);
    void downloadProgress(const DownloadInfo &data, qint64 received, qint64 total);
    void downloadFinished(const DownloadInfo &data);
    void downloadError(const DownloadInfo &data, const QString &errorMessage);

public Q_SLOTS:
    void addDownload(const DownloadInfo &data);
    void processDownloadQueue();

private:
    void runBuiltinDownload(DownloadInfo &data);
    void runExternalDownload(DownloadInfo &data);

private:
    QThread *m_thread{nullptr};
    QList<DownloadInfo> downloadQueue; // 仅在下载线程内访问
    std::atomic_bool m_stopping{false};
};

#endif // DOWNLOADMANAGER_H
