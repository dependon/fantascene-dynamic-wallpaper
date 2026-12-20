#include "uploadclient.h"

#include <QUrl>
#include <QUrlQuery>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QJsonValue>
#include <QJsonDocument>
#include <QNetworkRequest>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QTimer>

static const qint64 kMaxUploadBytes = 300LL * 1024 * 1024; // 最大 300MB
static const qint64 kChunkThreshold = 32LL * 1024 * 1024;  // 超过 32MB 走分片

UploadClient::UploadClient(const QString &host, quint16 port, QObject *parent)
    : QObject(parent), m_manager(new QNetworkAccessManager(this)), m_host(host), m_port(port)
{
    connect(m_manager, &QNetworkAccessManager::finished, this, &UploadClient::onFinished);
}

UploadClient::~UploadClient() {}

/**
 * @brief 返回 HTTP 服务基础地址
 * @return 字符串结果，失败时返回空字符串
 */
QString UploadClient::baseUrl() const
{
    // 443 端口走 HTTPS 域名（经 Cloudflare），省略端口；其余保留 http://host:port 兼容旧部署。
    if (m_port == 443) {
        return QStringLiteral("https://%1").arg(m_host);
    }
    return QStringLiteral("http://%1:%2").arg(m_host).arg(m_port);
}

/**
 * @brief 上传文件到服务端
 * @param filePath 文件路径
 * @param meta meta
 */
void UploadClient::uploadFile(const QString &filePath, const Meta &meta)
{
    QFileInfo fi(filePath);
    if (!fi.exists() || !fi.isFile()) {
        Q_EMIT sigUploadResult(false, tr("无法打开文件: %1").arg(filePath), QString(), 0);
        return;
    }
    if (fi.size() > kMaxUploadBytes) {
        Q_EMIT sigUploadResult(false, tr("文件超过 300MB 上限，请压缩后再上传"), QString(), 0);
        return;
    }
    if (fi.size() > kChunkThreshold) {
        startChunked(filePath, meta);
        return;
    }

    // 注意：QNetworkAccessManager 异步读取上传数据，QFile 生命周期必须覆盖整个请求。
    // 若用栈上 QFile，函数返回后 bodyDevice 成为悬空指针，发送时会直接崩溃。
    QFile *file = new QFile(filePath);
    if (!file->open(QIODevice::ReadOnly)) {
        delete file;
        Q_EMIT sigUploadResult(false, tr("无法打开文件: %1").arg(filePath), QString(), 0);
        return;
    }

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
    filePart.setBodyDevice(file);
    file->setParent(mp); // 随 multipart 一起释放
    mp->append(filePart);

    QNetworkRequest req(QUrl(baseUrl() + "/api/upload"));
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    req.setTransferTimeout(600000); // 大文件 10 分钟
#endif
    QNetworkReply *reply = m_manager->post(req, mp);
    reply->setProperty("wbOp", QStringLiteral("upload"));
    mp->setParent(reply);
}

/**
 * @brief 构造上传接口地址
 * @param url 地址
 * @param meta meta
 */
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
    QNetworkReply *reply = m_manager->post(req, QJsonDocument(obj).toJson());
    reply->setProperty("wbOp", QStringLiteral("url"));
}

/**
 * @brief 启动分片上传流程
 * @param filePath 文件路径
 * @param meta meta
 */
