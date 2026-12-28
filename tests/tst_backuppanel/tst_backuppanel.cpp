/*
 * tst_backuppanel - 高级设置「配置备份」卡片单测
 *
 * 覆盖：导出默认值与敏感项过滤、输入校验与回读、导入预览统计/差异列表、
 *       合并与替换（二次确认）、越界值修正标注、自动备份、撤销、热应用信号、篡改拒绝。
 */
#include <QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "application.h"
#include "inimanager.h"
#include "othertools/backuppanel.h"
#include "runtime/backupcodec.h"
#include "runtime/backupio.h"

class TstBackupPanel : public QObject
{
    Q_OBJECT

private:
    template <typename T>
    static T *child(QWidget &w, const char *name)
    {
        return w.findChild<T *>(QString::fromLatin1(name));
    }

    static QByteArray makeRaw(const QMap<QString, QString> &settings,
                              int version = BackupCodec::CurrentVersion)
    {
        QJsonObject s;
        for (auto it = settings.constBegin(); it != settings.constEnd(); ++it)
            s.insert(it.key(), it.value());
        QJsonObject root;
        root.insert(QStringLiteral("format"), QStringLiteral("fantascene-backup"));
        root.insert(QStringLiteral("version"), version);
        root.insert(QStringLiteral("createdAt"), QStringLiteral("2026-12-25T10:00:00+08:00"));
        root.insert(QStringLiteral("appVersion"), QStringLiteral("2.1.7"));
        root.insert(QStringLiteral("profile"), QStringLiteral("custom"));
        root.insert(QStringLiteral("settings"), s);
        const QString digest = QStringLiteral("sha256:") + QString::fromLatin1(
                    QCryptographicHash::hash(QJsonDocument(root).toJson(QJsonDocument::Compact),
                                             QCryptographicHash::Sha256).toHex());
        root.insert(QStringLiteral("checksum"), digest);
        return QJsonDocument(root).toJson(QJsonDocument::Indented);
    }

    static QString writeBackupFile(const QTemporaryDir &tmp, const QByteArray &data,
                                   const QString &name = QStringLiteral("import.fanta.json"))
    {
        const QString path = tmp.filePath(name);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return QString();
        f.write(data);
        f.close();
        return path;
    }

    static QStringList autoBackupFiles()
    {
        const QFileInfo info(IniManager::instance()->filePath());
        QDir dir(info.absolutePath());
        return dir.entryList(QStringList() << QStringLiteral("config.ini.bak-*"),
                             QDir::Files, QDir::Name);
    }

    static void clearAutoBackups()
    {
        const QFileInfo info(IniManager::instance()->filePath());
        QDir dir(info.absolutePath());
        for (const QString &name : autoBackupFiles())
            dir.remove(name);
    }

private Q_SLOTS:
    void init();
    void idleStateAndExportDefaults();
    void exportFiltersSensitiveAndProducesVerifiableFile();
    void exportRejectsInvalidInputs();
    void importPreviewMergeHotApplyAndUndo();
    void importRejectsTamperedAndBadFiles();
    void replaceModeRequiresSecondClick();
    void outOfRangeValuesAnnotatedAndClamped();
};

void TstBackupPanel::init()
{
    IniManager *ini = IniManager::instance();
    ini->clear();
    ini->sync();
    QDir().mkpath(QFileInfo(ini->filePath()).absolutePath());
    clearAutoBackups();
}

void TstBackupPanel::idleStateAndExportDefaults()
{
    BackupPanel panel;
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Idle);
    QVERIFY(child<QPushButton>(panel, "btnExportConfig"));
    QVERIFY(!child<QPushButton>(panel, "btnExportConfig")->isHidden());
    QVERIFY(child<QLabel>(panel, "backupSensitiveHint")->text().contains(QStringLiteral("永不导出")));
    QVERIFY(child<QLabel>(panel, "backupIdleError")->isHidden());

    child<QPushButton>(panel, "btnExportConfig")->click();
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Export);

    const QRegularExpression namePattern(QStringLiteral("^fantascene-\\d{8}-\\d{4}\\.fanta\\.json$"));
    QVERIFY(namePattern.match(child<QLineEdit>(panel, "exportNameEdit")->text()).hasMatch());
    QCOMPARE(child<QLineEdit>(panel, "exportDirEdit")->text(), BackupIo::defaultExportDir());
    QVERIFY(child<QCheckBox>(panel, "exportGroupDisplay")->isChecked());
    QVERIFY(child<QCheckBox>(panel, "exportGroupPlayback")->isChecked());
    QVERIFY(!child<QCheckBox>(panel, "exportGroupGeneral")->isChecked());
    QVERIFY(!child<QCheckBox>(panel, "exportGroupPaths")->isChecked());
    QVERIFY(child<QLabel>(panel, "exportErrorLabel")->isHidden());
    QVERIFY(child<QFrame>(panel, "exportResultBox")->isHidden());

    // 关闭回到首页
    child<QPushButton>(panel, "btnExportClose")->click();
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Idle);
}

