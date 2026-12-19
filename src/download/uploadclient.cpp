#include "uploadclient.h"

#include <QUrl>
#include <QUrlQuery>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QJsonDocument>
#include <QNetworkRequest>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QTimer>

UploadClient::UploadClient(const QString &host, quint16 port, QObject *parent)
    : QObject(parent), m_manager(new QNetworkAccessManager(this)), m_host(host), m_port(port)
{
    connect(m_manager, &QNetworkAccessManager::finished, this, &UploadClient::onFinished);
}

UploadClient::~UploadClient() {}

QString UploadClient::baseUrl() const
{
    // 443 端口走 HTTPS 域名（经 Cloudflare），省略端口；其余保留 http://host:port 兼容旧部署。
    if (m_port == 443) {
        return QStringLiteral("https://%1").arg(m_host);
    }
    return QStringLiteral("http://%1:%2").arg(m_host).arg(m_port);
}

void UploadClient::uploadFile(const QString &filePath, const Meta &meta)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        Q_EMIT sigUploadResult(false, tr("无法打开文件: %1").arg(filePath), QString(), 0);
        return;
    }
    QFileInfo fi(filePath);

    QHttpMultiPart *mp = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    auto addField = [mp](const QByteArray &name, const QString &value) {
        QHttpPart p;
        p.setHeader(QNetworkRequest::ContentDispositionHeader,
                    QVariant("form-data; name=\"" + name + "\""));
        p.setBody(value.toUtf8());
        mp->append(p);
    };
    addField("name", meta.name);
    addField("description", meta.description);
    addField("category", meta.category);
    addField("author", meta.author);
    addField("submitter", meta.submitter);

    QHttpPart filePart;
    QByteArray cd = "form-data; name=\"file\"; filename=\"" + fi.fileName().toUtf8() + "\"";
    filePart.setHeader(QNetworkRequest::ContentDispositionHeader, QVariant(cd));
    filePart.setHeader(QNetworkRequest::ContentTypeHeader, QVariant("application/octet-stream"));
    filePart.setBodyDevice(&file);
    file.setParent(mp); // 随 multipart 一起释放
    mp->append(filePart);

    QNetworkRequest req(QUrl(baseUrl() + "/api/upload"));
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    req.setTransferTimeout(600000); // 大文件 10 分钟
#endif
    QNetworkReply *reply = m_manager->post(req, mp);
    mp->setParent(reply);
}

void UploadClient::uploadUrl(const QString &url, const Meta &meta)
{
    QJsonObject obj;
    obj["name"] = meta.name;
    obj["description"] = meta.description;
    obj["category"] = meta.category;
    obj["author"] = meta.author;
    obj["submitter"] = meta.submitter;
    obj["downloadPath"] = url;

    QNetworkRequest req(QUrl(baseUrl() + "/api/upload"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    req.setTransferTimeout(30000);
#endif
    m_manager->post(req, QJsonDocument(obj).toJson());
}

void UploadClient::onFinished(QNetworkReply *reply)
{
    reply->deleteLater();
    QByteArray body = reply->readAll();
    if (reply->error() != QNetworkReply::NoError) {
        Q_EMIT sigUploadResult(false, tr("网络错误: %1").arg(reply->errorString()), QString(), 0);
        return;
    }
    QJsonParseError pe;
    QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        Q_EMIT sigUploadResult(false, tr("响应解析失败"), QString(), 0);
        return;
    }
    QJsonObject obj = doc.object();
    int code = obj.value("code").toInt(-1);
    QString msg = obj.value("message").toString();
    if (code != 0) {
        Q_EMIT sigUploadResult(false, msg.isEmpty() ? tr("上传失败") : msg, QString(), 0);
        return;
    }
    Q_EMIT sigUploadResult(true, tr("提交成功，等待审核"),
                           obj.value("md5").toString(), obj.value("id").toInt());
}
