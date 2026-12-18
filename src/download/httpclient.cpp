#include "httpclient.h"

#include <QUrl>
#include <QUrlQuery>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QJsonArray>
#include <QJsonParseError>
#include <QDebug>

HttpClient::HttpClient(const QString &host, quint16 port, QObject *parent)
    : QObject(parent),
      m_manager(new QNetworkAccessManager(this)),
      m_host(host),
      m_port(port)
{
    qRegisterMetaType<VideoData>("VideoData");
    qRegisterMetaType<QList<VideoData>>("QList<VideoData>");
}

HttpClient::~HttpClient() = default;

QString HttpClient::baseUrl() const
{
    // 部署到 nginx/443 后可用 FANTASCENE_HTTP_BASE 覆盖入口
    const QByteArray env = qgetenv("FANTASCENE_HTTP_BASE");
    if (!env.isEmpty()) {
        return QString::fromUtf8(env);
    }
    return QStringLiteral("http://") + m_host + QLatin1Char(':') + QString::number(m_port);
}

void HttpClient::slotStart()
{
    // HTTP 无长连接概念，视为已连接，触发上层拉取首屏数据
    Q_EMIT connected();
}

void HttpClient::sendData(const QByteArray &data)
{
    // 把管道命令翻译为 HTTP 请求
    const QString cmd = QString::fromUtf8(data);
    const QStringList parts = cmd.split(QLatin1Char('|'));

    QUrlQuery query;
    if (parts.value(0) == QLatin1String("GET_VIDEO_RECOMMEND")) {
        const int page = qMax(parts.value(1).toInt(), 1);
        query.addQueryItem(QStringLiteral("page"), QString::number(page));
        request(QStringLiteral("/api/videos/recommend"), query, true);
    } else if (parts.value(0) == QLatin1String("GET_VIDEO_LIST")) {
        const int page = qMax(parts.value(2).toInt(), 1);
        query.addQueryItem(QStringLiteral("keyword"), parts.value(1));
        query.addQueryItem(QStringLiteral("page"), QString::number(page));
        request(QStringLiteral("/api/videos"), query, true);
    } else if (parts.value(0) == QLatin1String("VIDEO_COUNT_ADD")) {
        query.addQueryItem(QStringLiteral("md5"), parts.value(1));
        request(QStringLiteral("/api/videos/download"), query, false);
    } else {
        qWarning() << "HttpClient: unsupported command:" << cmd;
    }
}

void HttpClient::request(const QString &path, const QUrlQuery &query, bool expectList)
{
    QUrl url(baseUrl());
    url.setPath(path);
    url.setQuery(query);

    QNetworkRequest netRequest(url);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    netRequest.setTransferTimeout(15000); // 15s 超时，避免网络异常时请求永久挂起
#endif

    QNetworkReply *reply = m_manager->get(netRequest);
    connect(reply, &QNetworkReply::finished, this, [this, reply, expectList]() {
        handleReply(reply, expectList);
        reply->deleteLater();
    });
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
    if (root.value(QStringLiteral("code")).toInt(-1) != 0) {
        Q_EMIT errorOccurred(root.value(QStringLiteral("message")).toString(QStringLiteral("api error")));
        return;
    }

    if (!expectList) {
        return; // 计数等无数据接口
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