void TstBackupPanel::exportFiltersSensitiveAndProducesVerifiableFile()
{
    IniManager *ini = IniManager::instance();
    ini->setValue("TimeDisplay/OffsetX", 50);
    ini->setValue("Playback/AutoPauseFullscreen", true);
    ini->setValue("MoreSetting/Language", "zh_CN");
    ini->setValue("Upload/Server", "https://secret-server.invalid");
    ini->setValue("App/Password", "super-secret-password");
    ini->sync();

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    BackupPanel panel;
    child<QPushButton>(panel, "btnExportConfig")->click();
    child<QLineEdit>(panel, "exportDirEdit")->setText(tmp.path());
    child<QLineEdit>(panel, "exportNameEdit")->setText(QStringLiteral("my-backup"));
    child<QPushButton>(panel, "btnExportRun")->click();

    QVERIFY(child<QLabel>(panel, "exportErrorLabel")->isHidden());
    QVERIFY(!child<QFrame>(panel, "exportResultBox")->isHidden());

    const QString path = child<QLabel>(panel, "exportPathLabel")->text();
    QVERIFY2(path.endsWith(QStringLiteral("my-backup.fanta.json")), qPrintable(path));
    QCOMPARE(child<QLineEdit>(panel, "exportNameEdit")->text(),
             QStringLiteral("my-backup.fanta.json"));
    QVERIFY(QFileInfo::exists(path));
    QCOMPARE(panel.lastExportPath(), path);

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray bytes = file.readAll();
    file.close();
    QVERIFY(!QString::fromUtf8(bytes).contains(QStringLiteral("secret-server")));
    QVERIFY(!QString::fromUtf8(bytes).contains(QStringLiteral("super-secret-password")));

    const BackupCodec::ParsedBackup parsed = BackupCodec::parseBackup(bytes);
    QVERIFY2(parsed.ok, qPrintable(BackupCodec::parseErrorText(parsed.error)));
    QCOMPARE(parsed.appVersion, QString::fromLatin1(APP_VERSION));
    QCOMPARE(parsed.profile, QStringLiteral("custom"));
    QVERIFY(parsed.settings.contains(QStringLiteral("TimeDisplay/OffsetX")));
    QCOMPARE(parsed.settings.value(QStringLiteral("TimeDisplay/OffsetX")), QStringLiteral("50"));
    QVERIFY(parsed.settings.contains(QStringLiteral("Playback/AutoPauseFullscreen")));
    QCOMPARE(parsed.settings.size(), 2);
    QVERIFY(!parsed.settings.contains(QStringLiteral("MoreSetting/Language")));
    QVERIFY(!parsed.settings.contains(QStringLiteral("Upload/Server")));
    QVERIFY(!parsed.settings.contains(QStringLiteral("App/Password")));

    QVERIFY(child<QLabel>(panel, "exportSuccessLabel")->text().contains(QStringLiteral("已导出 2 项")));
    QVERIFY(!child<QPushButton>(panel, "btnExportCopyPath")->isHidden());
}

