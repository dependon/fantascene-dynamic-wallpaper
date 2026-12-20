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

namespace {

// 手动对每个 key/value 做百分号编码后交给 QUrlQuery，
// 避免 QUrlQuery::addQueryItem 保留 '+' 被服务端当作空格解析的问题。
QUrlQuery encodedQuery(const QList<QPair<QString, QString>> &items)
{
    QStringList pairs;
    for (const auto &item : items) {
        const QByteArray key = QUrl::toPercentEncoding(item.first);
        const QByteArray value = QUrl::toPercentEncoding(item.second);
        pairs << QString::fromLatin1(key) + QLatin1Char('=') + QString::fromLatin1(value);
    }
    return QUrlQuery(pairs.join(QLatin1Char('&')));
}

} // namespace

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

/**
 * @brief 返回 HTTP 服务基础地址
 * @return 字符串结果，失败时返回空字符串
 */
QString HttpClient::baseUrl() const
{
    // 部署到 nginx/443 后可用 FANTASCENE_HTTP_BASE 覆盖入口
    const QByteArray env = qgetenv("FANTASCENE_HTTP_BASE");
    if (!env.isEmpty()) {
        return QString::fromUtf8(env);
    }
    return QStringLiteral("http://") + m_host + QLatin1Char(':') + QString::number(m_port);
}

QUrl HttpClient::buildCommandUrl(const QString &baseUrl, const QByteArray &command,
                                 bool *expectList, QString *error)
{
    if (expectList) {
        *expectList = false;
    }
    const auto fail = [error](const QString &message) {
        if (error) {
            *error = message;
        }
        return QUrl();
    };

    QUrl url(baseUrl);
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty()) {
        return fail(QStringLiteral("invalid base url: ") + baseUrl);
    }

    const QString cmd = QString::fromUtf8(command);
    const QStringList parts = cmd.split(QLatin1Char('|'));
    const QString name = parts.value(0);

    if (name == QLatin1String("GET_VIDEO_RECOMMEND")) {
        const int page = qMax(parts.value(1).toInt(), 1);
        url.setPath(QStringLiteral("/api/videos/recommend"));
        url.setQuery(encodedQuery({{QStringLiteral("page"), QString::number(page)}}));
        if (expectList) {
            *expectList = true;
        }
        return url;
    }
    if (name == QLatin1String("GET_VIDEO_LIST")) {
        const QString keyword = parts.value(1);
        const int page = qMax(parts.value(2).toInt(), 1);
        url.setPath(QStringLiteral("/api/videos"));
        url.setQuery(encodedQuery({{QStringLiteral("keyword"), keyword},
                                   {QStringLiteral("page"), QString::number(page)}}));
        if (expectList) {
            *expectList = true;
        }
        return url;
    }
    if (name == QLatin1String("VIDEO_COUNT_ADD")) {
        const QString md5 = parts.value(1);
        url.setPath(QStringLiteral("/api/videos/download"));
        url.setQuery(encodedQuery({{QStringLiteral("md5"), md5}}));
        if (expectList) {
            *expectList = false;
        }
        return url;
    }
    return fail(QStringLiteral("unsupported command: ") + cmd);
}

/**
 * @brief 启动网络请求线程
 */
void HttpClient::slotStart()
{
    // HTTP 无长连接概念，视为已连接，触发上层拉取首屏数据
    Q_EMIT connected();
}

/**
 * @brief 向服务端发送数据
 * @param data 数据
 */
void HttpClient::sendData(const QByteArray &data)
{
    bool expectList = false;
    QString error;
    const QUrl url = buildCommandUrl(baseUrl(), data, &expectList, &error);
    if (!url.isValid()) {
        qWarning() << "HttpClient:" << error;
        return;
    }
    request(url, expectList);
}

/**
 * @brief 构造并发送 HTTP 请求
 * @param url 地址
 * @param expectList 期望接收的数据标识列表
 */
void HttpClient::request(const QUrl &url, bool expectList)
{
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

/**
 * @brief 处理网络应答数据
 * @param reply 网络应答
 * @param expectList 期望接收的数据标识列表
 */
void HttpClient::handleReply(QNetworkReply *reply, bool expectList)
{
    if (reply->error() != QNetworkReply::NoError) {
        const QString msg = reply->errorString();
        qWarning() << "HttpClient: network error:" << msg;
        Q_EMIT errorOccurred(msg);
        return;
    }

    const QByteArray body = reply->readAll();
    const ParsedResponse parsed = parseResponse(body, expectList);
    if (!parsed.ok) {
        qWarning() << "HttpClient:" << parsed.error << "body:" << body.left(200);
        Q_EMIT errorOccurred(parsed.error);
        return;
    }

    if (!expectList) {
        return; // 计数等无数据接口
    }

    Q_EMIT sigShowData(parsed.datas);

    // 与 TCP 一致：仅第一页回传总数
    if (parsed.hasTotal) {
        Q_EMIT sigSearchTotalCount(parsed.totalCount);
    }
}

/**
 * @brief 解析服务端返回的 JSON 数据
 * @param body 响应正文
 * @param expectList 期望接收的数据标识列表
 * @return 处理结果
 */
HttpClient::ParsedResponse HttpClient::parseResponse(const QByteArray &body, bool expectList)
{
    ParsedResponse result;

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        result.error = QStringLiteral("bad JSON response");
        return result;
    }

    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("code")).toInt(-1) != 0) {
        result.error = root.value(QStringLiteral("message")).toString(QStringLiteral("api error"));
        return result;
    }

    result.ok = true;
    result.hasTotal = root.contains(QStringLiteral("count"));
    if (result.hasTotal) {
        result.totalCount = root.value(QStringLiteral("count")).toInt();
    }
    if (!expectList) {
        return result;
    }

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
        result.datas << d;
    }
    return result;
}
