/*
 * tst_iconviewkeys - IconView 键盘交互集成测试（offscreen 平台）
 *
 * 用真实的 IconView + FileModel 在临时目录上驱动 QTest::keyClick，
 * 验证「键入即搜索」的按键→匹配→选中链路。
 */

#include <QtTest>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QDir>
#include <QAction>
#include "inimanager.h"

#include "application.h"
#include "iconview.h"

class TstIconViewKeys : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void typeAheadSelects();
    void typeAheadBufferAccumulates();
    void typeAheadResetsAfterTimeout();
    void iconSizeSortAndTextColorSettings();

private:
    QTemporaryDir *m_home = nullptr;
    QString m_desktopDir;
};

void TstIconViewKeys::initTestCase()
{
    m_home = new QTemporaryDir;
    QVERIFY(m_home->isValid());
    qputenv("HOME", m_home->path().toUtf8());
    m_desktopDir = m_home->path() + "/Desktop";
    QDir(m_desktopDir).mkpath(".");
    QFile notes(m_desktopDir + "/notes.txt");
    QVERIFY(notes.open(QIODevice::WriteOnly));
    notes.write("hello");
    notes.close();
    QFile report(m_desktopDir + "/report.pdf");
    QVERIFY(report.open(QIODevice::WriteOnly));
    report.write("pdf");
    report.close();
}

void TstIconViewKeys::cleanupTestCase()
{
    delete m_home;
}

void TstIconViewKeys::typeAheadSelects()
{
    IconView view(0, m_desktopDir);
    view.resize(600, 600);
    view.show();
    QTest::qWaitForWindowExposed(&view);
    QTest::qWait(300); // QFileSystemModel 异步加载

    QTest::keyClick(&view, Qt::Key_N);
    QTest::keyClick(&view, Qt::Key_O);
    QTest::qWait(100);

    const QModelIndex current = view.currentIndex();
    QVERIFY2(current.isValid(), "type-ahead should set current index");
    QCOMPARE(current.data(Qt::DisplayRole).toString(), QString("notes.txt"));
}

void TstIconViewKeys::typeAheadBufferAccumulates()
{
    IconView view(0, m_desktopDir);
    view.resize(600, 600);
    view.show();
    QTest::qWaitForWindowExposed(&view);
    QTest::qWait(300);

    // "r" 命中 report.pdf（首个 r 前缀），继续输入 "re" 仍命中 report.pdf
    QTest::keyClick(&view, Qt::Key_R);
    QTest::qWait(100);
    QCOMPARE(view.currentIndex().data(Qt::DisplayRole).toString(), QString("report.pdf"));
    QTest::keyClick(&view, Qt::Key_E);
    QTest::qWait(100);
    QCOMPARE(view.currentIndex().data(Qt::DisplayRole).toString(), QString("report.pdf"));
}

void TstIconViewKeys::typeAheadResetsAfterTimeout()
{
    IconView view(0, m_desktopDir);
    view.resize(600, 600);
    view.show();
    QTest::qWaitForWindowExposed(&view);
    QTest::qWait(300);

    // 输入 "n" 后等待缓冲超时清空，再输入 "o" 应重新从空缓冲匹配
    QTest::keyClick(&view, Qt::Key_N);
    QTest::qWait(100);
    QCOMPARE(view.currentIndex().data(Qt::DisplayRole).toString(), QString("notes.txt"));
    QTest::qWait(1100); // 900ms 清空缓冲
    QTest::keyClick(&view, Qt::Key_R);
    QTest::qWait(100);
    QCOMPARE(view.currentIndex().data(Qt::DisplayRole).toString(), QString("report.pdf"));
}

void TstIconViewKeys::iconSizeSortAndTextColorSettings()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();

    IconView view(0, m_desktopDir);
    view.resize(600, 600);
    view.show();
    QTest::qWaitForWindowExposed(&view);

    const auto actionByText = [&view](const QString &text) -> QAction * {
        for (QAction *a : view.findChildren<QAction *>()) {
            if (a->text() == text) {
                return a;
            }
        }
        return nullptr;
    };

    // 图标大小菜单：小/中/大三个尺寸均持久化到 WallPaper/IconSize
    QAction *small = actionByText(QStringLiteral("Small Icons"));
    QAction *medium = actionByText(QStringLiteral("Medium Icons"));
    QAction *big = actionByText(QStringLiteral("Large Icons"));
    QVERIFY(small && medium && big);
    small->trigger();
    QCOMPARE(IniManager::instance()->value("WallPaper/IconSize").toInt(), 100);
    QVERIFY(small->isChecked());
    medium->trigger();
    QCOMPARE(IniManager::instance()->value("WallPaper/IconSize").toInt(), 140);
    QVERIFY(medium->isChecked());
    big->trigger();
    QCOMPARE(IniManager::instance()->value("WallPaper/IconSize").toInt(), 180);
    QVERIFY(big->isChecked());

    // 排序菜单：按名称/修改时间/文件大小/文件类型写入 WallPaper/SortFilter
    const struct { const char *text; int role; } sorts[] = {
        { "Name", Qt::DisplayRole },
        { "Change Date", Qt::UserRole + 1 },
        { "File Size", Qt::UserRole + 2 },
        { "File Type", Qt::UserRole + 3 },
    };
    for (const auto &s : sorts) {
        QAction *a = actionByText(QString::fromLatin1(s.text));
        QVERIFY2(a != nullptr, s.text);
        a->trigger();
        QCOMPARE(IniManager::instance()->value("WallPaper/SortFilter").toInt(), s.role);
        QVERIFY(a->isChecked());
    }

    // 图标文字颜色：自动/常亮浅色/常亮深色写入 WallPaper/IconTextMode
    const struct { const char *text; int mode; } modes[] = {
        { "Auto", 0 }, { "Light", 1 }, { "Dark", 2 },
    };
    for (const auto &m : modes) {
        QAction *a = actionByText(QString::fromLatin1(m.text));
        QVERIFY2(a != nullptr, m.text);
        a->trigger();
        QCOMPARE(IniManager::instance()->value("WallPaper/IconTextMode").toInt(), m.mode);
        QVERIFY(a->isChecked());
    }
}

QTEST_MAIN(TstIconViewKeys)
#include "tst_iconviewkeys.moc"