void TstBackupPanel::exportRejectsInvalidInputs()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    BackupPanel panel;
    child<QPushButton>(panel, "btnExportConfig")->click();
    QLineEdit *dirEdit = child<QLineEdit>(panel, "exportDirEdit");
    QLineEdit *nameEdit = child<QLineEdit>(panel, "exportNameEdit");
    QLabel *error = child<QLabel>(panel, "exportErrorLabel");
    QFrame *box = child<QFrame>(panel, "exportResultBox");
    QPushButton *run = child<QPushButton>(panel, "btnExportRun");

    dirEdit->setText(tmp.path());
    nameEdit->clear();
    run->click();
    QVERIFY(!error->isHidden());
    QVERIFY(error->text().contains(QStringLiteral("文件名")));
    QVERIFY(box->isHidden());

    nameEdit->setText(QStringLiteral("bad/name"));
    run->click();
    QVERIFY(error->text().contains(QStringLiteral("路径分隔符")));

    nameEdit->setText(QStringLiteral("ok"));
    dirEdit->setText(tmp.filePath(QStringLiteral("not-exist-dir")));
    run->click();
    QVERIFY(error->text().contains(QStringLiteral("目录不存在")));

    dirEdit->setText(tmp.path());
    child<QCheckBox>(panel, "exportGroupDisplay")->setChecked(false);
    child<QCheckBox>(panel, "exportGroupPlayback")->setChecked(false);
    run->click();
    QVERIFY(error->text().contains(QStringLiteral("至少勾选")));
    QVERIFY(box->isHidden());
    QVERIFY(QDir(tmp.path()).entryList(QDir::Files).isEmpty());
}

