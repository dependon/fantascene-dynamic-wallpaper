#include <QtTest>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QTemporaryDir>

#include "utils/clientutils.h"

class TestClientUtils : public QObject
{
    Q_OBJECT

private:
    static void savePng(const QString &path, const QImage &img)
    {
        QVERIFY2(img.save(path, "PNG"), qPrintable(path));
    }

    static QImage makeLegacyPlaceholder()
    {
        QImage img(256, 144, QImage::Format_RGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        p.fillRect(QRect(20, 40, 216, 64), QColor(255, 0, 0));
        return img;
    }

    static QImage makeNewPlaceholder()
    {
        // 新占位图背景 #E9EEF6，不再满足“纯白底”判定条件
        QImage img(256, 144, QImage::Format_RGB32);
        img.fill(QColor(0xE9, 0xEE, 0xF6));
        QPainter p(&img);
        p.setPen(QColor(0x9A, 0xA5, 0xB4));
        p.drawText(img.rect(), Qt::AlignCenter, QStringLiteral("视频"));
        return img;
    }

    static QImage makeRealThumbnail()
    {
        QImage img(256, 144, QImage::Format_RGB32);
        img.fill(QColor(30, 60, 90));
        QPainter p(&img);
        p.fillRect(QRect(10, 10, 60, 60), QColor(255, 0, 0));
        return img;
    }

private slots:
    void md5Hex()
    {
        QCOMPARE(ClientUtils::md5Hex(QByteArrayLiteral("abc")),
                 QStringLiteral("900150983cd24fb0d6963f7d28e17f72"));
        QCOMPARE(ClientUtils::md5Hex(QByteArray()),
                 QStringLiteral("d41d8cd98f00b204e9800998ecf8427e"));
    }

    void legacyPlaceholderDetection()
    {
        QVERIFY(ClientUtils::isLegacyPlaceholderThumbnail(makeLegacyPlaceholder()));
        QVERIFY(!ClientUtils::isLegacyPlaceholderThumbnail(makeNewPlaceholder()));
        QVERIFY(!ClientUtils::isLegacyPlaceholderThumbnail(makeRealThumbnail()));

        QImage white = makeLegacyPlaceholder();
        QImage wrongSize = white.copy(0, 0, 128, 144);
        QVERIFY(!ClientUtils::isLegacyPlaceholderThumbnail(wrongSize));
        QVERIFY(!ClientUtils::isLegacyPlaceholderThumbnail(QImage()));
    }

    void cleanupLegacyPlaceholders()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString legacy1 = dir.filePath("legacy1.png");
        const QString legacy2 = dir.filePath("legacy2.png");
        const QString realThumb = dir.filePath("real.png");
        const QString newPlaceholder = dir.filePath("new.png");
        const QString corrupt = dir.filePath("corrupt.png");
        const QString other = dir.filePath("keep.txt");

        savePng(legacy1, makeLegacyPlaceholder());
        savePng(legacy2, makeLegacyPlaceholder());
        savePng(realThumb, makeRealThumbnail());
        savePng(newPlaceholder, makeNewPlaceholder());
        {
            QFile f(corrupt);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("not a png");
        }
        {
            QFile f(other);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("keep");
        }

        QCOMPARE(ClientUtils::cleanupLegacyPlaceholderThumbnails(dir.path()), 2);
        QVERIFY(!QFile::exists(legacy1));
        QVERIFY(!QFile::exists(legacy2));
        QVERIFY(QFile::exists(realThumb));
        QVERIFY(QFile::exists(newPlaceholder));
        QVERIFY(QFile::exists(corrupt));
        QVERIFY(QFile::exists(other));
        // 再次清理不应误删
        QCOMPARE(ClientUtils::cleanupLegacyPlaceholderThumbnails(dir.path()), 0);
        QVERIFY(QFile::exists(realThumb));

        // 目录不存在返回 0
        QCOMPARE(ClientUtils::cleanupLegacyPlaceholderThumbnails(dir.filePath("missing")), 0);
    }

    void playlistIntervalFormatting()
    {
        QCOMPARE(ClientUtils::formatPlaylistInterval(0), QStringLiteral("未设置"));
        QCOMPARE(ClientUtils::formatPlaylistInterval(-10), QStringLiteral("未设置"));
        QCOMPARE(ClientUtils::formatPlaylistInterval(45), QStringLiteral("每 45 秒切换"));
        QCOMPARE(ClientUtils::formatPlaylistInterval(60), QStringLiteral("每 1 分钟切换"));
        QCOMPARE(ClientUtils::formatPlaylistInterval(600), QStringLiteral("每 10 分钟切换"));
        QCOMPARE(ClientUtils::formatPlaylistInterval(61), QStringLiteral("每 1 分 1 秒切换"));
        QCOMPARE(ClientUtils::formatPlaylistInterval(125), QStringLiteral("每 2 分 5 秒切换"));
        QCOMPARE(ClientUtils::formatPlaylistInterval(1800), QStringLiteral("每 30 分钟切换"));
        QCOMPARE(ClientUtils::formatPlaylistInterval(3600), QStringLiteral("每 1 小时切换"));
        QCOMPARE(ClientUtils::formatPlaylistInterval(7200), QStringLiteral("每 2 小时切换"));
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    TestClientUtils tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_clientutils.moc"
