#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>

#include "download/httpclient.h"

namespace {

// 极简本地 HTTP 服务：收到完整请求后返回固定 JSON，用于端到端验证请求路径与查询串编码。
class MiniHttpServer : public QTcpServer
{
public:
    QByteArray responseBody = QByteArrayLiteral("{\"code\":0,\"list\":[],\"count\":0}");
    QByteArray lastRequest;

    MiniHttpServer()
    {
        connect(this, &QTcpServer::newConnection, this, [this]() {
            while (hasPendingConnections()) {
                QTcpSocket *socket = nextPendingConnection();
                connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
                    QByteArray data = socket->property("buf").toByteArray();
                    data += socket->readAll();
                    socket->setProperty("buf", data);
                    const int headerEnd = data.indexOf("\r\n\r\n");
                    if (headerEnd < 0) {
                        return;
                    }
                    lastRequest = data;
                    const QByteArray response =
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Type: application/json\r\n"
                            "Content-Length: " + QByteArray::number(responseBody.size()) + "\r\n"
                            "Connection: close\r\n\r\n" + responseBody;
                    socket->write(response);
                    socket->flush();
                    socket->disconnectFromHost();
                });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }
};

} // namespace

class TestHttpClient : public QObject
{
    Q_OBJECT

private slots:
    void recommendUrl()
    {
        bool expectList = false;
        QString error;
        const QUrl url = HttpClient::buildCommandUrl(
                    QStringLiteral("http://server.fantacy.online:26669"),
                    QByteArrayLiteral("GET_VIDEO_RECOMMEND|3"), &expectList, &error);
        QVERIFY2(url.isValid(), qPrintable(error));
        QVERIFY(error.isEmpty());
        QVERIFY(expectList);
        QCOMPARE(url.path(), QStringLiteral("/api/videos/recommend"));
        QCOMPARE(url.query(), QStringLiteral("page=3"));

        // 页码非法/缺失时回退到第 1 页
        const QUrl url0 = HttpClient::buildCommandUrl(
                    QStringLiteral("http://h:26669"), QByteArrayLiteral("GET_VIDEO_RECOMMEND|0"), &expectList);
        QCOMPARE(url0.query(), QStringLiteral("page=1"));
        const QUrl urlMissing = HttpClient::buildCommandUrl(
                    QStringLiteral("http://h:26669"), QByteArrayLiteral("GET_VIDEO_RECOMMEND"), &expectList);
        QCOMPARE(urlMissing.query(), QStringLiteral("page=1"));
    }

    void videoListUrlEncoding()
    {
        bool expectList = false;
        QString error;
        const QUrl url = HttpClient::buildCommandUrl(
                    QStringLiteral("http://h:26669"),
                    QByteArrayLiteral("GET_VIDEO_LIST|girl|2"), &expectList, &error);
        QVERIFY(url.isValid());
        QVERIFY(expectList);
        QCOMPARE(url.path(), QStringLiteral("/api/videos"));
        QCOMPARE(url.query(), QStringLiteral("keyword=girl&page=2"));

        // '+'、空格、中文、'&'、'=' 都必须正确编码，不能被服务端当成空格
        const QUrl special = HttpClient::buildCommandUrl(
                    QStringLiteral("http://h:26669"),
                    QByteArrayLiteral("GET_VIDEO_LIST|C++ 中文&x=1|1"));
        const QUrlQuery query(special);
        QCOMPARE(query.queryItemValue(QStringLiteral("keyword"), QUrl::FullyDecoded),
                 QStringLiteral("C++ 中文&x=1"));
        QCOMPARE(query.queryItemValue(QStringLiteral("page"), QUrl::FullyDecoded),
                 QStringLiteral("1"));
        QVERIFY2(special.toEncoded().contains("keyword=C%2B%2B%20"), special.toEncoded().constData());
        QVERIFY2(!special.toEncoded().contains('+'), special.toEncoded().constData());

        // 百分号本身也要能被正确往返
        const QUrl percent = HttpClient::buildCommandUrl(
                    QStringLiteral("http://h:26669"), QByteArrayLiteral("GET_VIDEO_LIST|100%|1"));
        QCOMPARE(QUrlQuery(percent).queryItemValue(QStringLiteral("keyword"), QUrl::FullyDecoded),
                 QStringLiteral("100%"));

        // '|' 在第一个分隔符后被当作页码，这里只验证普通关键词
        const QUrl emptyKeyword = HttpClient::buildCommandUrl(
                    QStringLiteral("http://h:26669"), QByteArrayLiteral("GET_VIDEO_LIST||1"));
        QCOMPARE(QUrlQuery(emptyKeyword).queryItemValue(QStringLiteral("keyword"), QUrl::FullyDecoded),
                 QString());
    }