void TstBackupPanel::importPreviewMergeHotApplyAndUndo()
{
    IniManager *ini = IniManager::instance();
    ini->setValue("TimeDisplay/Anchor", "br");
    ini->setValue("TimeDisplay/OffsetX", 50);
    ini->setValue("TimeDisplay/OffsetY", 100);
    ini->setValue("Playback/AutoPauseFullscreen", false);
    ini->setValue("MoreSetting/Language", "zh_CN");
    ini->setValue("Upload/Server", "keep-server");
    ini->setValue("Upload/Token", "keep-token");
    ini->setValue("App/Password", "pw");
    ini->sync();

    QMap<QString, QString> incoming;
    incoming.insert(QStringLiteral("TimeDisplay/Anchor"), QStringLiteral("tl"));
    incoming.insert(QStringLiteral("TimeDisplay/OffsetX"), QStringLiteral("50"));
    incoming.insert(QStringLiteral("TimeDisplay/OffsetY"), QStringLiteral("100"));
    incoming.insert(QStringLiteral("Playback/AutoPauseFullscreen"), QStringLiteral("true"));
    incoming.insert(QStringLiteral("Playback/StaticFallback"), QStringLiteral("true"));
    incoming.insert(QStringLiteral("Bad/Unknown"), QStringLiteral("x"));
    incoming.insert(QStringLiteral("Upload/Token"), QStringLiteral("evil"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = writeBackupFile(tmp, makeRaw(incoming));
    QVERIFY(!path.isEmpty());

    BackupPanel panel;
    QSignalSpy layoutSpy(dApp, &Application::layoutChanged);
    QSignalSpy playbackSpy(dApp, &Application::playbackSettingsChanged);
    QSignalSpy appliedSpy(&panel, &BackupPanel::settingsApplied);
    QSignalSpy timeVisSpy(dApp, &Application::setTimeVisible);
    QSignalSpy cardSpy(dApp, &Application::setTimeCardEnabled);

    QVERIFY(panel.beginImportFromFile(path));
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Import);
    QCOMPARE(panel.pendingImportPath(), path);

    QCOMPARE(child<QLabel>(panel, "importFileName")->text(), QStringLiteral("import.fanta.json"));
    const QString meta = child<QLabel>(panel, "importMetaLabel")->text();
    QVERIFY(meta.contains(QStringLiteral("2026-12-25")));
    QVERIFY(meta.contains(QStringLiteral("2.1.7")));
    QVERIFY(meta.contains(QStringLiteral("校验和已通过")));

    QCOMPARE(child<QLabel>(panel, "importStatModified")->text(), QStringLiteral("2"));
    QCOMPARE(child<QLabel>(panel, "importStatAdded")->text(), QStringLiteral("1"));
    QCOMPARE(child<QLabel>(panel, "importStatUnchanged")->text(), QStringLiteral("2"));
    QCOMPARE(child<QLabel>(panel, "importStatIgnored")->text(), QStringLiteral("2"));
    QVERIFY(child<QLabel>(panel, "importFixedHint")->isHidden());
    QVERIFY(child<QRadioButton>(panel, "importModeMerge")->isChecked());
    QVERIFY(!child<QRadioButton>(panel, "importModeReplace")->isChecked());
    QVERIFY(child<QCheckBox>(panel, "importAutoBackupCheck")->isChecked());
    QVERIFY(!child<QCheckBox>(panel, "importAutoBackupCheck")->isEnabled());
    QVERIFY(child<QLabel>(panel, "importNoChangesLabel")->isHidden());

    QListWidget *list = child<QListWidget>(panel, "importDiffList");
    QCOMPARE(list->count(), 3);
    bool hasAnchor = false;
    bool hasAdded = false;
    for (int i = 0; i < list->count(); ++i) {
        const QString row = list->item(i)->text();
        if (row.contains(QStringLiteral("TimeDisplay/Anchor"))
                && row.contains(QStringLiteral("br"))
                && row.contains(QStringLiteral("tl")))
            hasAnchor = true;
        if (row.contains(QStringLiteral("Playback/StaticFallback"))
                && row.contains(QStringLiteral("未设置"))
                && row.contains(QStringLiteral("true")))
            hasAdded = true;
    }
    QVERIFY(hasAnchor);
    QVERIFY(hasAdded);
    QVERIFY(autoBackupFiles().isEmpty());

    child<QPushButton>(panel, "btnImportConfirm")->click();
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Done);

    QCOMPARE(ini->value("TimeDisplay/Anchor").toString(), QStringLiteral("tl"));
    QCOMPARE(ini->value("TimeDisplay/OffsetX").toInt(), 50);
    QCOMPARE(ini->value("TimeDisplay/OffsetY").toInt(), 100);
    QCOMPARE(ini->value("Playback/AutoPauseFullscreen").toString(), QStringLiteral("true"));
    QCOMPARE(ini->value("Playback/StaticFallback").toString(), QStringLiteral("true"));
    QVERIFY(!ini->contains("Bad/Unknown"));
    QCOMPARE(ini->value("Upload/Server").toString(), QStringLiteral("keep-server"));
    QCOMPARE(ini->value("Upload/Token").toString(), QStringLiteral("keep-token"));
    QCOMPARE(ini->value("App/Password").toString(), QStringLiteral("pw"));
    QCOMPARE(ini->value("MoreSetting/Language").toString(), QStringLiteral("zh_CN"));

    const QString backupPath = panel.undoBackupPath();
    QVERIFY(!backupPath.isEmpty());
    QVERIFY(QFileInfo::exists(backupPath));
    QVERIFY(QRegularExpression(QStringLiteral("^config\\.ini\\.bak-\\d{8}-\\d{6}$"))
            .match(QFileInfo(backupPath).fileName()).hasMatch());
    QCOMPARE(autoBackupFiles().size(), 1);

    QCOMPARE(layoutSpy.count(), 1);
    QCOMPARE(playbackSpy.count(), 1);
    QCOMPARE(appliedSpy.count(), 1);
    QCOMPARE(timeVisSpy.count(), 1);
    QCOMPARE(timeVisSpy.at(0).at(0).toBool(), false);
    QCOMPARE(cardSpy.count(), 1);
    QCOMPARE(cardSpy.value(0).at(0).toBool(), false); // 新组件键缺省关闭

    const QString doneText = child<QLabel>(panel, "backupDoneLabel")->text();
    QVERIFY(doneText.contains(QStringLiteral("已导入 3 项")));
    QVERIFY(doneText.contains(QFileInfo(backupPath).fileName()));
    QVERIFY(child<QLabel>(panel, "backupUndoResultLabel")->isHidden());
    QPushButton *undoBtn = child<QPushButton>(panel, "btnUndoImport");
    QVERIFY(undoBtn->isEnabled());

    // 撤销：恢复到导入前快照并再次热应用
    undoBtn->click();
    QCOMPARE(ini->value("TimeDisplay/Anchor").toString(), QStringLiteral("br"));
    QCOMPARE(ini->value("TimeDisplay/OffsetX").toInt(), 50);
    QCOMPARE(ini->value("TimeDisplay/OffsetY").toInt(), 100);
    QCOMPARE(ini->value("Playback/AutoPauseFullscreen").toBool(), false);
    QVERIFY(!ini->contains("Playback/StaticFallback"));
    QVERIFY(!ini->contains("Bad/Unknown"));
    QCOMPARE(ini->value("Upload/Server").toString(), QStringLiteral("keep-server"));
    QCOMPARE(ini->value("Upload/Token").toString(), QStringLiteral("keep-token"));
    QCOMPARE(ini->value("App/Password").toString(), QStringLiteral("pw"));
    QCOMPARE(ini->value("MoreSetting/Language").toString(), QStringLiteral("zh_CN"));
    QVERIFY(!undoBtn->isEnabled());
    QVERIFY(!child<QLabel>(panel, "backupUndoResultLabel")->isHidden());
    QVERIFY(child<QLabel>(panel, "backupUndoResultLabel")->text().contains(QStringLiteral("已撤销")));
    QCOMPARE(layoutSpy.count(), 2);
    QCOMPARE(playbackSpy.count(), 2);
    QCOMPARE(appliedSpy.count(), 2);
    QCOMPARE(timeVisSpy.count(), 2);
    QVERIFY(QFileInfo::exists(backupPath));
    QVERIFY(!panel.undoImport()); // 已经撤销过，不再重复生效

    // 关闭回到首页
    child<QPushButton>(panel, "btnDoneClose")->click();
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Idle);
}

