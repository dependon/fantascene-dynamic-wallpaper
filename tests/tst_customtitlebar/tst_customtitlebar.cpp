/*
 * tst_customtitlebar - 主窗口无边框标题栏按钮与最大化/还原行为测试
 *
 * 覆盖：installOnMainWindow 显示最小化/最大化/关闭三按钮；点击最大化按钮与双击标题栏
 *       切换最大化/还原并同步 □/❐ 图标；最大化状态下标题栏拖动不移动窗口。
 */

#include <QtTest>
#include <QApplication>
#include <QMainWindow>
#include <QPushButton>
#include <QSignalSpy>
#include <QWidget>
#include <QVBoxLayout>

#include "customtitlebar.h"

class TstCustomTitleBar : public QObject
{
    Q_OBJECT

private:
    static QList<QPushButton *> titleButtons(QMainWindow &w)
    {
        QWidget *bar = w.findChild<QWidget *>(QStringLiteral("appTitleBar"));
        if (!bar)
            return QList<QPushButton *>();
        QList<QPushButton *> result;
        for (QPushButton *b : bar->findChildren<QPushButton *>()) {
            if (b->objectName() == QLatin1String("titleBarBtn")
                    || b->objectName() == QLatin1String("titleCloseBtn")) {
                result.append(b);
            }
        }
        return result;
    }

private slots:
    void initTestCase()
    {
        qApp->setQuitOnLastWindowClosed(false);
    }

    void installOnMainWindowShowsThreeButtons()
    {
        QMainWindow w;
        w.setWindowTitle(QStringLiteral("星火壁纸"));
        CustomTitleBar *bar = FramelessWindowHelper::installOnMainWindow(&w, w.windowTitle());
        QVERIFY(bar);
        w.show();
        QTest::qWait(10);
        const QList<QPushButton *> buttons = titleButtons(w);
        QCOMPARE(buttons.size(), 3);
        QVERIFY(buttons.at(0)->isVisible());
        QVERIFY(buttons.at(1)->isVisible());
        QVERIFY(buttons.at(2)->isVisible());
        QCOMPARE(buttons.at(0)->text(), QStringLiteral("−"));
        QCOMPARE(buttons.at(1)->text(), QStringLiteral("□"));
        QCOMPARE(buttons.at(2)->text(), QStringLiteral("×"));
        QVERIFY(w.windowFlags() & Qt::WindowMinMaxButtonsHint);
    }

    void maximizeButtonTogglesStateAndIcon()
    {
        QMainWindow w;
        w.resize(900, 640);
        FramelessWindowHelper::installOnMainWindow(&w, w.windowTitle());
        w.show();
        QTest::qWait(20);
        const QList<QPushButton *> buttons = titleButtons(w);
        QCOMPARE(buttons.size(), 3);
        QPushButton *maxBtn = buttons.at(1);

        maxBtn->click();
        QTest::qWait(20);
        QVERIFY(w.isMaximized());
        QCOMPARE(maxBtn->text(), QStringLiteral("❐"));

        maxBtn->click();
        QTest::qWait(20);
        QVERIFY(!w.isMaximized());
        QCOMPARE(maxBtn->text(), QStringLiteral("□"));
    }

    void doubleClickTitleBarTogglesMaximize()
    {
        QMainWindow w;
        w.resize(900, 640);
        QWidget *bar = FramelessWindowHelper::installOnMainWindow(&w, w.windowTitle());
        QVERIFY(bar);
        w.show();
        QTest::qWait(20);

        QTest::mouseDClick(bar, Qt::LeftButton, Qt::NoModifier, QPoint(120, 12));
        QTest::qWait(20);
        QVERIFY(w.isMaximized());

        QTest::mouseDClick(bar, Qt::LeftButton, Qt::NoModifier, QPoint(120, 12));
        QTest::qWait(20);
        QVERIFY(!w.isMaximized());
    }

    void maximizedDragDoesNotMoveWindow()
    {
        QMainWindow w;
        w.resize(900, 640);
        QWidget *bar = FramelessWindowHelper::installOnMainWindow(&w, w.windowTitle());
        QVERIFY(bar);
        w.show();
        QTest::qWait(20);
        titleButtons(w).at(1)->click();
        QTest::qWait(20);
        QVERIFY(w.isMaximized());
        const QPoint before = w.pos();

        QTest::mousePress(bar, Qt::LeftButton, Qt::NoModifier, QPoint(120, 12));
        QTest::mouseMove(bar, QPoint(220, 60));
        QTest::mouseRelease(bar, Qt::LeftButton, Qt::NoModifier, QPoint(220, 60));
        QTest::qWait(20);
        QCOMPARE(w.pos(), before);
        QVERIFY(w.isMaximized());
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    TstCustomTitleBar tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "tst_customtitlebar.moc"
