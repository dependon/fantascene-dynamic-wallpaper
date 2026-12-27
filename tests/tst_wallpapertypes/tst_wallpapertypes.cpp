/*
 * tst_wallpapertypes - 壁纸媒体类型判定与 APNG 块探测单测
 */
#include <QtTest>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "runtime/wallpapertypes.h"

using namespace WallpaperTypes;

namespace {

void touch(const QString &path)
{
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write("x");
    f.close();
}

void writeBytes(const QString &path, const QByteArray &data)
{
    QFile f(path);
    f.open(QIODevice::WriteOnly | QIODevice::Truncate);
    f.write(data);
    f.close();
}

QByteArray pngChunk(const QByteArray &type, const QByteArray &data)
{
    QByteArray chunk;
    const quint32 len = data.size();
    chunk.append(char((len >> 24) & 0xff));
    chunk.append(char((len >> 16) & 0xff));
    chunk.append(char((len >> 8) & 0xff));
    chunk.append(char(len & 0xff));
    chunk.append(type);
    chunk.append(data);
    chunk.append(QByteArray(4, '\0')); // CRC（探测逻辑不校验）
    return chunk;
}

QByteArray pngSignature()
{
    return QByteArray("\x89PNG\r\n\x1a\n", 8);
}

} // namespace

class TstWallpaperTypes : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void classifyExistingFiles();
    void classifyMissingAndUrls();
    void classifyDirectories();
    void apngChunkDetection();
    void kindHelpers();
    void localLibraryFileDetection();
    void isWebWallpaperSharedAcrossBackends();
};

void TstWallpaperTypes::classifyExistingFiles()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    touch(tmp.filePath("a.jpg"));
    touch(tmp.filePath("b.PNG"));
    touch(tmp.filePath("c.gif"));
    touch(tmp.filePath("d.webp"));
    touch(tmp.filePath("e.apng"));
    touch(tmp.filePath("f.mp4"));
    touch(tmp.filePath("g.html"));
    touch(tmp.filePath("h.txt"));

    QCOMPARE(classifyPath(tmp.filePath("a.jpg")), WallpaperMediaKind::StaticImage);
    QCOMPARE(classifyPath(tmp.filePath("b.PNG")), WallpaperMediaKind::StaticImage);
    QCOMPARE(classifyPath(tmp.filePath("c.gif")), WallpaperMediaKind::AnimatedImage);
    QCOMPARE(classifyPath(tmp.filePath("d.webp")), WallpaperMediaKind::StaticImage);
    QCOMPARE(classifyPath(tmp.filePath("e.apng")), WallpaperMediaKind::Apng);
    QCOMPARE(classifyPath(tmp.filePath("f.mp4")), WallpaperMediaKind::Video);
    QCOMPARE(classifyPath(tmp.filePath("g.html")), WallpaperMediaKind::Web);
    // 未知扩展名按旧行为交 mpv 兜底
    QCOMPARE(classifyPath(tmp.filePath("h.txt")), WallpaperMediaKind::Video);

    // 真实 ANP G 内容的 .png 应被识别为 Apng
    QByteArray apng = pngSignature();
    apng.append(pngChunk("IHDR", QByteArray(13, '\0')));
    apng.append(pngChunk("acTL", QByteArray(8, '\0')));
    apng.append(pngChunk("IDAT", QByteArray(4, '\0')));
    writeBytes(tmp.filePath("real.png"), apng);
    QCOMPARE(classifyPath(tmp.filePath("real.png")), WallpaperMediaKind::Apng);
}

