/*
 * tst_desktoputils - DesktopUtils 纯逻辑单元测试（Qt Test）
 *
 * 覆盖：图标尺寸钳制、亮度估算、键入匹配、唯一文件名、模板扫描、
 *       自定义动作解析、图标位置持久化读写回环。
 */

#include <QtTest>
#include <QTemporaryDir>
#include "desktoputils.h"

class TstDesktopUtils : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void clampIconSize_data();
    void clampIconSize();
    void luminance_data();
    void luminance();
    void findTypeAheadMatch_data();
    void findTypeAheadMatch();
    void uniqueFilePath();
    void templateFiles();
    void parseActionFiles();
    void positionsRoundtrip();
};

void TstDesktopUtils::clampIconSize_data()
{
    QTest::addColumn<int>("input");
    QTest::addColumn<int>("expected");
    QTest::newRow("below-min") << 50 << 80;
    QTest::newRow("at-min") << 80 << 80;
    QTest::newRow("preset-small") << 100 << 100;
    QTest::newRow("custom") << 165 << 165;
    QTest::newRow("preset-big") << 180 << 180;
    QTest::newRow("at-max") << 240 << 240;
    QTest::newRow("above-max") << 300 << 240;
    QTest::newRow("negative") << -10 << 80;
}

void TstDesktopUtils::clampIconSize()
{
    QFETCH(int, input);
    QFETCH(int, expected);
    QCOMPARE(DesktopUtils::clampIconSize(input), expected);
}

void TstDesktopUtils::luminance_data()
{
    QTest::addColumn<QImage>("image");
    QTest::addColumn<bool>("isNull");
    QTest::addColumn<double>("minExpected");
    QTest::addColumn<double>("maxExpected");
    QTest::newRow("null") << QImage() << true << -1.01 << -0.99;
    QTest::newRow("black") << QImage(48, 27, QImage::Format_RGB32).scaled(48, 27) << false << 0.0 << 0.001;
    QTest::newRow("white") << QImage(96, 54, QImage::Format_RGB32) << false << 0.999 << 1.0;
}

void TstDesktopUtils::luminance()
{
    QFETCH(QImage, image);
    QFETCH(bool, isNull);
    QFETCH(double, minExpected);
    QFETCH(double, maxExpected);

    if (isNull) {
        QCOMPARE(DesktopUtils::luminance(image), -1.0);
        return;
    }
    if (image.size() == QSize(96, 54)) {
        image.fill(QColor(255, 255, 255));
    } else {
        image.fill(QColor(0, 0, 0));
    }
    const double lum = DesktopUtils::luminance(image);
    QVERIFY2(lum >= minExpected && lum <= maxExpected,
             qPrintable(QString("luminance=%1 not in [%2,%3]").arg(lum).arg(minExpected).arg(maxExpected)));
}

void TstDesktopUtils::findTypeAheadMatch_data()
{
    QTest::addColumn<QStringList>("names");
    QTest::addColumn<QString>("prefix");
    QTest::addColumn<QString>("expected");
    QTest::newRow("exact-case") << QStringList{"notes.txt", "work.txt"} << "notes.txt" << "notes.txt";
    QTest::newRow("case-insensitive") << QStringList{"Notes.txt", "work.txt"} << "not" << "Notes.txt";
    QTest::newRow("second-match") << QStringList{"aaa.txt", "abc.txt"} << "ab" << "abc.txt";
    QTest::newRow("no-match") << QStringList{"aaa.txt", "abc.txt"} << "zzz" << "";
    QTest::newRow("empty-prefix") << QStringList{"aaa.txt"} << "" << "";
    QTest::newRow("cjk") << QStringList{"工作文档", "notes"} << "工" << "工作文档";
}

void TstDesktopUtils::findTypeAheadMatch()
{
    QFETCH(QStringList, names);
    QFETCH(QString, prefix);
    QFETCH(QString, expected);
    QCOMPARE(DesktopUtils::findTypeAheadMatch(names, prefix), expected);
}

void TstDesktopUtils::uniqueFilePath()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString base = dir.path();

    // 依次返回 base1.txt、base2.txt
    const QString first = DesktopUtils::uniqueFilePath(base, "report", "txt");
    QCOMPARE(first, base + "/report1.txt");
    QFile f1(first);
    QVERIFY(f1.open(QIODevice::WriteOnly));
    f1.close();

    const QString second = DesktopUtils::uniqueFilePath(base, "report", "txt");
    QCOMPARE(second, base + "/report2.txt");

    // 无后缀
    const QString noSuffix = DesktopUtils::uniqueFilePath(base, "folder", QString());
    QCOMPARE(noSuffix, base + "/folder1");
}