void TstBackupPanel::importRejectsTamperedAndBadFiles()
{
    IniManager *ini = IniManager::instance();
    ini->setValue("TimeDisplay/Anchor", "br");
    ini->sync();

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    QMap<QString, QString> incoming;
    incoming.insert(QStringLiteral("TimeDisplay/Anchor"), QStringLiteral("tl"));
    QByteArray raw = makeRaw(incoming);
    QVERIFY(raw.contains("\"tl\""));
    raw.replace("\"tl\"", "\"tr\"");
    const QString tampered = writeBackupFile(tmp, raw, QStringLiteral("tampered.fanta.json"));

    BackupPanel panel;
    QVERIFY(!panel.beginImportFromFile(tampered));
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Idle);
    QLabel *idleError = child<QLabel>(panel, "backupIdleError");
    QVERIFY(!idleError->isHidden());
    QVERIFY(idleError->text().contains(QStringLiteral("校验失败")));
    QCOMPARE(ini->value("TimeDisplay/Anchor").toString(), QStringLiteral("br"));
    QVERIFY(autoBackupFiles().isEmpty());

    // 空文件
    const QString empty = writeBackupFile(tmp, QByteArray(), QStringLiteral("empty.fanta.json"));
    QVERIFY(!panel.beginImportFromFile(empty));
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Idle);
    QVERIFY(idleError->text().contains(QStringLiteral("JSON")));

    // 超大文件
    const QString big = writeBackupFile(tmp, QByteArray(BackupCodec::MaxBytes + 32, ' '),
                                        QStringLiteral("big.fanta.json"));
    QVERIFY(!panel.beginImportFromFile(big));
    QVERIFY(idleError->text().contains(QStringLiteral("512 KB")));

    // 版本不受支持
    const QString version = writeBackupFile(tmp, makeRaw(incoming, 99),
                                            QStringLiteral("future.fanta.json"));
    QVERIFY(!panel.beginImportFromFile(version));
    QVERIFY(idleError->text().contains(QStringLiteral("版本")));

    // 文件不存在
    QVERIFY(!panel.beginImportFromFile(tmp.filePath(QStringLiteral("missing.fanta.json"))));
    QVERIFY(idleError->text().contains(QStringLiteral("找不到")));

    QCOMPARE(panel.currentPage(), BackupPanel::Page::Idle);
    QCOMPARE(ini->value("TimeDisplay/Anchor").toString(), QStringLiteral("br"));
    QVERIFY(autoBackupFiles().isEmpty());
}