void TstWallpaperTypes::classifyMissingAndUrls()
{
    QCOMPARE(classifyPath(QString()), WallpaperMediaKind::Unknown);
    QCOMPARE(classifyPath(QStringLiteral("   ")), WallpaperMediaKind::Unknown);
    QCOMPARE(classifyPath(QStringLiteral("/no/such/picture.PNG")), WallpaperMediaKind::StaticImage);
    QCOMPARE(classifyPath(QStringLiteral("/no/such/anim.gif")), WallpaperMediaKind::AnimatedImage);
    QCOMPARE(classifyPath(QStringLiteral("/no/such/anim.apng")), WallpaperMediaKind::Apng);
    QCOMPARE(classifyPath(QStringLiteral("/no/such/page.htm")), WallpaperMediaKind::Web);
    QCOMPARE(classifyPath(QStringLiteral("/no/such/movie.mp4")), WallpaperMediaKind::Video);

    QCOMPARE(classifyPath(QStringLiteral("https://example.com/a.mp4")), WallpaperMediaKind::Video);
    QCOMPARE(classifyPath(QStringLiteral("http://example.com/index.html")), WallpaperMediaKind::Web);
    QCOMPARE(classifyPath(QStringLiteral("file:///no/such/pic.png")), WallpaperMediaKind::StaticImage);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString png = tmp.filePath("fileurl.png");
    touch(png);
    QCOMPARE(classifyPath(QUrl::fromLocalFile(png).toString()), WallpaperMediaKind::StaticImage);
}

void TstWallpaperTypes::classifyDirectories()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QDir dir(tmp.path());
    QVERIFY(dir.mkdir("empty"));
    QCOMPARE(classifyPath(dir.filePath("empty")), WallpaperMediaKind::Unknown);

    QVERIFY(dir.mkdir("web_index"));
    touch(dir.filePath("web_index/index.html"));
    QCOMPARE(classifyPath(dir.filePath("web_index")), WallpaperMediaKind::Web);

    QVERIFY(dir.mkdir("web_other"));
    touch(dir.filePath("web_other/page.htm"));
    QCOMPARE(classifyPath(dir.filePath("web_other")), WallpaperMediaKind::Web);

    QVERIFY(dir.mkdir("images"));
    touch(dir.filePath("images/a.png"));
    QCOMPARE(classifyPath(dir.filePath("images")), WallpaperMediaKind::Unknown);
}

void TstWallpaperTypes::apngChunkDetection()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    const QByteArray ihdr = pngChunk("IHDR", QByteArray(13, '\0'));
    const QByteArray actl = pngChunk("acTL", QByteArray(8, '\0'));
    const QByteArray idat = pngChunk("IDAT", QByteArray(4, '\0'));
    const QByteArray iend = pngChunk("IEND", QByteArray());

    // acTL 在 IDAT 之前 → APNG
    writeBytes(tmp.filePath("ok.png"), pngSignature() + ihdr + actl + idat + iend);
    QVERIFY(isPngApngFile(tmp.filePath("ok.png")));

    // acTL 在 IDAT 之后 → 按规范不是 APNG
    writeBytes(tmp.filePath("late.png"), pngSignature() + ihdr + idat + actl + iend);
    QVERIFY(!isPngApngFile(tmp.filePath("late.png")));

    // 普通 PNG
    writeBytes(tmp.filePath("plain.png"), pngSignature() + ihdr + idat + iend);
    QVERIFY(!isPngApngFile(tmp.filePath("plain.png")));

    // 非 PNG 文件 / 缺文件 / 截断
    writeBytes(tmp.filePath("notpng.png"), QByteArray("not a png file"));
    QVERIFY(!isPngApngFile(tmp.filePath("notpng.png")));
    QVERIFY(!isPngApngFile(tmp.filePath("missing.png")));
    writeBytes(tmp.filePath("short.png"), pngSignature() + QByteArray("\x00\x00", 2));
    QVERIFY(!isPngApngFile(tmp.filePath("short.png")));
}