    void countAddUrl()
    {
        bool expectList = true;
        QString error;
        const QUrl url = HttpClient::buildCommandUrl(
                    QStringLiteral("http://h:26669"),
                    QByteArrayLiteral("VIDEO_COUNT_ADD|4fc463d6ef4cfe7a6c5a12541b8268f5"),
                    &expectList, &error);
        QVERIFY(url.isValid());
        QVERIFY(!expectList);
        QCOMPARE(url.path(), QStringLiteral("/api/videos/download"));
        QCOMPARE(url.query(), QStringLiteral("md5=4fc463d6ef4cfe7a6c5a12541b8268f5"));
    }

    void invalidCommandAndBase()
    {
        bool expectList = true;
        QString error;
        const QUrl url = HttpClient::buildCommandUrl(
                    QStringLiteral("http://h:26669"), QByteArrayLiteral("UNKNOWN|1"), &expectList, &error);
        QVERIFY(!url.isValid());
        QVERIFY(error.contains("unsupported command"));

        error.clear();
        const QUrl badBase = HttpClient::buildCommandUrl(
                    QString(), QByteArrayLiteral("GET_VIDEO_RECOMMEND|1"), &expectList, &error);
        QVERIFY(!badBase.isValid());
        QVERIFY(!error.isEmpty());
    }

    void parseVideoListResponse()
    {
        const QByteArray body = QByteArrayLiteral(
            "{"
            "\"code\":0,"
            "\"count\":1616,"
            "\"list\":["
            "{\"md5\":\"abc123\",\"name\":\"Blue Sky\",\"description\":\"desc\","
            "\"category\":\"mp4\",\"author\":\"unknown\",\"fileName\":\"2944773634.mp4\","
            "\"downloadPath\":\"http://x/2944773634.mp4\",\"downloadCount\":257,"
            "\"fileSize\":2619431,\"width\":3840,\"height\":2160,"
            "\"pictureBase64\":\"UE5HREFUQQ==\"},"
            "{\"md5\":\"def456\",\"name\":\"\",\"fileSize\":0,\"width\":0,\"height\":0}"
            "]}");
        const HttpClient::ParsedResponse resp = HttpClient::parseResponse(body, true);
        QVERIFY2(resp.ok, qPrintable(resp.error));
        QVERIFY(resp.error.isEmpty());
        QVERIFY(resp.hasTotal);
        QCOMPARE(resp.totalCount, 1616);
        QCOMPARE(resp.datas.size(), 2);

        const VideoData &d = resp.datas.at(0);
        QCOMPARE(d.md5, QStringLiteral("abc123"));
        QCOMPARE(d.name, QStringLiteral("Blue Sky"));
        QCOMPARE(d.description, QStringLiteral("desc"));
        QCOMPARE(d.category, QStringLiteral("mp4"));
        QCOMPARE(d.author, QStringLiteral("unknown"));
        QCOMPARE(d.fileName, QStringLiteral("2944773634.mp4"));
        QCOMPARE(d.downloadPath, QStringLiteral("http://x/2944773634.mp4"));
        QCOMPARE(d.downloadCount, 257);
        QCOMPARE(d.filesize, qint64(2619431));
        QCOMPARE(d.width, 3840);
        QCOMPARE(d.height, 2160);
        QCOMPARE(d.picture, QByteArrayLiteral("PNGDATA"));

        const VideoData &e = resp.datas.at(1);
        QCOMPARE(e.md5, QStringLiteral("def456"));
        QVERIFY(e.name.isEmpty());
        QVERIFY(e.picture.isEmpty());
    }