void TstBackupPanel::replaceModeRequiresSecondClick()
{
    IniManager *ini = IniManager::instance();
    ini->setValue("TimeDisplay/Anchor", "br");
    ini->setValue("TimeDisplay/OffsetX", 50);
    ini->setValue("TimeDisplay/Visible", true);
    ini->setValue("Playback/PauseOnBattery", true);
    ini->setValue("Upload/Server", "keep");
    ini->sync();

    QMap<QString, QString> incoming;
    incoming.insert(QStringLiteral("TimeDisplay/Anchor"), QStringLiteral("tl"));
    incoming.insert(QStringLiteral("TimeDisplay/OffsetX"), QStringLiteral("77"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = writeBackupFile(tmp, makeRaw(incoming));

    BackupPanel panel;
    QVERIFY(panel.beginImportFromFile(path));
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Import);
    QCOMPARE(child<QLabel>(panel, "importStatModified")->text(), QStringLiteral("2"));

    QRadioButton *replace = child<QRadioButton>(panel, "importModeReplace");
    replace->click();
    QVERIFY(replace->isChecked());
    QPushButton *confirm = child<QPushButton>(panel, "btnImportConfirm");
    QLabel *warn = child<QLabel>(panel, "importReplaceWarn");

    // 第一次点击只是武装二次确认
    confirm->click();
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Import);
    QVERIFY(!warn->isHidden());
    QVERIFY(confirm->text().contains(QStringLiteral("再次点击")));
    QCOMPARE(ini->value("TimeDisplay/OffsetX").toInt(), 50);
    QCOMPARE(ini->value("TimeDisplay/Anchor").toString(), QStringLiteral("br"));
    QVERIFY(autoBackupFiles().isEmpty());

    // 切回合并会解除武装
    child<QRadioButton>(panel, "importModeMerge")->click();
    QVERIFY(warn->isHidden());
    QVERIFY(!confirm->text().contains(QStringLiteral("再次点击")));

    // 再选替换并连续两次确认
    replace->click();
    confirm->click();
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Import);
    confirm->click();
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Done);

    // 显示分组：不在文件中的 Visible 被重置（删除），其余键来自文件
    QCOMPARE(ini->value("TimeDisplay/Anchor").toString(), QStringLiteral("tl"));
    QCOMPARE(ini->value("TimeDisplay/OffsetX").toInt(), 77);
    QVERIFY(!ini->contains("TimeDisplay/Visible"));
    // 其他分组与敏感项不受影响
    QCOMPARE(ini->value("Playback/PauseOnBattery").toBool(), true);
    QCOMPARE(ini->value("Upload/Server").toString(), QStringLiteral("keep"));
    QCOMPARE(autoBackupFiles().size(), 1);

    // 撤销还原
    QVERIFY(panel.undoImport());
    QCOMPARE(ini->value("TimeDisplay/Anchor").toString(), QStringLiteral("br"));
    QCOMPARE(ini->value("TimeDisplay/OffsetX").toInt(), 50);
    QCOMPARE(ini->value("TimeDisplay/Visible").toBool(), true);
    QCOMPARE(ini->value("Playback/PauseOnBattery").toBool(), true);
    QCOMPARE(ini->value("Upload/Server").toString(), QStringLiteral("keep"));
}

void TstBackupPanel::outOfRangeValuesAnnotatedAndClamped()
{
    IniManager *ini = IniManager::instance();
    ini->setValue("TimeDisplay/OffsetX", 10);
    ini->sync();

    QMap<QString, QString> incoming;
    incoming.insert(QStringLiteral("TimeDisplay/OffsetX"), QStringLiteral("99999"));
    incoming.insert(QStringLiteral("Playback/FullscreenEnterDelayMs"), QStringLiteral("99999"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = writeBackupFile(tmp, makeRaw(incoming));

    BackupPanel panel;
    QVERIFY(panel.beginImportFromFile(path));
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Import);
    QCOMPARE(child<QLabel>(panel, "importStatModified")->text(), QStringLiteral("1"));
    QCOMPARE(child<QLabel>(panel, "importStatAdded")->text(), QStringLiteral("1"));
    QLabel *fixed = child<QLabel>(panel, "importFixedHint");
    QVERIFY(!fixed->isHidden());
    QVERIFY(fixed->text().contains(QStringLiteral("2")));

    QListWidget *list = child<QListWidget>(panel, "importDiffList");
    QCOMPARE(list->count(), 2);
    bool seenOffset = false;
    bool seenDelay = false;
    for (int i = 0; i < list->count(); ++i) {
        const QString row = list->item(i)->text();
        QVERIFY(row.contains(QStringLiteral("已修正")));
        if (row.contains(QStringLiteral("TimeDisplay/OffsetX"))
                && row.contains(QStringLiteral("99999"))
                && row.contains(QStringLiteral("10000")))
            seenOffset = true;
        if (row.contains(QStringLiteral("Playback/FullscreenEnterDelayMs"))
                && row.contains(QStringLiteral("2000")))
            seenDelay = true;
    }
    QVERIFY(seenOffset);
    QVERIFY(seenDelay);

    child<QPushButton>(panel, "btnImportConfirm")->click();
    QCOMPARE(panel.currentPage(), BackupPanel::Page::Done);
    QCOMPARE(ini->value("TimeDisplay/OffsetX").toInt(), 10000);
    QCOMPARE(ini->value("Playback/FullscreenEnterDelayMs").toInt(), 2000);
}

int main(int argc, char **argv)
{
    Application app(argc, argv);
    TstBackupPanel tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_backuppanel.moc"
