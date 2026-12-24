/*
 * tst_backupio - 配置备份文件层（自动备份、清理旧备份、整份 INI 读写）单测
 */
#include <QtTest>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>

#include "backupio.h"

class TstBackupIo : public QObject
{
    Q_OBJECT

private:
    static void writeFile(const QString &path, const QByteArray &data)
    {
        QFile f(path);
        QVERIFY2(f.open(QIODevice::WriteOnly | QIODevice::Truncate), qPrintable(path));
        QCOMPARE(f.write(data), data.size());
        f.close();
    }

    static QByteArray readFile(const QString &path)
    {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            return QByteArray();
        return f.readAll();
    }

private Q_SLOTS:
    void defaultExportDirIsUsable();
    void writeBackupCopiesConfig();
    void writeBackupMissingConfigCreatesEmptySnapshot();
    void writeBackupFailsWhenDirectoryMissing();
    void pruneBackupsKeepsNewestFiveAndIgnoresOtherFiles();
    void pruneBackupsZeroRemovesAllAutoBackups();
    void readSettingsFileAndWriteBytes();
    void readSettingsFileMissing();
    void readBytesLimitsAndErrors();
    void writeBytesFailsOnDirectory();
};

void TstBackupIo::defaultExportDirIsUsable()
{
    const QString dir = BackupIo::defaultExportDir();
    QVERIFY(!dir.isEmpty());
    QVERIFY(QDir(dir).exists());
}

void TstBackupIo::writeBackupCopiesConfig()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString config = tmp.filePath(QStringLiteral("config.ini"));
    const QByteArray content("[TimeDisplay]\nVisible=true\nOffsetX=50\n");
    writeFile(config, content);

    QString backupPath;
    QString error;
    const QDateTime now(QDate(2026, 12, 25), QTime(10, 11, 12));
    QVERIFY(BackupIo::writeBackup(config, now, &backupPath, &error));
    QVERIFY(error.isEmpty());
    QCOMPARE(QFileInfo(backupPath).fileName(), QStringLiteral("config.ini.bak-20261225-101112"));
    QCOMPARE(QFileInfo(backupPath).absolutePath(), QFileInfo(config).absolutePath());
    QCOMPARE(readFile(backupPath), content);
    QVERIFY(QFileInfo(config).exists());
    QCOMPARE(readFile(config), content);
}

void TstBackupIo::writeBackupMissingConfigCreatesEmptySnapshot()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString config = tmp.filePath(QStringLiteral("config.ini"));
    QString backupPath;
    QString error;
    QVERIFY(!QFileInfo::exists(config));
    QVERIFY(BackupIo::writeBackup(config, QDateTime(QDate(2026, 1, 2), QTime(3, 4, 5)),
                                  &backupPath, &error));
    QVERIFY(QFileInfo::exists(backupPath));
    QCOMPARE(QFileInfo(backupPath).fileName(), QStringLiteral("config.ini.bak-20260102-030405"));
    QCOMPARE(QFileInfo(backupPath).size(), qint64(0));
    QVERIFY(!QFileInfo::exists(config));
}

void TstBackupIo::writeBackupFailsWhenDirectoryMissing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString config = tmp.filePath(QStringLiteral("missing/config.ini"));
    QString backupPath;
    QString error;
    QVERIFY(!BackupIo::writeBackup(config, QDateTime::currentDateTime(), &backupPath, &error));
    QVERIFY(error.contains(QStringLiteral("配置目录不存在")));
    QVERIFY(backupPath.isEmpty());
}

void TstBackupIo::pruneBackupsKeepsNewestFiveAndIgnoresOtherFiles()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString config = tmp.filePath(QStringLiteral("config.ini"));
    writeFile(config, "[A]\nB=1\n");

    const QStringList autoNames = {
        QStringLiteral("config.ini.bak-20261225-100001"),
        QStringLiteral("config.ini.bak-20261225-100002"),
        QStringLiteral("config.ini.bak-20261225-100003"),
        QStringLiteral("config.ini.bak-20261225-100004"),
        QStringLiteral("config.ini.bak-20261225-100005"),
        QStringLiteral("config.ini.bak-20261225-100006"),
        QStringLiteral("config.ini.bak-20261225-100007"),
        QStringLiteral("config.ini.bak-20261225-100008")
    };
    for (const QString &name : autoNames)
        writeFile(tmp.filePath(name), "x");

    // 不符合严格命名的文件不能被清理
    const QStringList keepNames = {
        QStringLiteral("config.ini.bak-keepme"),
        QStringLiteral("config.ini.bak-20261225-100009-extra"),
        QStringLiteral("other.ini.bak-20261225-100010"),
        QStringLiteral("config.ini.bak-abcdefgh-ijklmn"),
        QStringLiteral("config.ini.bak-20261225-10000")
    };
    for (const QString &name : keepNames)
        writeFile(tmp.filePath(name), "keep");

    QCOMPARE(BackupIo::pruneBackups(config, 5), 3);
    for (int i = 0; i < 3; ++i)
        QVERIFY(!QFileInfo::exists(tmp.filePath(autoNames.at(i))));
    for (int i = 3; i < autoNames.size(); ++i)
        QVERIFY(QFileInfo::exists(tmp.filePath(autoNames.at(i))));
    for (const QString &name : keepNames)
        QVERIFY2(QFileInfo::exists(tmp.filePath(name)), qPrintable(name));
    QVERIFY(QFileInfo::exists(config));
}

