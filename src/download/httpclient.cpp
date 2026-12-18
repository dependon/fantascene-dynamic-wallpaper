#include "httpclient.h"

#include <QUrl>
#include <QUrlQuery>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>
#include <QDebug>

HttpClient::HttpClient(const QString &host, quint16 port, QObject *parent)
    : QObject(parent), m_host(host), m_port(port), m_running(false)
{
    m_manager = new QNetworkAccessManager(this);

    qRegisterMetaType<VideoData>("VideoData");
    qRegisterMetaType<QList<VideoData>>("QList<VideoData>");
}

HttpClient::~HttpClient()
{
    m_running = false;
}

QString HttpClient::baseUrl() const
{
    // 默认走 26669（服务端 HTTP 端口）；部署到 nginx/443 后可用环境变量覆盖
    QByteArray env = qgetenv("FANTASCENE_HTTP_BASE");
    if (!env.isEmpty()) {
        return QString::fromUtf8(env);
    }
    return QStringLiteral("http://") + m_host + QStringLiteral(":26669");
}

void HttpClient::run()
{
    m_running = true;
    // HTTP 无长连接概念，视为已连接，触发上层拉取首屏数据
    Q_EMIT connected();
}

void HttpClient::stop()
{
    m_running = false;
}

bool HttpClient::isCompleteDataPacket()
{
    return true;
}

void HttpClient::parseData(const QByteArray &data)
{
    Q_UNUSED(data)
}

void HttpClient::slotStart()
{
    run();
}

void HttpClient::onReadyRead()
{
    // HTTP 由 reply finished 驱动，不使用本槽
}

void HttpClient::onDisconnected()
{
    Q_EMIT disconnected();
}

void HttpClient::onErrorOccurred(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError)
}

void HttpClient::sendData(const QByteArray &data)
{
    // 解析管道命令，翻译为 HTTP 请求
    const QString cmd = QString::fromUtf8(data);
    const QStringList parts = cmd.split(QLatin1Char('|'));

    QUrl url(baseUrl());
    QUrlQuery query;

    if (parts.value(0) == QLatin1String("GET_VIDEO_RECOMMEND")) {
        url.setPath(QStringLiteral("/api/videos/recommend"));
        int page = parts.value(1).toInt();
        if (page < 1) page = 1;
        query.addQueryItem(QStringLiteral("page"), QString::number(page));
        url.setQuery(query);

        QNetworkReply *reply = m_manager->get(QNetworkRequest(url));
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            handleReply(reply, true);
            reply->deleteLater();
        });
    } else if (parts.value(0) == QLatin1String("GET_VIDEO_LIST")) {
        url.setPath(QStringLiteral("/api/videos"));
        const QString keyword = parts.value(1);
        int page = parts.value(2).toInt();
        if (page < 1) page = 1;
        query.addQueryItem(QStringLiteral("keyword"), keyword);
        query.addQueryItem(QStringLiteral("page"), QString::number(page));
        url.setQuery(query);

        QNetworkReply *reply = m_manager->get(QNetworkRequest(url));
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            handleReply(reply, true);
            reply->deleteLater();
        });
    } else if (parts.value(0) == QLatin1String("VIDEO_COUNT_ADD")) {
        url.setPath(QStringLiteral("/api/videos/download"));
        query.addQueryItem(QStringLiteral("md5"), parts.value(1));
        url.setQuery(query);

        QNetworkReply *reply = m_manager->get(QNetworkRequest(url));
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            handleReply(reply, false);  // 计数接口无需回传数据
            reply->deleteLater();
        });
    } else {
        qWarning() << "HttpClient: unsupported command:" << cmd;
    }
}

void HttpClient::handleReply(QNetworkReply *reply, bool expectList)
{
    if (reply->error() != QNetworkReply::NoError) {
        const QString msg = reply->errorString();
        qWarning() << "HttpClient: network error:" << msg;
        Q_EMIT errorOccurred(msg);
        return;
    }

    const QByteArray body = reply->readAll();
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning() << "HttpClient: bad JSON:" << parseError.errorString()
                   << "body:" << body.left(200);
        Q_EMIT errorOccurred(QStringLiteral("bad JSON response"));
        return;
    }

    const QJsonObject root = doc.object();
    const int code = root.value(QStringLiteral("code")).toInt(-1);
    if (code != 0) {
        Q_EMIT errorOccurred(root.value(QStringLiteral("message")).toString(QStringLiteral("api error")));
        return;
    }

    if (!expectList) {
        return;  // 计数等无数据接口
    }

    QList<VideoData> datas;
    const QJsonArray list = root.value(QStringLiteral("list")).toArray();
    for (const QJsonValue &v : list) {
        const QJsonObject o = v.toObject();
        VideoData d;
        d.md5 = o.value(QStringLiteral("md5")).toString();
        d.name = o.value(QStringLiteral("name")).toString();
        d.description = o.value(QStringLiteral("description")).toString();
        d.category = o.value(QStringLiteral("category")).toString();
        d.author = o.value(QStringLiteral("author")).toString();
        d.fileName = o.value(QStringLiteral("fileName")).toString();
        d.downloadPath = o.value(QStringLiteral("downloadPath")).toString();
        d.downloadCount = o.value(QStringLiteral("downloadCount")).toInt();
#if QT_VERSION_MAJOR >= 6
        d.filesize = static_cast<qint64>(o.value(QStringLiteral("fileSize")).toInteger());
#else
        d.filesize = static_cast<qint64>(o.value(QStringLiteral("fileSize")).toDouble());
#endif
        d.width = o.value(QStringLiteral("width")).toInt();
        d.height = o.value(QStringLiteral("height")).toInt();
        d.picture = QByteArray::fromBase64(o.value(QStringLiteral("pictureBase64")).toString().toLatin1());
        datas << d;
    }

    Q_EMIT sigShowData(datas);

    // 与 TCP 一致：仅第一页回传总数
    if (root.contains(QStringLiteral("count"))) {
        Q_EMIT sigSearchTotalCount(root.value(QStringLiteral("count")).toInt());
    }
}
