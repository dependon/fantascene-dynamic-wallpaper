#include <QtTest>
#include <QElapsedTimer>
#include <QFile>
#include <QHostAddress>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>

#include "download/httpdownloader.h"

namespace {

// 极简本地 HTTP 服务：按模式返回正常文件 / 302 重定向 / 404 / 截断响应 / 停滞连接。
class MockHttpServer : public QTcpServer
{
public:
    enum Mode {
        Ok,
        Redirect,
        NotFound,
        Truncated,
        Stall
    };

    Mode mode = Ok;
    QByteArray payload;
    QStringList paths;

    MockHttpServer()
    {
        connect(this, &QTcpServer::newConnection, this, [this]() {
            while (hasPendingConnections()) {
                QTcpSocket *socket = nextPendingConnection();
                connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
                    QByteArray buf = socket->property("buf").toByteArray();
                    buf += socket->readAll();
                    socket->setProperty("buf", buf);
                    if (socket->property("handled").toBool()) {
                        return;
                    }
                    const int headerEnd = buf.indexOf("\r\n\r\n");
                    if (headerEnd < 0) {
                        return;
                    }
                    socket->setProperty("handled", true);

                    const QByteArray requestLine = buf.left(buf.indexOf("\r\n"));
                    const QList<QByteArray> parts = requestLine.split(' ');
                    const QString path = parts.size() >= 2
                            ? QString::fromLatin1(parts.at(1))
                            : QString();
                    paths << path;

                    respond(socket, path);
                });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }

private:
    void sendHeaders(QTcpSocket *socket, const QByteArray &status,
                     const QByteArray &extraHeaders, qint64 contentLength)
    {
        QByteArray head = "HTTP/1.1 " + status + "\r\n";
        head += "Content-Length: " + QByteArray::number(contentLength) + "\r\n";
        head += extraHeaders;
        head += "Connection: close\r\n\r\n";
        socket->write(head);
    }

    void respond(QTcpSocket *socket, const QString &path)
    {
        if (mode == Redirect && path == QLatin1String("/start.mp4")) {
            sendHeaders(socket, "302 Found", "Location: /final.mp4\r\n", 0);
            socket->flush();
            socket->disconnectFromHost();
            return;
        }
        if (mode == NotFound) {
            const QByteArray body = QByteArrayLiteral("not found");
            sendHeaders(socket, "404 Not Found", "Content-Type: text/plain\r\n", body.size());
            socket->write(body);
            socket->flush();
            socket->disconnectFromHost();
            return;
        }
        if (mode == Truncated) {
            // 声明完整长度，只发一部分就断开，模拟下载中途断流
            sendHeaders(socket, "200 OK", "Content-Type: video/mp4\r\n", payload.size() + 5000);
            socket->write(payload.left(1000));
            socket->flush();
            socket->disconnectFromHost();
            return;
        }
        if (mode == Stall) {
            // 先发响应头与少量数据，然后一直不结束，用于测试取消
            sendHeaders(socket, "200 OK", "Content-Type: video/mp4\r\n", payload.size() + 5000);
            socket->write(payload.left(1024));
            socket->flush();
            return;
        }
        sendHeaders(socket, "200 OK", "Content-Type: video/mp4\r\n", payload.size());
        socket->write(payload);
        socket->flush();
        socket->disconnectFromHost();
    }
};

QByteArray makePayload(int size)
{
    QByteArray data;
    data.resize(size);
    for (int i = 0; i < size; ++i) {
        data[i] = static_cast<char>((i * 31 + 7) % 251);
    }
    return data;
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}

} // namespace

class TestHttpDownloader : public QObject
{
    Q_OBJECT

private:
    QString urlFor(const MockHttpServer &server, const QString &path) const
    {
        return QStringLiteral("http://127.0.0.1:%1%2").arg(server.serverPort()).arg(path);
    }

private slots:
    // 正常下载：流式写盘、进度信号、完成后原子改名、覆盖旧目标文件、不残留 .part
    void successfulDownloadWritesFileAndReportsProgress()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("video.mp4"));
        {
            QFile old(target);
            QVERIFY(old.open(QIODevice::WriteOnly));
            old.write("OLD-CONTENT");
        }

        MockHttpServer server;
        server.mode = MockHttpServer::Ok;
        server.payload = makePayload(200 * 1024);
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        HttpDownloader downloader;
        QSignalSpy progressSpy(&downloader, &HttpDownloader::progress);

        qint64 downloaded = -1;
        qint64 total = -1;
        QString error = QStringLiteral("unset");
        bool cancelled = true;
        const bool ok = downloader.download(urlFor(server, QStringLiteral("/ok.mp4")),
                                            target, &downloaded, &total, &error, &cancelled);
        QVERIFY2(ok, qPrintable(error));
        QVERIFY(error.isEmpty());
        QVERIFY(!cancelled);
        QCOMPARE(downloaded, qint64(server.payload.size()));
        QCOMPARE(total, qint64(server.payload.size()));
        QVERIFY(!QFile::exists(target + QStringLiteral(".part")));
        QCOMPARE(readFile(target), server.payload);

