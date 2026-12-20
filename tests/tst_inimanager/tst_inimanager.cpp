#include <QtTest>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QSettings>

#include "ini/inimanager.h"

// 说明：测试运行时由 run_tests.sh 将 HOME 指向临时目录，
// 因此 IniManager 读写的 config.ini 不会影响真实用户配置。
class TestIniManager : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY2(QDir::homePath() != QDir::rootPath(), "HOME must point to an isolated directory");
    }

    void cleanup()
    {
        IniManager::instance()->clear();
        IniManager::instance()->sync();
    }

    void setGetContainsRemove()
    {
        IniManager *ini = IniManager::instance();

        QCOMPARE(ini->value("WallPaper/theme", QStringLiteral("none")).toString(), QStringLiteral("none"));

        ini->setValue("WallPaper/theme", "dark");
        QVERIFY(ini->contains("WallPaper/theme"));
        QCOMPARE(ini->value("WallPaper/theme").toString(), QStringLiteral("dark"));

        ini->setValue("WallPaper/theme", "white");
        QCOMPARE(ini->value("WallPaper/theme").toString(), QStringLiteral("white"));

        ini->remove("WallPaper/theme");
        QVERIFY(!ini->contains("WallPaper/theme"));
        QCOMPARE(ini->value("WallPaper/theme", QStringLiteral("fallback")).toString(),
                 QStringLiteral("fallback"));
    }

    void typesRoundTrip()
    {
        IniManager *ini = IniManager::instance();

        ini->setValue("WallPaper/playlistTimer", 1800);
        QCOMPARE(ini->value("WallPaper/playlistTimer").toInt(), 1800);

        ini->setValue("WallPaper/desktopShow", false);
        QCOMPARE(ini->value("WallPaper/desktopShow").toBool(), false);

        ini->setValue("WallPaper/WallpaperTransparency", QString::number(0.75));
        QCOMPARE(ini->value("WallPaper/WallpaperTransparency").toDouble(), 0.75);

        // 其他显示控件的颜色以 QColor 形式保存
        ini->setValue("TimeDisplay/Color", QColor(0x12, 0x34, 0x56, 0xCC));
        const QVariant v = ini->value("TimeDisplay/Color");
        QVERIFY(v.canConvert<QColor>());
        const QColor c = v.value<QColor>();
        QVERIFY(c.isValid());
        QCOMPARE(c.red(), 0x12);
        QCOMPARE(c.green(), 0x34);
        QCOMPARE(c.blue(), 0x56);
        QCOMPARE(c.alpha(), 0xCC);
    }

    void clearAll()
    {
        IniManager *ini = IniManager::instance();
        ini->setValue("A/key", 1);
        ini->setValue("B/key", 2);
        ini->clear();
        QVERIFY(!ini->contains("A/key"));
        QVERIFY(!ini->contains("B/key"));
    }

    void persistToIniFile()
    {
        IniManager *ini = IniManager::instance();
        ini->setValue("WallPaper/theme", "dark");
        ini->setValue("WallPaper/playlistTimer", 300);
        ini->sync();

        const QString configPath = QDir::homePath()
                + "/.config/fantascene-dynamic-wallpaper/config.ini";
        QVERIFY2(QFile::exists(configPath), qPrintable(configPath));

        QFile f(configPath);
        QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString content = QString::fromUtf8(f.readAll());
        QVERIFY2(content.contains("theme=dark"), qPrintable(content));
        QVERIFY2(content.contains("playlistTimer=300"), qPrintable(content));
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestIniManager tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_inimanager.moc"