void UploadClient::startChunked(const QString &filePath, const Meta &meta)
{
    QFileInfo fi(filePath);
    m_filePath = filePath;
    m_meta = meta;
    m_fileSize = fi.size();
    m_chunkIndex = 0;
    m_totalChunks = 0;
    m_chunkSize = 0;
    m_uploadId.clear();

    QJsonObject obj;
    obj["name"] = meta.name;
    obj["description"] = meta.description;
    obj["category"] = meta.category;
    obj["author"] = meta.author;
    obj["submitter"] = meta.submitter;
    obj["fileName"] = fi.fileName();
    obj["fileSize"] = QJsonValue(m_fileSize);

    QNetworkRequest req(QUrl(baseUrl() + "/api/upload/init"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    req.setTransferTimeout(60000);
#endif
    QNetworkReply *reply = m_manager->post(req, QJsonDocument(obj).toJson());
    reply->setProperty("wbOp", QStringLiteral("init"));
}

/**
 * @brief 发送下一个分片
 */
void UploadClient::sendNextChunk()
{
    if (m_chunkIndex >= m_totalChunks) {
        sendComplete();
        return;
    }
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        Q_EMIT sigUploadResult(false, tr("无法打开文件: %1").arg(m_filePath), QString(), 0);
        return;
    }
    const qint64 offset = static_cast<qint64>(m_chunkIndex) * m_chunkSize;
    qint64 want = m_fileSize - offset;
    if (want > m_chunkSize) {
        want = m_chunkSize;
    }
    if (!file.seek(offset)) {
        Q_EMIT sigUploadResult(false, tr("读取文件失败（定位分片）"), QString(), 0);
        return;
    }
    const QByteArray data = file.read(want);
    file.close();
    if (static_cast<qint64>(data.size()) != want) {
        Q_EMIT sigUploadResult(false, tr("读取文件失败（分片 %1）").arg(m_chunkIndex + 1), QString(), 0);
        return;
    }

    QUrl url(baseUrl() + "/api/upload/chunk");
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("id"), m_uploadId);
    q.addQueryItem(QStringLiteral("index"), QString::number(m_chunkIndex));
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/octet-stream");
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    req.setTransferTimeout(300000); // 单个 32MB 分片 5 分钟
#endif
    QNetworkReply *reply = m_manager->put(req, data);
    reply->setProperty("wbOp", QStringLiteral("chunk"));
}

/**
 * @brief 通知服务端上传完成
 */
void UploadClient::sendComplete()
{
    QJsonObject obj;
    obj["uploadId"] = m_uploadId;
    QNetworkRequest req(QUrl(baseUrl() + "/api/upload/complete"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    req.setTransferTimeout(300000);
#endif
    QNetworkReply *reply = m_manager->post(req, QJsonDocument(obj).toJson());
    reply->setProperty("wbOp", QStringLiteral("complete"));
}

/**
 * @brief 网络请求完成处理
 * @param reply 网络应答
 */
void UploadClient::onFinished(QNetworkReply *reply)
{
    const QString op = reply->property("wbOp").toString();
    const QNetworkReply::NetworkError netErr = reply->error();
    const QString netErrStr = reply->errorString();
    const QByteArray body = reply->readAll();
    reply->deleteLater();

    QJsonParseError pe;
    QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
    QJsonObject obj;
    if (pe.error == QJsonParseError::NoError && doc.isObject()) {
        obj = doc.object();
    }

    if (netErr != QNetworkReply::NoError) {
        QString msg = obj.value("message").toString();
        if (msg.isEmpty()) {
            msg = tr("网络错误: %1").arg(netErrStr);
        }
        if (op == QStringLiteral("chunk")) {
            msg = tr("分片 %1/%2 上传失败: %3").arg(m_chunkIndex + 1).arg(m_totalChunks).arg(msg);
        }
        Q_EMIT sigUploadResult(false, msg, QString(), 0);
        return;
    }
    if (obj.isEmpty()) {
        Q_EMIT sigUploadResult(false, tr("响应解析失败"), QString(), 0);
        return;
    }
    const int code = obj.value("code").toInt(-1);
    if (code != 0) {
        QString msg = obj.value("message").toString();
        Q_EMIT sigUploadResult(false, msg.isEmpty() ? tr("上传失败") : msg, QString(), 0);
        return;
    }

    if (op == QStringLiteral("init")) {
        m_uploadId = obj.value("uploadId").toString();
        const qint64 cs = obj.value("chunkSize").toVariant().toLongLong();
        if (m_uploadId.isEmpty() || cs <= 0) {
            Q_EMIT sigUploadResult(false, tr("服务端未返回分片信息"), QString(), 0);
            return;
        }
        m_chunkSize = cs;
        m_totalChunks = static_cast<int>((m_fileSize + cs - 1) / cs);
        m_chunkIndex = 0;
        sendNextChunk();
        return;
    }
    if (op == QStringLiteral("chunk")) {
        ++m_chunkIndex;
        if (m_chunkIndex < m_totalChunks) {
            sendNextChunk();
        } else {
            sendComplete();
        }
        return;
    }

    Q_EMIT sigUploadResult(true, tr("提交成功，等待审核"),
                           obj.value("md5").toString(), obj.value("id").toInt());
}