void TstDesktopUtils::templateFiles()
{
    QTemporaryDir home;
    QVERIFY(home.isValid());
    const QString homePath = home.path();

    // ~/Templates 两个文件
    QDir(homePath + "/Templates").mkpath(".");
    QFile(homePath + "/Templates/简历模板.txt").open(QIODevice::WriteOnly);
    QFile(homePath + "/Templates/周报.md").open(QIODevice::WriteOnly);
    // ~/.Templates 一个文件
    QDir(homePath + "/.Templates").mkpath(".");
    QFile(homePath + "/.Templates/会议纪要.txt").open(QIODevice::WriteOnly);

    const QStringList files = DesktopUtils::templateFiles(homePath);
    QCOMPARE(files.size(), 3);
    QVERIFY(files.contains(homePath + "/Templates/简历模板.txt"));
    QVERIFY(files.contains(homePath + "/Templates/周报.md"));
    QVERIFY(files.contains(homePath + "/.Templates/会议纪要.txt"));

    // 无模板目录 → 空列表
    QTemporaryDir emptyHome;
    QVERIFY(emptyHome.isValid());
    QVERIFY(DesktopUtils::templateFiles(emptyHome.path()).isEmpty());
}

void TstDesktopUtils::parseActionFiles()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // 合法动作：文件作用域
    QFile valid(dir.path() + "/upload.desktop");
    QVERIFY(valid.open(QIODevice::WriteOnly | QIODevice::Text));
    valid.write("[Desktop Entry]\n"
                "Name=上传到云盘\n"
                "Icon=document-send\n"
                "Exec=myuploader --push %f\n"
                "Scope=file\n");
    valid.close();

    // 合法动作：空白作用域（默认）
    QFile blank(dir.path() + "/terminal.desktop");
    QVERIFY(blank.open(QIODevice::WriteOnly | QIODevice::Text));
    blank.write("[Desktop Entry]\nName=在此处运行脚本\nExec=/bin/myscript\n");
    blank.close();

    // 非法：缺 Exec
    QFile invalid(dir.path() + "/broken.desktop");
    QVERIFY(invalid.open(QIODevice::WriteOnly | QIODevice::Text));
    invalid.write("[Desktop Entry]\nName=无命令\n");
    invalid.close();

    // 非法：缺 [Desktop Entry] 组头
    QFile nogroup(dir.path() + "/nogroup.desktop");
    QVERIFY(nogroup.open(QIODevice::WriteOnly | QIODevice::Text));
    nogroup.write("Name=无组头\nExec=x\n");
    nogroup.close();

    const QVector<DesktopUtils::DesktopAction> actions =
        DesktopUtils::parseActionFiles(dir.path());
    QCOMPARE(actions.size(), 2);

    bool foundFileScope = false, foundBlankScope = false;
    for (const DesktopUtils::DesktopAction &a : actions) {
        if (a.name == "上传到云盘") {
            foundFileScope = true;
            QCOMPARE(a.icon, QString("document-send"));
            QCOMPARE(a.exec, QString("myuploader --push %f"));
            QVERIFY(a.fileScope);
        } else if (a.name == "在此处运行脚本") {
            foundBlankScope = true;
            QCOMPARE(a.exec, QString("/bin/myscript"));
            QVERIFY(!a.fileScope);
        }
    }
    QVERIFY(foundFileScope);
    QVERIFY(foundBlankScope);

    // 目录不存在 → 空
    QVERIFY(DesktopUtils::parseActionFiles(dir.path() + "/nope").isEmpty());
}

void TstDesktopUtils::positionsRoundtrip()
{
    QTemporaryDir home;
    QVERIFY(home.isValid());
    qputenv("HOME", home.path().toUtf8());
    QStandardPaths::setTestModeEnabled(false);

    const QString path = DesktopUtils::positionsFilePath();
    QFile::remove(path);

    QMap<QString, QPoint> saved;
    saved.insert(home.path() + "/Desktop/notes.txt", QPoint(140, 280));
    saved.insert(home.path() + "/Desktop/工作文档", QPoint(420, 0));
    saved.insert(home.path() + "/Desktop/photo.jpg", QPoint(980, 560));
    QVERIFY(DesktopUtils::saveIconPositions(saved));
    QVERIFY(QFile::exists(path));

    const QMap<QString, QPoint> loaded = DesktopUtils::loadIconPositions();
    QCOMPARE(loaded.size(), 3);
    QCOMPARE(loaded.value(home.path() + "/Desktop/notes.txt"), QPoint(140, 280));
    QCOMPARE(loaded.value(home.path() + "/Desktop/工作文档"), QPoint(420, 0));
    QCOMPARE(loaded.value(home.path() + "/Desktop/photo.jpg"), QPoint(980, 560));

    // 覆盖写
    QMap<QString, QPoint> updated;
    updated.insert(home.path() + "/Desktop/only.txt", QPoint(0, 0));
    QVERIFY(DesktopUtils::saveIconPositions(updated));
    QCOMPARE(DesktopUtils::loadIconPositions().size(), 1);
}

QTEST_APPLESS_MAIN(TstDesktopUtils)
#include "tst_desktoputils.moc"