        QVERIFY(server.paths.contains(QStringLiteral("/ok.mp4")));

        // 至少收到一次进度，且最终进度到达 100%
        QVERIFY2(progressSpy.count() >= 1, "没有收到 progress 信号");
        bool sawComplete = false;
        for (const QList<QVariant> &args : progressSpy) {
            if (args.at(0).toLongLong() == server.payload.size()
                    && args.at(1).toLongLong() == server.payload.size()) {
                sawComplete = true;
            }
        }
        QVERIFY2(sawComplete, "进度信号未到达 100%");
    }

    // 301/302 重定向：自动跟随并下载最终资源
    void followsRedirect()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("redirect.mp4"));

        MockHttpServer server;
        server.mode = MockHttpServer::Redirect;
        server.payload = makePayload(64 * 1024);
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        HttpDownloader downloader;
        qint64 downloaded = 0;
        qint64 total = 0;
        QString error;
        bool cancelled = false;
        const bool ok = downloader.download(urlFor(server, QStringLiteral("/start.mp4")),
                                            target, &downloaded, &total, &error, &cancelled);
        QVERIFY2(ok, qPrintable(error));
        QVERIFY(error.isEmpty());
        QCOMPARE(readFile(target), server.payload);
        QVERIFY(server.paths.contains(QStringLiteral("/start.mp4")));
        QVERIFY(server.paths.contains(QStringLiteral("/final.mp4")));
        QVERIFY(!QFile::exists(target + QStringLiteral(".part")));
    }

    // HTTP 404：返回失败和错误信息，不覆盖已有目标文件，不残留 .part
    void httpErrorKeepsExistingTargetAndCleansPart()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("keep.mp4"));
        {
            QFile old(target);
            QVERIFY(old.open(QIODevice::WriteOnly));
            old.write("KEEP-ME");
        }

        MockHttpServer server;
        server.mode = MockHttpServer::NotFound;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        HttpDownloader downloader;
        qint64 downloaded = 0;
        qint64 total = 0;
        QString error;
        bool cancelled = true;
        const bool ok = downloader.download(urlFor(server, QStringLiteral("/missing.mp4")),
                                            target, &downloaded, &total, &error, &cancelled);
        QVERIFY(!ok);
        QVERIFY(!error.isEmpty());
        QVERIFY(!cancelled);
        QVERIFY2(error.contains(QStringLiteral("404"))
                         || error.contains(QStringLiteral("Not Found"), Qt::CaseInsensitive),
                 qPrintable(error));
        QVERIFY(!QFile::exists(target + QStringLiteral(".part")));
        QCOMPARE(readFile(target), QByteArrayLiteral("KEEP-ME"));
    }

    // 下载中途断流（收到字节数 < Content-Length）：判定失败并清理，不留下半截文件
    void truncatedResponseLeavesNoPartialFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("truncated.mp4"));

        MockHttpServer server;
        server.mode = MockHttpServer::Truncated;
        server.payload = makePayload(200 * 1024);
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        HttpDownloader downloader;
        qint64 downloaded = 0;
        qint64 total = 0;
        QString error;
        bool cancelled = false;
        const bool ok = downloader.download(urlFor(server, QStringLiteral("/truncated.mp4")),
                                            target, &downloaded, &total, &error, &cancelled);
        QVERIFY(!ok);
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFile::exists(target));
        QVERIFY(!QFile::exists(target + QStringLiteral(".part")));
    }

    // 下载中取消：及时退出，返回 cancelled=true，清理临时文件
    void cancelAbortsAndCleansUp()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("cancelled.mp4"));

        MockHttpServer server;
        server.mode = MockHttpServer::Stall;
        server.payload = makePayload(200 * 1024);
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        HttpDownloader downloader;
        QTimer::singleShot(200, &downloader, &HttpDownloader::cancel);

        QElapsedTimer elapsed;
        elapsed.start();
        qint64 downloaded = 0;
        qint64 total = 0;
        QString error;
        bool cancelled = false;
        const bool ok = downloader.download(urlFor(server, QStringLiteral("/stall.mp4")),
                                            target, &downloaded, &total, &error, &cancelled);
        QVERIFY(!ok);
        QVERIFY(cancelled);
        QVERIFY2(elapsed.elapsed() < 5000, "取消后没有及时结束下载");
        QVERIFY(!QFile::exists(target));
        QVERIFY(!QFile::exists(target + QStringLiteral(".part")));
    }

    // 目标目录不存在时快速失败，给出可读错误
    void invalidTargetDirectoryFailsFast()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("no/such/dir/video.mp4"));

        HttpDownloader downloader;
        qint64 downloaded = 0;
        qint64 total = 0;
        QString error;
        bool cancelled = false;
        const bool ok = downloader.download(QStringLiteral("http://127.0.0.1:1/x.mp4"),
                                            target, &downloaded, &total, &error, &cancelled);
        QVERIFY(!ok);
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFile::exists(target + QStringLiteral(".part")));
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestHttpDownloader tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_httpdownloader.moc"
