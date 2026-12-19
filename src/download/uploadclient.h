#ifndef UPLOADCLIENT_H
#define UPLOADCLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>

// 上传客户端：与服务端 /api/upload 对接。
// 支持两种：文件(multipart/form-data) 与 URL(application/json)。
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

    // 上传本地文件（视频本体传到服务器暂存）
    void uploadFile(const QString &filePath, const Meta &meta);
    // 仅提交外部 URL（视频已在 CDN/别处）
    void uploadUrl(const QString &url, const Meta &meta);

Q_SIGNALS:
    void sigUploadResult(bool success, const QString &message, const QString &md5, int id);

private:
    QString baseUrl() const;
    void onFinished(QNetworkReply *reply);

    QNetworkAccessManager *m_manager;
    QString m_host;
    quint16 m_port;
};

#endif // UPLOADCLIENT_H
