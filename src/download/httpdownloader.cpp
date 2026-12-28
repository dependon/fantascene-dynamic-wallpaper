#include "httpdownloader.h"

#include <QUrl>
#include <QFileInfo>
#include <QDir>
#include <QEventLoop>
#include <QDebug>

namespace {
constexpr int kOverallTimeoutMs = 15 * 60 * 1000;   // 整体超时 15 分钟
constexpr int kStallTimeoutMs = 45 * 1000;          // 无数据超时 45 秒
const char *kUserAgent = "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
                         "(KHTML, like Gecko) Chrome/120.0 Safari/537.36";
}

HttpDownloader::HttpDownloader(QObject *parent)
    : QObject(parent)
{
    m_manager = new QNetworkAccessManager(this);
}

HttpDownloader::~HttpDownloader()
{
    if (m_reply) {
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
}

void HttpDownloader::cancel()
{
    m_cancelled = true;
    if (m_reply) {
        m_reply->abort();
    }
}

bool HttpDownloader::download(const QString &url, const QString &targetPath,
                              qint64 *outDownloaded, qint64 *outTotal,
                              QString *outError, bool *outCancelled,
                              const std::atomic_bool *stopFlag)
{
    m_cancelled = false;
    if (outDownloaded) *outDownloaded = 0;
    if (outTotal) *outTotal = 0;
    if (outError) outError->clear();
    if (outCancelled) *outCancelled = false;

    const QString partPath = targetPath + QStringLiteral(".part");
    QFile part(partPath);
    if (!part.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (outError) *outError = tr("无法创建临时文件: %1").arg(part.errorString());
        return false;
    }

    QNetworkRequest req{QUrl(url)};
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    // Qt6: 默认策略即 NoLessSafeRedirectPolicy（允许 https->https、http->https 跟随）
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
#else
    req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
#endif
    req.setRawHeader("User-Agent", kUserAgent);
    req.setRawHeader("Accept", "*/*");

    m_reply = m_manager->get(req);

    QEventLoop loop;
    bool finished = false;
    qint64 received = 0;
    qint64 total = 0;
    QString err;
    bool cancelled = false;

    // 整体超时
    QTimer overallTimer;
    overallTimer.setSingleShot(true);
    QObject::connect(&overallTimer, &QTimer::timeout, &loop, [&]() {
        err = tr("下载超时（超过 15 分钟）");
        cancelled = true;
        if (m_reply) m_reply->abort();
        loop.quit();
    });

    // 无数据停滞超时（每次收到数据重置）
    QTimer stallTimer;
    stallTimer.setSingleShot(true);
    QObject::connect(&stallTimer, &QTimer::timeout, &loop, [&]() {
        err = tr("下载停滞（45 秒无数据）");
        cancelled = true;
        if (m_reply) m_reply->abort();
        loop.quit();
    });

    QObject::connect(m_reply, &QNetworkReply::downloadProgress, this,
                     [&](qint64 bytesReceived, qint64 bytesTotal) {
        received = bytesReceived;
        if (bytesTotal > 0) total = bytesTotal;
        stallTimer.start(kStallTimeoutMs);
        Q_EMIT progress(received, total);
    });

    QObject::connect(m_reply, &QNetworkReply::readyRead, this, [&]() {
        const QByteArray data = m_reply->readAll();
        if (!data.isEmpty()) {
            part.write(data);
            part.flush();
        }
    });

#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    QObject::connect(m_reply, &QNetworkReply::errorOccurred, this,
                     [&](QNetworkReply::NetworkError code) {
        if (code != QNetworkReply::OperationCanceledError && err.isEmpty()) {
            err = m_reply->errorString();
        }
    });
#else
    QObject::connect(m_reply, QOverload<QNetworkReply::NetworkError>::of(&QNetworkReply::error), this,
                     [&](QNetworkReply::NetworkError code) {
        if (code != QNetworkReply::OperationCanceledError && err.isEmpty()) {
            err = m_reply->errorString();
        }
    });
#endif

    QObject::connect(m_reply, &QNetworkReply::finished, &loop, [&]() {
        finished = true;
        loop.quit();
    });

    // 跨线程停止标志轮询（DownloadManager 析构时置位，及时中断）
    QTimer stopPollTimer;
    if (stopFlag) {
        QObject::connect(&stopPollTimer, &QTimer::timeout, &loop, [&]() {
            if (stopFlag->load()) {
                err = tr("下载已取消");
                cancelled = true;
                if (m_reply) m_reply->abort();
                loop.quit();
            }
        });
        stopPollTimer.start(200);
    }

    overallTimer.start(kOverallTimeoutMs);
    stallTimer.start(kStallTimeoutMs);
    loop.exec();
    overallTimer.stop();
    stallTimer.stop();
    stopPollTimer.stop();

    // 收尾：把可能残留的数据写完
    if (m_reply && m_reply->bytesAvailable() > 0) {
        part.write(m_reply->readAll());
    }

    const int httpStatus = m_reply
            ? m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()
            : 0;
    const bool networkError = m_reply && (m_reply->error() != QNetworkReply::NoError);

    if (networkError && err.isEmpty()) {
        err = m_reply->errorString();
    }
    if (httpStatus >= 400 && err.isEmpty()) {
        err = tr("HTTP %1").arg(httpStatus);
    }

    if (m_reply) {
        m_reply->deleteLater();
        m_reply = nullptr;
    }
    part.flush();
    part.close();

    if (outDownloaded) *outDownloaded = received;
    if (outTotal) *outTotal = total;
    if (outCancelled) *outCancelled = (cancelled || m_cancelled);
    if (outError) *outError = err;

    if (!finished || cancelled || m_cancelled || networkError || !err.isEmpty()) {
        QFile::remove(partPath);
        return false;
    }

    // 大小校验：仅在服务端给出了可靠的 Content-Length 时严格比对
    if (total > 0 && received < total) {
        if (outError) *outError = tr("文件不完整: 收到 %1 / 共 %2 字节").arg(received).arg(total);
        QFile::remove(partPath);
        return false;
    }

    // 目标文件存在则先删除，再原子改名
    if (QFile::exists(targetPath)) {
        QFile::remove(targetPath);
    }
    if (!QFile::rename(partPath, targetPath)) {
        if (outError) *outError = tr("无法保存文件: %1").arg(part.errorString());
        QFile::remove(partPath);
        return false;
    }

    return true;
}
