#include <QtTest>
#include <QFile>
#include <QHostAddress>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>

#include "download/downloadmanager.h"

namespace {

// 极简本地 HTTP 服务：正常返回固定 payload 或 404。
class MockHttpServer : public QTcpServer
{
public:
    QByteArray payload;
    bool notFound = false;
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
                    paths << (parts.size() >= 2 ? QString::fromLatin1(parts.at(1)) : QString());

                    if (notFound) {
                        const QByteArray body = QByteArrayLiteral("missing");
                        const QByteArray head =
                                "HTTP/1.1 404 Not Found\r\n"
                                "Content-Length: " + QByteArray::number(body.size()) + "\r\n"
                                "Connection: close\r\n\r\n";
                        socket->write(head + body);
                    } else {
                        const QByteArray head =
                                "HTTP/1.1 200 OK\r\n"
                                "Content-Type: video/mp4\r\n"
                                "Content-Length: " + QByteArray::number(payload.size()) + "\r\n"
                                "Connection: close\r\n\r\n";
                        socket->write(head + payload);
                    }
                    socket->flush();
                    socket->disconnectFromHost();
                });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }
};

QByteArray makePayload(int size)
{
    QByteArray data;
    data.resize(size);
    for (int i = 0; i < size; ++i) {
        data[i] = static_cast<char>((i * 17 + 3) % 241);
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

DownloadInfo makeBuiltinInfo(const QString &url, const QString &target)
{
    DownloadInfo info;
    info.url = url;
    info.outputFilePath = target;
    info.useBuiltin = true;
    info.extraPath = QStringLiteral("task-key");
    return info;
}

} // namespace

class TestDownloadManager : public QObject
{
    Q_OBJECT

private slots:
    // 内置下载全链路：不配置外部 program，仍能通过 HttpDownloader 完成；
    // 依次发出 downloadStarted / downloadProgress / downloadFinished
    void builtinDownloadEmitsSignalsAndWritesFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("builtin.mp4"));
        const QByteArray payload = makePayload(128 * 1024);

        MockHttpServer server;
        server.payload = payload;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        DownloadManager manager;
        QSignalSpy startedSpy(&manager, &DownloadManager::downloadStarted);
        QSignalSpy progressSpy(&manager, &DownloadManager::downloadProgress);
        QSignalSpy finishedSpy(&manager, &DownloadManager::downloadFinished);
        QSignalSpy errorSpy(&manager, &DownloadManager::downloadError);

        const QString url = QStringLiteral("http://127.0.0.1:%1/builtin.mp4").arg(server.serverPort());
        manager.enqueue(makeBuiltinInfo(url, target));

        QTRY_VERIFY_WITH_TIMEOUT(finishedSpy.count() == 1 || errorSpy.count() == 1, 10000);
        QCOMPARE(errorSpy.count(), 0);
        QCOMPARE(finishedSpy.count(), 1);
        QCOMPARE(startedSpy.count(), 1);

        // 任务元信息在 started 与 finished 之间保持
        const DownloadInfo started = startedSpy.takeFirst().at(0).value<DownloadInfo>();
        QVERIFY(started.useBuiltin);
        QCOMPARE(started.extraPath, QStringLiteral("task-key"));

        const DownloadInfo done = finishedSpy.takeFirst().at(0).value<DownloadInfo>();
        QVERIFY(done.bDownloaded);
        QCOMPARE(done.downloadedBytes, qint64(payload.size()));
        QCOMPARE(done.totalBytes, qint64(payload.size()));
        QCOMPARE(readFile(target), payload);
        QVERIFY(!QFile::exists(target + QStringLiteral(".part")));
        QVERIFY(server.paths.contains(QStringLiteral("/builtin.mp4")));

        QVERIFY2(progressSpy.count() >= 1, "没有收到 downloadProgress 信号");
        const QList<QVariant> lastProgress = progressSpy.last();
        QCOMPARE(lastProgress.at(0).value<DownloadInfo>().outputFilePath, target);
        QCOMPARE(lastProgress.at(1).toLongLong(), qint64(payload.size()));
        QCOMPARE(lastProgress.at(2).toLongLong(), qint64(payload.size()));
    }

    // 内置下载失败：发出 downloadError + 可读错误信息，不留残file
    void builtinDownloadFailureEmitsErrorAndCleansUp()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("fail.mp4"));

        MockHttpServer server;
        server.notFound = true;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        DownloadManager manager;
        QSignalSpy startedSpy(&manager, &DownloadManager::downloadStarted);
        QSignalSpy finishedSpy(&manager, &DownloadManager::downloadFinished);
        QSignalSpy errorSpy(&manager, &DownloadManager::downloadError);

        const QString url = QStringLiteral("http://127.0.0.1:%1/missing.mp4").arg(server.serverPort());
        manager.enqueue(makeBuiltinInfo(url, target));

        QTRY_VERIFY_WITH_TIMEOUT(finishedSpy.count() == 1 || errorSpy.count() == 1, 10000);
        QCOMPARE(finishedSpy.count(), 0);
        QCOMPARE(errorSpy.count(), 1);
        QCOMPARE(startedSpy.count(), 1);

        const QList<QVariant> args = errorSpy.takeFirst();
        QCOMPARE(args.at(0).value<DownloadInfo>().outputFilePath, target);
        const QString errorMessage = args.at(1).toString();
        QVERIFY(!errorMessage.isEmpty());
        QVERIFY2(errorMessage.contains(QStringLiteral("404"))
                         || errorMessage.contains(QStringLiteral("Not Found"), Qt::CaseInsensitive),
                 qPrintable(errorMessage));
        QVERIFY(!QFile::exists(target));
        QVERIFY(!QFile::exists(target + QStringLiteral(".part")));
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestDownloadManager tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_downloadmanager.moc"
