#include <QtTest>
#include <QHostAddress>
#include <QMap>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>

#include "download/uploadclient.h"

namespace {

// 极简本地 HTTP 服务：读取完整请求（含 Content-Length 指定 body）后返回预设 JSON。
class MockHttpServer : public QTcpServer
{
public:
    QByteArray responseBody = QByteArrayLiteral(
        "{\"code\":0,\"message\":\"ok\",\"md5\":\"d41d8cd98f00b204e9800998ecf8427e\",\"id\":12}");
    QList<QByteArray> requests;

    MockHttpServer()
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
                    int contentLength = 0;
                    const QList<QByteArray> headerLines = data.left(headerEnd).split('\n');
                    for (const QByteArray &raw : headerLines) {
                        const QByteArray line = raw.trimmed();
                        if (line.toLower().startsWith("content-length:")) {
                            contentLength = line.mid(line.indexOf(':') + 1).trimmed().toInt();
                        }
                    }
                    if (data.size() < headerEnd + 4 + contentLength) {
                        return;
                    }
                    requests << data;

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

UploadClient::Meta makeMeta()
{
    UploadClient::Meta meta;
    meta.name = QStringLiteral("测试视频");
    meta.description = QStringLiteral("unit test upload");
    meta.category = QStringLiteral("test");
    meta.author = QStringLiteral("tester");
    meta.submitter = QStringLiteral("client");
    return meta;
}

} // namespace

class TestUploadClient : public QObject
{
    Q_OBJECT

private slots:
    void nonexistentFileFailsFast()
    {
        UploadClient client(QStringLiteral("127.0.0.1"), 1);
        QSignalSpy spy(&client, &UploadClient::sigUploadResult);
        client.uploadFile(QStringLiteral("/definitely/not/exists/video.mp4"), makeMeta());
        QCOMPARE(spy.count(), 1);
        const QList<QVariant> args = spy.takeFirst();
        QCOMPARE(args.at(0).toBool(), false);
        QVERIFY(args.at(1).toString().contains(QStringLiteral("无法打开文件")));
        QVERIFY(args.at(2).toString().isEmpty());
        QCOMPARE(args.at(3).toInt(), 0);
    }

    void oversizedFileRejectedBeforeNetwork()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("big.mp4");
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            // 稀疏文件：不实际占用磁盘，只用文件大小触发 300MB 上限校验
            QVERIFY(f.resize(301LL * 1024 * 1024));
        }
        QCOMPARE(QFileInfo(path).size(), 301LL * 1024 * 1024);

        UploadClient client(QStringLiteral("127.0.0.1"), 1);
        QSignalSpy spy(&client, &UploadClient::sigUploadResult);
        client.uploadFile(path, makeMeta());
        QCOMPARE(spy.count(), 1);
        const QList<QVariant> args = spy.takeFirst();
        QCOMPARE(args.at(0).toBool(), false);
        QVERIFY(args.at(1).toString().contains(QStringLiteral("300MB")));
    }

    void uploadUrlSendsJsonAndHandlesSuccess()
    {
        MockHttpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        UploadClient client(QStringLiteral("127.0.0.1"), server.serverPort());
        QSignalSpy spy(&client, &UploadClient::sigUploadResult);
        client.uploadUrl(QStringLiteral("https://example.com/video.mp4"), makeMeta());

        QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
        const QList<QVariant> args = spy.takeFirst();
        QCOMPARE(args.at(0).toBool(), true);
        QCOMPARE(args.at(1).toString(), QStringLiteral("提交成功，等待审核"));
        QCOMPARE(args.at(2).toString(), QStringLiteral("d41d8cd98f00b204e9800998ecf8427e"));
        QCOMPARE(args.at(3).toInt(), 12);

        QCOMPARE(server.requests.size(), 1);
        const QByteArray req = server.requests.first();
        QVERIFY2(req.startsWith("POST /api/upload HTTP/1.1"), req.left(80).constData());
        QVERIFY(req.contains("application/json"));
        QVERIFY(req.contains("\"name\""));
        QVERIFY(req.contains(QStringLiteral("测试视频").toUtf8()));
        QVERIFY(req.contains("\"downloadPath\""));
        QVERIFY(req.contains("https://example.com/video.mp4"));
        QVERIFY(req.contains("\"submitter\""));
    }

    // 回归测试：异步 multipart 上传时文件对象不能被提前销毁（2.1.7-1 曾因此崩溃）
    void uploadFileSendsMultipartAndSurvivesAsyncRead()
    {
        MockHttpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("sample.mp4");
        QByteArray payload;
        payload.reserve(4096);
        for (int i = 0; i < 256; ++i) {
            payload += "ABCDEFGHIJKLMNOP";
        }
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            QCOMPARE(f.write(payload), payload.size());
        }

        UploadClient client(QStringLiteral("127.0.0.1"), server.serverPort());
        QSignalSpy spy(&client, &UploadClient::sigUploadResult);
        client.uploadFile(path, makeMeta());

        QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
        const QList<QVariant> args = spy.takeFirst();
        QCOMPARE(args.at(0).toBool(), true);
        QCOMPARE(args.at(3).toInt(), 12);

        QCOMPARE(server.requests.size(), 1);
        const QByteArray req = server.requests.first();
        QVERIFY(req.contains("multipart/form-data; boundary="));
        QVERIFY(req.contains("filename=\"sample.mp4\""));
        QVERIFY(req.contains("name=\"description\""));
        QVERIFY(req.contains("unit test upload"));
        // 文件内容必须完整出现在请求体里
        QVERIFY(req.contains("ABCDEFGHIJKLMNOP"));
        QVERIFY(req.size() > payload.size());
    }

    void serverBusinessErrorPropagatesMessage()
    {
        MockHttpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        server.responseBody = QByteArrayLiteral("{\"code\":1002,\"message\":\"bad url\"}");

        UploadClient client(QStringLiteral("127.0.0.1"), server.serverPort());
        QSignalSpy spy(&client, &UploadClient::sigUploadResult);
        client.uploadUrl(QStringLiteral("ftp://example.com/x.mp4"), makeMeta());

        QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
        const QList<QVariant> args = spy.takeFirst();
        QCOMPARE(args.at(0).toBool(), false);
        QCOMPARE(args.at(1).toString(), QStringLiteral("bad url"));
        QVERIFY(args.at(2).toString().isEmpty());
        QCOMPARE(args.at(3).toInt(), 0);
    }

    void serverInvalidJsonReportsParseFailure()
    {
        MockHttpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        server.responseBody = QByteArrayLiteral("<html>oops</html>");

        UploadClient client(QStringLiteral("127.0.0.1"), server.serverPort());
        QSignalSpy spy(&client, &UploadClient::sigUploadResult);
        client.uploadUrl(QStringLiteral("https://example.com/video.mp4"), makeMeta());

        QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
        const QList<QVariant> args = spy.takeFirst();
        QCOMPARE(args.at(0).toBool(), false);
        QCOMPARE(args.at(1).toString(), QStringLiteral("响应解析失败"));
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestUploadClient tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_uploadclient.moc"
