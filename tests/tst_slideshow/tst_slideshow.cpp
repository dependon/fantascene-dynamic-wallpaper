/*
 * tst_slideshow - 图片轮播目录扫描、选序与配置单测
 */
#include <QtTest>
#include <QDir>
#include <QFile>
#include <QSet>
#include <QTemporaryDir>
#include "runtime/slideshow.h"
#include "ini/inimanager.h"

using namespace Slideshow;

namespace {

void touch(const QString &path)
{
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write("x");
    f.close();
}

QString baseName(const QString &path)
{
    return QFileInfo(path).fileName();
}

} // namespace

class TstSlideshow : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void supportedSuffixesAndFiles();
    void collectFilesSortsAndFilters();
    void collectFilesEdgeCases();
    void controllerSequentialAndEmpty();
    void controllerShuffleNeverRepeats();
    void controllerSingleFileAndAdvanceBeforeStart();
    void settingsDefaultsAndRoundTrip();
    void settingsNormalizeClamps();
};

void TstSlideshow::init()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();
}

void TstSlideshow::supportedSuffixesAndFiles()
{
    const QStringList suffixes = supportedImageSuffixes();
    const QStringList required = {QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"),
                                  QStringLiteral("apng"), QStringLiteral("bmp"), QStringLiteral("webp"),
                                  QStringLiteral("gif"), QStringLiteral("mng"),
                                  QStringLiteral("svg"), QStringLiteral("ico"),
                                  QStringLiteral("icns")};
    for (const QString &s : required)
        QVERIFY2(suffixes.contains(s), qPrintable(s));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString png = tmp.filePath(QStringLiteral("a.PNG"));
    const QString txt = tmp.filePath(QStringLiteral("b.txt"));
    touch(png);
    touch(txt);
    QVERIFY(isSupportedImageFile(png));
    QVERIFY(!isSupportedImageFile(txt));
    QVERIFY(!isSupportedImageFile(tmp.path()));
    QVERIFY(!isSupportedImageFile(tmp.filePath(QStringLiteral("missing.jpg"))));
}

void TstSlideshow::collectFilesSortsAndFilters()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    touch(tmp.filePath(QStringLiteral("b.jpg")));
    touch(tmp.filePath(QStringLiteral("A.png")));
    touch(tmp.filePath(QStringLiteral("c.txt")));
    touch(tmp.filePath(QStringLiteral("d.gif")));
    touch(tmp.filePath(QStringLiteral("e.APNG")));
    touch(tmp.filePath(QStringLiteral(".hidden.png")));
    touch(tmp.filePath(QStringLiteral("notes.md")));
    QDir(tmp.path()).mkdir(QStringLiteral("sub"));
    touch(tmp.filePath(QStringLiteral("sub/nested.png")));

    const QStringList files = collectFiles(tmp.path());
    QCOMPARE(files.size(), 4);
    QCOMPARE(baseName(files.at(0)), QStringLiteral("A.png"));
    QCOMPARE(baseName(files.at(1)), QStringLiteral("b.jpg"));
    QCOMPARE(baseName(files.at(2)), QStringLiteral("d.gif"));
    QCOMPARE(baseName(files.at(3)), QStringLiteral("e.APNG"));
    for (const QString &f : files)
        QVERIFY(QFileInfo(f).isAbsolute());
}

void TstSlideshow::collectFilesEdgeCases()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString single = tmp.filePath(QStringLiteral("only.webp"));
    touch(single);
    const QStringList asFile = collectFiles(single);
    QCOMPARE(asFile, QStringList() << QFileInfo(single).absoluteFilePath());
    QCOMPARE(collectFiles(tmp.filePath(QStringLiteral("no-such-dir"))), QStringList());
    QCOMPARE(collectFiles(QString()), QStringList());
    const QString unsupported = tmp.filePath(QStringLiteral("x.txt"));
    touch(unsupported);
    QCOMPARE(collectFiles(unsupported), QStringList());

    QTemporaryDir empty;
    QVERIFY(empty.isValid());
    QCOMPARE(collectFiles(empty.path()), QStringList());
}

void TstSlideshow::controllerSequentialAndEmpty()
{
    Controller c;
    QVERIFY(c.isEmpty());
    QCOMPARE(c.count(), 0);
    QCOMPARE(c.currentIndex(), -1);
    QVERIFY(c.currentFile().isEmpty());
    QVERIFY(c.start().isEmpty());
    QVERIFY(c.advance().isEmpty());

    c.setFiles({QStringLiteral("a.png"), QStringLiteral("b.jpg"), QStringLiteral("c.gif")});
    QVERIFY(!c.isEmpty());
    QCOMPARE(c.count(), 3);
    QCOMPARE(c.currentIndex(), -1);
    QCOMPARE(c.start(), QStringLiteral("a.png"));
    QCOMPARE(c.currentIndex(), 0);
    QCOMPARE(c.advance(), QStringLiteral("b.jpg"));
    QCOMPARE(c.advance(), QStringLiteral("c.gif"));
    QCOMPARE(c.advance(), QStringLiteral("a.png"));
    QCOMPARE(c.currentIndex(), 0);
    QCOMPARE(c.currentFile(), QStringLiteral("a.png"));

    // 重新设置文件列表后重置位置
    c.setFiles({QStringLiteral("x.png"), QStringLiteral("y.png")});
    QCOMPARE(c.currentIndex(), -1);
    QCOMPARE(c.advance(), QStringLiteral("x.png"));
}

