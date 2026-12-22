#ifndef HTTPDOWNLOADER_H
#define HTTPDOWNLOADER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QFile>
#include <QTimer>
#include <QString>
#include <atomic>

/**
 * @brief 内置 HTTP 下载器（基于 QNetworkAccessManager，不依赖外部进程）
 *
 * 特性：
 *  - 自动跟随 301/302 重定向（Qt 5.15 FollowRedirectsAttribute）
 *  - 流式写盘到 .part 临时文件，完成后原子改名，失败删除残file
 *  - 实时进度信号（received/total）
 *  - 支持取消、整体超时、无数据超时
 *  - 校验文件大小（Content-Length 与实际一致）
 */
class HttpDownloader : public QObject
{
    Q_OBJECT
public:
    explicit HttpDownloader(QObject *parent = nullptr);
    ~HttpDownloader() override;

    /**
     * @brief 同步执行单次下载（在调用线程的事件循环内运行，不阻塞 UI 线程的事件）
     * @param url 下载地址
     * @param targetPath 目标文件完整路径
     * @param outDownloaded 输出：已下载字节数
     * @param outTotal 输出：总字节数
     * @param outError 输出：错误信息（成功时为空）
     * @param outCancelled 输出：是否被取消
     * @return 成功返回 true
     */
    bool download(const QString &url, const QString &targetPath,
                  qint64 *outDownloaded, qint64 *outTotal,
                  QString *outError, bool *outCancelled,
                  const std::atomic_bool *stopFlag = nullptr);

public Q_SLOTS:
    void cancel();

Q_SIGNALS:
    void progress(qint64 received, qint64 total);

private:
    QNetworkAccessManager *m_manager{nullptr};
    QNetworkReply *m_reply{nullptr};
    bool m_cancelled{false};
};

#endif // HTTPDOWNLOADER_H