void TstBackupIo::pruneBackupsZeroRemovesAllAutoBackups()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString config = tmp.filePath(QStringLiteral("config.ini"));
    writeFile(config, "[A]\nB=1\n");
    writeFile(tmp.filePath(QStringLiteral("config.ini.bak-20261225-100001")), "x");
    writeFile(tmp.filePath(QStringLiteral("config.ini.bak-20261225-100002")), "x");
    writeFile(tmp.filePath(QStringLiteral("config.ini.bak-keep")), "keep");
    QCOMPARE(BackupIo::pruneBackups(config, 0), 2);
    QVERIFY(!QFileInfo::exists(tmp.filePath(QStringLiteral("config.ini.bak-20261225-100001"))));
    QVERIFY(!QFileInfo::exists(tmp.filePath(QStringLiteral("config.ini.bak-20261225-100002"))));
    QVERIFY(QFileInfo::exists(tmp.filePath(QStringLiteral("config.ini.bak-keep"))));
}

void TstBackupIo::readSettingsFileAndWriteBytes()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString config = tmp.filePath(QStringLiteral("config.ini"));
    const QByteArray ini(
                "[TimeDisplay]\nAnchor=tl\nOffsetX=50\n\n"
                "[Playback]\nAutoPauseFullscreen=true\n\n"
                "[Upload]\nServer=https://example.invalid\n");
    QString error;
    QVERIFY(BackupIo::writeBytes(config, ini, &error));
    QVERIFY(error.isEmpty());
    QCOMPARE(readFile(config), ini);

    QMap<QString, QString> values;
    QVERIFY(BackupIo::readSettingsFile(config, &values, &error));
    QVERIFY(error.isEmpty());
    QCOMPARE(values.value(QStringLiteral("TimeDisplay/Anchor")), QStringLiteral("tl"));
    QCOMPARE(values.value(QStringLiteral("TimeDisplay/OffsetX")), QStringLiteral("50"));
    QCOMPARE(values.value(QStringLiteral("Playback/AutoPauseFullscreen")), QStringLiteral("true"));
    QCOMPARE(values.value(QStringLiteral("Upload/Server")), QStringLiteral("https://example.invalid"));
    QCOMPARE(values.size(), 4);
}

void TstBackupIo::readSettingsFileMissing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QMap<QString, QString> values;
    values.insert(QStringLiteral("stale"), QStringLiteral("1"));
    QString error;
    QVERIFY(!BackupIo::readSettingsFile(tmp.filePath(QStringLiteral("nope.ini")), &values, &error));
    QVERIFY(values.isEmpty());
    QVERIFY(error.contains(QStringLiteral("不存在")));
}

void TstBackupIo::readBytesLimitsAndErrors()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath(QStringLiteral("data.bin"));
    writeFile(path, QByteArray(32, 'a'));

    QString error;
    QCOMPARE(BackupIo::readBytes(path, 64, &error), QByteArray(32, 'a'));
    QVERIFY(error.isEmpty());

    error.clear();
    QVERIFY(BackupIo::readBytes(path, 16, &error).isEmpty());
    QVERIFY(error.contains(QStringLiteral("512 KB")));

    error.clear();
    QVERIFY(BackupIo::readBytes(tmp.filePath(QStringLiteral("absent.json")), 64, &error).isEmpty());
    QVERIFY(error.contains(QStringLiteral("找不到")));
}

void TstBackupIo::writeBytesFailsOnDirectory()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QString error;
    QVERIFY(!BackupIo::writeBytes(tmp.path(), QByteArray("x"), &error));
    QVERIFY(!error.isEmpty());
}

QTEST_GUILESS_MAIN(TstBackupIo)
#include "tst_backupio.moc"