    void parseCountAndNoListResponse()
    {
        const QByteArray body = QByteArrayLiteral("{\"code\":0,\"message\":\"ok\"}");
        const HttpClient::ParsedResponse resp = HttpClient::parseResponse(body, false);
        QVERIFY(resp.ok);
        QVERIFY(!resp.hasTotal);
        QVERIFY(resp.datas.isEmpty());

        const HttpClient::ParsedResponse respList = HttpClient::parseResponse(body, true);
        QVERIFY(respList.ok);
        QVERIFY(respList.datas.isEmpty());
        QVERIFY(!respList.hasTotal);

        const HttpClient::ParsedResponse empty = HttpClient::parseResponse(
                    QByteArrayLiteral("{\"code\":0,\"list\":[],\"count\":0}"), true);
        QVERIFY(empty.ok);
        QVERIFY(empty.hasTotal);
        QCOMPARE(empty.totalCount, 0);
        QVERIFY(empty.datas.isEmpty());
    }

    void parseErrorResponses()
    {
        const HttpClient::ParsedResponse badJson = HttpClient::parseResponse(
                    QByteArrayLiteral("<html>502 Bad Gateway</html>"), true);
        QVERIFY(!badJson.ok);
        QCOMPARE(badJson.error, QStringLiteral("bad JSON response"));

        const HttpClient::ParsedResponse badArray = HttpClient::parseResponse(
                    QByteArrayLiteral("[1,2,3]"), true);
        QVERIFY(!badArray.ok);
        QCOMPARE(badArray.error, QStringLiteral("bad JSON response"));

        const HttpClient::ParsedResponse apiErr = HttpClient::parseResponse(
                    QByteArrayLiteral("{\"code\":1001,\"message\":\"db busy\"}"), true);
        QVERIFY(!apiErr.ok);
        QCOMPARE(apiErr.error, QStringLiteral("db busy"));

        const HttpClient::ParsedResponse apiErrNoMsg = HttpClient::parseResponse(
                    QByteArrayLiteral("{\"code\":1}"), false);
        QVERIFY(!apiErrNoMsg.ok);
        QCOMPARE(apiErrNoMsg.error, QStringLiteral("api error"));
    }

    void liveRequestSignalsAndWireEncoding()
    {
        MiniHttpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        server.responseBody = QByteArrayLiteral(
            "{\"code\":0,\"count\":1,\"list\":[{\"md5\":\"m1\",\"name\":\"N\","
            "\"fileSize\":10,\"width\":100,\"height\":200}]}");

        HttpClient client(QStringLiteral("127.0.0.1"), server.serverPort());
        QSignalSpy dataSpy(&client, &HttpClient::sigShowData);
        QSignalSpy countSpy(&client, &HttpClient::sigSearchTotalCount);
        QSignalSpy errSpy(&client, &HttpClient::errorOccurred);

        client.sendData(QByteArrayLiteral("GET_VIDEO_LIST|Ctrl+Z|2"));

        QTRY_VERIFY_WITH_TIMEOUT(dataSpy.count() >= 1 || errSpy.count() >= 1, 5000);
        QCOMPARE(errSpy.count(), 0);
        QCOMPARE(dataSpy.count(), 1);
        QCOMPARE(countSpy.count(), 1);
        QCOMPARE(countSpy.takeFirst().at(0).toInt(), 1);

        const QList<VideoData> datas = dataSpy.takeFirst().at(0).value<QList<VideoData>>();
        QCOMPARE(datas.size(), 1);
        QCOMPARE(datas.at(0).md5, QStringLiteral("m1"));
        QCOMPARE(datas.at(0).name, QStringLiteral("N"));
        QCOMPARE(datas.at(0).filesize, qint64(10));

        // 服务端实际收到的请求行中 '+' 必须编码为 %2B
        QVERIFY2(server.lastRequest.startsWith("GET /api/videos?keyword=Ctrl%2BZ&page=2 "),
                 server.lastRequest.left(120).constData());
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestHttpClient tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_httpclient.moc"
