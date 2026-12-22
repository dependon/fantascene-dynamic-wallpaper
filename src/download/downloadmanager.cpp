#include "downloadmanager.h"
#include "httpdownloader.h"

DownloadManager::DownloadManager(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<DownloadInfo>("DownloadInfo");

    m_thread = new QThread();
    moveToThread(m_thread);
    m_thread->start();
}

DownloadManager::~DownloadManager()
{
    m_stopping.store(true);
    if (m_thread) {
        if (QThread::currentThread() == m_thread) {
            m_thread->quit();
        } else {
            m_thread->quit();
            if (!m_thread->wait(5000)) {
                m_thread->terminate();
                m_thread->wait(1000);
            }
        }
        delete m_thread;
        m_thread = nullptr;
    }
}

/**
 * @brief 线程安全地把下载任务投递到下载线程
 * @param data 任务信息
 */
void DownloadManager::enqueue(const DownloadInfo &data)
{
    if (QThread::currentThread() == thread()) {
        addDownload(data);
    } else {
        QMetaObject::invokeMethod(this, "addDownload", Qt::QueuedConnection, Q_ARG(DownloadInfo, data));
    }
}

/**
 * @brief 添加下载任务到队列（仅下载线程调用）
 * @param data 数据
 */
void DownloadManager::addDownload(const DownloadInfo &data)
{
    for (const DownloadInfo &info : downloadQueue)
    {
        if (info.outputFilePath == data.outputFilePath)
        {
            return ;
        }
    }
    const bool wasEmpty = downloadQueue.isEmpty();
    downloadQueue.append(data);
    qDebug() << "Added download:" << data.outputFilePath;

    if(wasEmpty)
    {
        QMetaObject::invokeMethod(this, "processDownloadQueue", Qt::QueuedConnection);
    }
}

/**
 * @brief 内置下载（QNetworkAccessManager，不依赖外部进程）
 */
void DownloadManager::runBuiltinDownload(DownloadInfo &data)
{
    HttpDownloader downloader;
    // 把进度信号转发到 DownloadManager，供 UI 跨线程接收
    QObject::connect(&downloader, &HttpDownloader::progress, this,
                     [this, data](qint64 received, qint64 total) {
        Q_EMIT downloadProgress(data, received, total);
    });

    qint64 downloaded = 0;
    qint64 total = 0;
    QString error;
    bool cancelled = false;
    const bool ok = downloader.download(data.url, data.outputFilePath,
                                        &downloaded, &total, &error, &cancelled,
                                        &m_stopping);

    if (m_stopping.load() || cancelled) {
        data.bDownloaded = false;
        Q_EMIT downloadError(data, tr("下载已取消"));
        return;
    }
    if (!ok) {
        data.bDownloaded = false;
        Q_EMIT downloadError(data, error.isEmpty() ? tr("下载失败") : error);
        return;
    }
    data.bDownloaded = true;
    data.downloadedBytes = downloaded;
    data.totalBytes = total;
    Q_EMIT downloadFinished(data);
}

/**
 * @brief 外部工具下载（wget/aria2 进程，保留作兜底）
 */
void DownloadManager::runExternalDownload(DownloadInfo &data)
{
    if (data.program.isEmpty()) {
        data.bDownloaded = false;
        Q_EMIT downloadError(data, tr("Download tool is not configured."));
        return;
    }

    QProcess process;
    if (data.appendLog && !data.logFilePath.isEmpty()) {
        process.setStandardOutputFile(data.logFilePath, QIODevice::Append);
    }
    process.start(data.program, data.programArgs);
    if (!process.waitForStarted(5000)) {
        Q_EMIT downloadError(data, tr("Failed to start download tool: %1").arg(process.errorString()));
        return;
    }

    while (process.state() != QProcess::NotRunning) {
        if (m_stopping.load()) {
            process.kill();
            process.waitForFinished(1000);
            break;
        }
        if (process.waitForFinished(200)) {
            break;
        }
    }

    const bool stopped = m_stopping.load();
    const bool bFinished = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    if (stopped) {
        data.bDownloaded = false;
        Q_EMIT downloadError(data, tr("Download cancelled."));
        return;
    }

#ifdef Q_OS_WIN
    if (!bFinished) {
        data.bDownloaded = false;
        Q_EMIT downloadError(data, tr("Download failed."));
        return;
    }
    data.bDownloaded = true;
#else
    data.bDownloaded = bFinished;
    if (!data.bDownloaded) {
        Q_EMIT downloadError(data, tr("Download failed."));
        return;
    }
#endif
    Q_EMIT downloadFinished(data);
}

/**
 * @brief 按队列顺序启动下载任务（仅下载线程调用）
 */
void DownloadManager::processDownloadQueue()
{
    while (!downloadQueue.isEmpty() && !m_stopping.load()) {

        DownloadInfo data = downloadQueue.takeFirst();
        data.downloadIngTaskCount = downloadQueue.size();
        Q_EMIT downloadStarted(data);

        if (data.useBuiltin) {
            runBuiltinDownload(data);
        } else {
            runExternalDownload(data);
        }
    }
}