void TstWallpaperTypes::kindHelpers()
{
    QVERIFY(isQtImageKind(WallpaperMediaKind::StaticImage));
    QVERIFY(isQtImageKind(WallpaperMediaKind::AnimatedImage));
    QVERIFY(!isQtImageKind(WallpaperMediaKind::Apng));
    QVERIFY(!isQtImageKind(WallpaperMediaKind::Video));
    QVERIFY(!isQtImageKind(WallpaperMediaKind::Web));
    QVERIFY(!isQtImageKind(WallpaperMediaKind::Unknown));

    QCOMPARE(kindKey(WallpaperMediaKind::Video), QStringLiteral("video"));
    QCOMPARE(kindKey(WallpaperMediaKind::StaticImage), QStringLiteral("image"));
    QCOMPARE(kindKey(WallpaperMediaKind::AnimatedImage), QStringLiteral("animated"));
    QCOMPARE(kindKey(WallpaperMediaKind::Apng), QStringLiteral("apng"));
    QCOMPARE(kindKey(WallpaperMediaKind::Web), QStringLiteral("web"));
    QCOMPARE(kindKey(WallpaperMediaKind::Unknown), QStringLiteral("unknown"));
}

void TstWallpaperTypes::localLibraryFileDetection()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    // 视频、音频、网页仍被本地壁纸库收录
    const QStringList media = {
        "movie.mp4", "clip.MKV", "stream.webm", "index.html", "page.HTM",
        "sound.mp3", "music.flac", "legacy.wmv", "old.rmvb"
    };
    for (const QString &name : media) {
        const QString path = tmp.filePath(name);
        QVERIFY2(isLocalLibraryFile(path), qPrintable(name));
        // 判定只看扩展名，不要求文件存在
        QVERIFY2(isLocalLibraryFile(path), qPrintable(name));
    }

    // 图片与动图纳入本地壁纸库（不区分大小写）
    const QStringList images = {
        "a.jpg", "b.JPEG", "c.png", "d.apng", "e.bmp", "f.webp",
        "g.gif", "h.mng", "i.svg", "j.tif", "k.tiff", "l.ico", "m.icns"
    };
    for (const QString &name : images) {
        const QString path = tmp.filePath(name);
        QVERIFY2(isLocalLibraryFile(path), qPrintable(name));
    }

    // 非媒体文件不收录
    const QStringList others = {
        "notes.txt", "readme.md", "archive.zip", "app.deb", "noext",
        "config.ini", "font.ttf", "image.png.bak", "picture"
    };
    for (const QString &name : others) {
        const QString path = tmp.filePath(name);
        QVERIFY2(!isLocalLibraryFile(path), qPrintable(name));
    }
    QVERIFY(!isLocalLibraryFile(QString()));
    QVERIFY(!isLocalLibraryFile(tmp.path()));
}

void TstWallpaperTypes::isWebWallpaperSharedAcrossBackends()
{
    // X11 / Wayland 共用的网页判定：URL、html 文件、含 index.html 的网页包目录
    QVERIFY(isWebWallpaper(QStringLiteral("https://example.com/wall")));
    QVERIFY(isWebWallpaper(QStringLiteral("http://localhost:8080/index.html")));
    QVERIFY(isWebWallpaper(QStringLiteral("/tmp/page.html")));
    QVERIFY(isWebWallpaper(QStringLiteral("/tmp/page.HTM")));
    QVERIFY(!isWebWallpaper(QStringLiteral("/tmp/a.mp4")));
    QVERIFY(!isWebWallpaper(QStringLiteral("/tmp/a.jpg")));
    QVERIFY(!isWebWallpaper(QString()));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(!isWebWallpaper(tmp.path())); // 空目录不是网页包
    touch(tmp.filePath("index.html"));
    QVERIFY(isWebWallpaper(tmp.path()));  // 目录型网页包（Wayland B3 修复）
    QVERIFY(isWebWallpaper(QUrl::fromLocalFile(tmp.path()).toString()));
}

QTEST_GUILESS_MAIN(TstWallpaperTypes)
#include "tst_wallpapertypes.moc"