void TstSlideshow::controllerShuffleNeverRepeats()
{
    const QStringList files = {QStringLiteral("1.png"), QStringLiteral("2.png"), QStringLiteral("3.png"),
                               QStringLiteral("4.png"), QStringLiteral("5.png")};
    Controller c;
    c.setFiles(files);
    c.setOrder(Order::Shuffle);
    c.setSeed(42);

    const QString first = c.start();
    QVERIFY(files.contains(first));
    QCOMPARE(c.currentFile(), first);
    QSet<QString> seen;
    seen.insert(first);
    QString current = first;
    for (int i = 0; i < 100; ++i) {
        const QString advanced = c.advance();
        QVERIFY(files.contains(advanced));
        QVERIFY(advanced != current);
        QCOMPARE(c.currentFile(), advanced);
        seen.insert(advanced);
        current = advanced;
    }
    // 多轮之后应覆盖到所有文件
    QCOMPARE(seen.size(), files.size());

    // 相同种子应复现同样序列
    Controller a;
    Controller b;
    a.setFiles(files);
    b.setFiles(files);
    a.setOrder(Order::Shuffle);
    b.setOrder(Order::Shuffle);
    a.setSeed(7);
    b.setSeed(7);
    QCOMPARE(a.start(), b.start());
    for (int i = 0; i < 20; ++i)
        QCOMPARE(a.advance(), b.advance());
}

void TstSlideshow::controllerSingleFileAndAdvanceBeforeStart()
{
    Controller c;
    c.setFiles({QStringLiteral("only.png")});
    c.setOrder(Order::Shuffle);
    QCOMPARE(c.start(), QStringLiteral("only.png"));
    QCOMPARE(c.advance(), QStringLiteral("only.png"));
    QCOMPARE(c.currentIndex(), 0);

    Controller d;
    d.setFiles({QStringLiteral("a.png"), QStringLiteral("b.png")});
    // 未调用 start 时 advance 等同 start（顺序模式取 0）
    QCOMPARE(d.advance(), QStringLiteral("a.png"));
    QCOMPARE(d.currentIndex(), 0);
}

void TstSlideshow::settingsDefaultsAndRoundTrip()
{
    const Settings defaults = SlideshowStore::load();
    QVERIFY(!defaults.enabled);
    QVERIFY(defaults.folder.isEmpty());
    QCOMPARE(defaults.intervalSec, 60);
    QCOMPARE(static_cast<int>(defaults.order), 0);

    Settings s;
    s.enabled = true;
    s.folder = QStringLiteral(" /home/user/Pictures/walls ");
    s.intervalSec = 15;
    s.order = Order::Shuffle;
    SlideshowStore::save(s);

    const Settings loaded = SlideshowStore::load();
    QVERIFY(loaded.enabled);
    QCOMPARE(loaded.folder, QStringLiteral("/home/user/Pictures/walls"));
    QCOMPARE(loaded.intervalSec, 15);
    QCOMPARE(loaded.order, Order::Shuffle);
    QCOMPARE(IniManager::instance()->value("Slideshow/Enabled").toBool(), true);
}

void TstSlideshow::settingsNormalizeClamps()
{
    Settings s;
    s.intervalSec = 1;
    QCOMPARE(normalizeSettings(s).intervalSec, 5);
    s.intervalSec = 99999;
    QCOMPARE(normalizeSettings(s).intervalSec, 3600);
    s.order = static_cast<Order>(9);
    QCOMPARE(normalizeSettings(s).order, Order::Sequential);
    s.folder = QStringLiteral("   ");
    QVERIFY(normalizeSettings(s).folder.isEmpty());

    // 存储中的越界值读取时钳制
    IniManager::instance()->setValue("Slideshow/IntervalSec", 2);
    IniManager::instance()->setValue("Slideshow/Order", 8);
    const Settings loaded = SlideshowStore::load();
    QCOMPARE(loaded.intervalSec, 5);
    QCOMPARE(loaded.order, Order::Sequential);

    // 保存时同样钳制
    s.intervalSec = 5000;
    s.order = Order::Shuffle;
    SlideshowStore::save(s);
    QCOMPARE(IniManager::instance()->value("Slideshow/IntervalSec").toInt(), 3600);
    QCOMPARE(IniManager::instance()->value("Slideshow/Order").toInt(), 1);
}

QTEST_GUILESS_MAIN(TstSlideshow)
#include "tst_slideshow.moc"
