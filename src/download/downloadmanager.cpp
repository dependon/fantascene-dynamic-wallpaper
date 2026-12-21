#include "downloadmanager.h"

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
        //存在相同，则不重复
        if(info.outputFilePath == data.outputFilePath)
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
 * @brief 按队列顺序启动下载任务（仅下载线程调用）
 */
void DownloadManager::processDownloadQueue()
{
    while (!downloadQueue.isEmpty() && !m_stopping.load()) {

        DownloadInfo data = downloadQueue.takeFirst();
        data.downloadIngTaskCount = downloadQueue.size();
        Q_EMIT downloadStarted(data);

        if (data.program.isEmpty()) {
            data.bDownloaded = false;
            Q_EMIT downloadError(data, tr("Download tool is not configured."));
            continue;
        }

        QProcess process;
        if (data.appendLog && !data.logFilePath.isEmpty()) {
            process.setStandardOutputFile(data.logFilePath, QIODevice::Append);
        }
        process.start(data.program, data.programArgs);
        if (!process.waitForStarted(5000)) {
            Q_EMIT downloadError(data, tr("Failed to start download tool: %1").arg(process.errorString()));
            continue;
        }

        // 轮询等待，期间响应退出请求，避免析构卡死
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
            continue;
        }

#ifdef Q_OS_WIN
        if (!bFinished) {
            data.bDownloaded = false;
            Q_EMIT downloadError(data, tr("Download failed."));
            continue;
        }
        data.bDownloaded = true;
#else
        // Linux 下同样以退出码为准，避免下载失败仍被标记为成功
        data.bDownloaded = bFinished;
        if (!data.bDownloaded) {
            Q_EMIT downloadError(data, tr("Download failed."));
            continue;
        }
#endif
        Q_EMIT downloadFinished(data);
    }
}
