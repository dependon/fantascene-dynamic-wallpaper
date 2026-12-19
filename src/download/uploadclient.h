#ifndef UPLOADCLIENT_H
#define UPLOADCLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>

// 上传客户端：与服务端 /api/upload 对接。
// 支持两种：文件(multipart/form-data) 与 URL(application/json)。
// 大文件（>32MB）自动走分片上传：/api/upload/init -> /api/upload/chunk -> /api/upload/complete，
// 避免经 Cloudflare 单请求 100MB 上限被拒，最大支持 300MB。
// 结果通过 sigUploadResult 回传，成功时带服务端分配的 md5 与 pending id。
class UploadClient : public QObject
{
    Q_OBJECT
public:
    struct Meta {
        QString name;
        QString description;
        QString category;
        QString author;
        QString submitter;
    };
    explicit UploadClient(const QString &host, quint16 port, QObject *parent = nullptr);
    ~UploadClient();

    // 上传本地文件（视频本体传到服务器暂存；超过阈值自动分片）
    void uploadFile(const QString &filePath, const Meta &meta);
    // 仅提交外部 URL（视频已在 CDN/别处）
    void uploadUrl(const QString &url, const Meta &meta);

Q_SIGNALS:
    void sigUploadResult(bool success, const QString &message, const QString &md5, int id);

private:
    QString baseUrl() const;
    void startChunked(const QString &filePath, const Meta &meta);
    void sendNextChunk();
    void sendComplete();
    void onFinished(QNetworkReply *reply);

    QNetworkAccessManager *m_manager;
    QString m_host;
    quint16 m_port;

    // 分片上传状态
    QString m_filePath;
    QString m_uploadId;
    Meta m_meta;
    qint64 m_fileSize = 0;
    qint64 m_chunkSize = 0;
    int m_chunkIndex = 0;
    int m_totalChunks = 0;
};

#endif // UPLOADCLIENT_H
