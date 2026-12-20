#include <QtTest>
#include <QDir>

#include "db/dbmanager.h"

// HOME 由 run_tests.sh 指向临时目录，DBManager 会在该目录下创建独立的
// ~/.config/fantascene-dynamic-wallpaper/fantascene.db。
class TestDBManager : public QObject
{
    Q_OBJECT

private:
    static WallpaperData makeData(const QString &path, const QString &name,
                                  const QString &icon, const QString &type)
    {
        WallpaperData d;
        d.path = path;
        d.name = name;
        d.iconPath = icon;
        d.type = type;
        return d;
    }

private slots:
    void initTestCase()
    {
        QVERIFY2(QDir::homePath() != QDir::rootPath(), "HOME must point to an isolated directory");
        QVERIFY(DBManager::instance() != nullptr);
    }

    void cleanup()
    {
        DBManager *db = DBManager::instance();
        db->clearLocalPaths();
        db->clearPlayList();
        db->execSql("DELETE FROM CurrentWallpaper");
    }

    void addQueryAndDuplicateProtection()
    {
        DBManager *db = DBManager::instance();

        QList<WallpaperData> list;
        list << makeData("/videos/a.mp4", "A", "/icons/a.png", "mp4")
             << makeData("/videos/b.mkv", "B", "/icons/b.png", "mkv");
        QVERIFY(db->addDatas(list));

        QCOMPARE(db->getAllCount(), 2);
        QCOMPARE(db->getAllPath().size(), 2);
        QVERIFY(db->getAllPath().contains("/videos/a.mp4"));
        QVERIFY(db->getAllPath().contains("/videos/b.mkv"));

        QVERIFY(db->isContainsPath("/videos/a.mp4"));
        QVERIFY(!db->isContainsPath("/videos/missing.mp4"));

        const WallpaperData a = db->getData("/videos/a.mp4");
        QCOMPARE(a.path, QStringLiteral("/videos/a.mp4"));
        QCOMPARE(a.name, QStringLiteral("A"));
        QCOMPARE(a.iconPath, QStringLiteral("/icons/a.png"));
        QCOMPARE(a.type, QStringLiteral("mp4"));
        QCOMPARE(db->getAllData().size(), 2);

        // 重复插入不应产生第二条记录
        db->addDatas(QList<WallpaperData>() << makeData("/videos/a.mp4", "A2", "", "mp4"));
        QCOMPARE(db->getAllCount(), 2);
        QCOMPARE(db->getData("/videos/a.mp4").name, QStringLiteral("A"));
    }

    void deleteAndClearLocalPaths()
    {
        DBManager *db = DBManager::instance();

        QList<WallpaperData> list;
        list << makeData("/videos/a.mp4", "A", "", "mp4")
             << makeData("/videos/b.mkv", "B", "", "mkv")
             << makeData("/videos/c.webm", "C", "", "webm");
        QVERIFY(db->addDatas(list));
        QCOMPARE(db->getAllCount(), 3);

        QVERIFY(db->deleteLocalPaths(QStringList() << "/videos/b.mkv"));
        QCOMPARE(db->getAllCount(), 2);
        QVERIFY(!db->isContainsPath("/videos/b.mkv"));
        QVERIFY(db->isContainsPath("/videos/a.mp4"));

        QVERIFY(db->clearLocalPaths());
        QCOMPARE(db->getAllCount(), 0);
        QVERIFY(db->getAllPath().isEmpty());
    }

    void currentPath()
    {
        DBManager *db = DBManager::instance();
        QCOMPARE(db->getCurrentPath(), QString());

        QVERIFY(db->setCurrentPath("/videos/a.mp4"));
        QCOMPARE(db->getCurrentPath(), QStringLiteral("/videos/a.mp4"));

        // setCurrentPath 会替换旧值而不是追加
        QVERIFY(db->setCurrentPath("/videos/b.mkv"));
        QCOMPARE(db->getCurrentPath(), QStringLiteral("/videos/b.mkv"));
    }

    void playlistOperations()
    {
        DBManager *db = DBManager::instance();

        QVERIFY(db->addPlayList(QStringList() << "/videos/a.mp4" << "/videos/b.mkv"));
        QStringList playlist = db->getAllPlayList();
        QCOMPARE(playlist.size(), 2);
        QVERIFY(playlist.contains("/videos/a.mp4"));
        QVERIFY(playlist.contains("/videos/b.mkv"));

        QVERIFY(db->deletePlayList(QStringList() << "/videos/a.mp4"));
        playlist = db->getAllPlayList();
        QCOMPARE(playlist, QStringList() << "/videos/b.mkv");

        QVERIFY(db->clearPlayList());
        QVERIFY(db->getAllPlayList().isEmpty());
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestDBManager tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_dbmanager.moc"
