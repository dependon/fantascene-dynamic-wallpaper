/*
 * tst_layouteditor - 页内布局编辑器（拖动吸附 / 九宫格锚点 / 方向键 / 撤销重做 / 完成取消）单测
 */
#include <QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>

#include "application.h"
#include "inimanager.h"
#include "othertools/layouteditorwidget.h"
#include "runtime/layoutgeometry.h"
#include "runtime/layoutstore.h"

using namespace LayoutGeometry;

class TstLayoutEditor : public QObject
{
    Q_OBJECT

private:
    template <typename T>
    static T *child(QWidget &w, const char *name)
    {
        return w.findChild<T *>(QString::fromLatin1(name));
    }

    static LayoutCanvas *canvas(LayoutEditorWidget &editor)
    {
        return editor.findChild<LayoutCanvas *>(QStringLiteral("layoutCanvas"));
    }

private Q_SLOTS:
    void init();
    void defaultsAndSummary();
    void anchorButtonKeepsRectAndUndoRedo();
    void keyboardNudgeMergesUndoAndTabSelects();
    void dragSnapsGridAndCommitsOnRelease();
    void resetDefaultsAndCommitWritesConfig();
    void settingsTogglePersistOnCommit();
    void cancelDoesNotWriteConfig();
};

void TstLayoutEditor::init()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();
}

void TstLayoutEditor::defaultsAndSummary()
{
    LayoutEditorWidget editor;
    editor.setScreenRect(QRect(0, 0, 1920, 1080));

    QCOMPARE(editor.place(WidgetKind::Time), defaultPlace(WidgetKind::Time));
    QCOMPARE(editor.place(WidgetKind::Cpu), defaultPlace(WidgetKind::Cpu));
    QCOMPARE(editor.place(WidgetKind::Memory), defaultPlace(WidgetKind::Memory));
    QCOMPARE(editor.place(WidgetKind::Network), defaultPlace(WidgetKind::Network));
    QCOMPARE(editor.place(WidgetKind::AudioVisualizer), defaultPlace(WidgetKind::AudioVisualizer));

    QCOMPARE(editor.rectFor(WidgetKind::Time), QRect(1410, 872, 460, 108));
    QCOMPARE(editor.rectFor(WidgetKind::Cpu), QRect(40, 40, 224, 144));
    QCOMPARE(editor.rectFor(WidgetKind::Memory), QRect(40, 300, 224, 144));
    QCOMPARE(editor.rectFor(WidgetKind::Network), QRect(1410, 748, 460, 112));
    QCOMPARE(editor.rectFor(WidgetKind::AudioVisualizer), QRect(680, 872, 560, 160));

    editor.selectWidget(WidgetKind::AudioVisualizer);
    QCOMPARE(child<QLabel>(editor, "layoutSummary")->text(),
             QStringLiteral("当前位置：下中 · 水平居中 · 距底 48"));
    editor.selectWidget(WidgetKind::Time);

    QCOMPARE(editor.selectedWidget(), WidgetKind::Time);
    QCOMPARE(child<QLabel>(editor, "layoutSummary")->text(),
             QStringLiteral("当前位置：右下 · 距右 50 · 距底 100"));
    QCOMPARE(child<QLabel>(editor, "layoutOffsetLabel")->text(),
             QStringLiteral("偏移 X 50 · Y 100"));
    QCOMPARE(child<QLabel>(editor, "layoutScreenLabel")->text(),
             QStringLiteral("主屏 1920×1080"));
    QVERIFY(child<QPushButton>(editor, "layoutAnchorBtn8")->isChecked());
    QVERIFY(child<QPushButton>(editor, "layoutUndoBtn")->isEnabled() == false);
    QVERIFY(child<QPushButton>(editor, "layoutRedoBtn")->isEnabled() == false);
    QVERIFY(child<QCheckBox>(editor, "layoutSnapCheck")->isChecked());
    QCOMPARE(child<QComboBox>(editor, "layoutGridCombo")->currentData().toInt(), 8);

    // 切换选中控件后摘要与锚点九宫格跟随变化
    editor.selectWidget(WidgetKind::Cpu);
    QCOMPARE(child<QLabel>(editor, "layoutSummary")->text(),
             QStringLiteral("当前位置：左上 · 距左 40 · 距上 40"));
    QVERIFY(child<QPushButton>(editor, "layoutAnchorBtn0")->isChecked());
}

void TstLayoutEditor::anchorButtonKeepsRectAndUndoRedo()
{
    LayoutEditorWidget editor;
    editor.setScreenRect(QRect(0, 0, 1920, 1080));
    editor.selectWidget(WidgetKind::Cpu);
    const QRect before = editor.rectFor(WidgetKind::Cpu);

    child<QPushButton>(editor, "layoutAnchorBtn8")->click(); // 右下
    QCOMPARE(editor.place(WidgetKind::Cpu).anchor, Anchor::BottomRight);
    QCOMPARE(editor.rectFor(WidgetKind::Cpu), before);
    QVERIFY(child<QLabel>(editor, "layoutSummary")->text().startsWith(QStringLiteral("当前位置：右下")));
    QVERIFY(child<QPushButton>(editor, "layoutUndoBtn")->isEnabled());
    QVERIFY(child<QPushButton>(editor, "layoutAnchorBtn8")->isChecked());

    child<QPushButton>(editor, "layoutUndoBtn")->click();
    QCOMPARE(editor.place(WidgetKind::Cpu).anchor, Anchor::TopLeft);
    QCOMPARE(editor.rectFor(WidgetKind::Cpu), before);
    QVERIFY(child<QPushButton>(editor, "layoutRedoBtn")->isEnabled());

    child<QPushButton>(editor, "layoutRedoBtn")->click();
    QCOMPARE(editor.place(WidgetKind::Cpu).anchor, Anchor::BottomRight);
    QCOMPARE(editor.rectFor(WidgetKind::Cpu), before);
}

void TstLayoutEditor::keyboardNudgeMergesUndoAndTabSelects()
{
    LayoutEditorWidget editor;
    editor.setScreenRect(QRect(0, 0, 1920, 1080));
    editor.resize(1100, 720);
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));
    editor.selectWidget(WidgetKind::Time);
    const QRect start = editor.rectFor(WidgetKind::Time);

    QTest::keyClick(&editor, Qt::Key_Left);
    QCOMPARE(editor.rectFor(WidgetKind::Time), start.translated(-1, 0));
    QTest::keyClick(&editor, Qt::Key_Left, Qt::ShiftModifier);
    QCOMPARE(editor.rectFor(WidgetKind::Time), start.translated(-11, 0));
    QTest::keyClick(&editor, Qt::Key_Down, Qt::ShiftModifier);
    QCOMPARE(editor.rectFor(WidgetKind::Time), start.translated(-11, 10));

    // 连续方向键合并为一步撤销
    child<QPushButton>(editor, "layoutUndoBtn")->click();
    QCOMPARE(editor.rectFor(WidgetKind::Time), start);
    QVERIFY(!child<QPushButton>(editor, "layoutUndoBtn")->isEnabled());

    // Tab 在五个控件间循环选中
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(editor.selectedWidget(), WidgetKind::Cpu);
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(editor.selectedWidget(), WidgetKind::Memory);
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(editor.selectedWidget(), WidgetKind::Network);
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(editor.selectedWidget(), WidgetKind::AudioVisualizer);
    QTest::keyClick(&editor, Qt::Key_Tab);
    QCOMPARE(editor.selectedWidget(), WidgetKind::Time);
}

void TstLayoutEditor::dragSnapsGridAndCommitsOnRelease()
{
    LayoutEditorWidget editor;
    const QRect screen(0, 0, 1920, 1080);
    editor.setScreenRect(screen);
    editor.resize(1100, 720);
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));

    LayoutCanvas *cv = canvas(editor);
    QVERIFY(cv);
    QVERIFY(cv->width() > 100 && cv->height() > 100);

    const QRect start = editor.rectFor(WidgetKind::Time);
    const QPoint pressView = cv->mapFromLogical(start.center());
    const QPoint targetView = cv->mapFromLogical(QPoint(500, 200));

    const QPoint pressLogical = cv->mapToLogical(pressView);
    const QPoint targetLogical = cv->mapToLogical(targetView);
    const QPoint dragOffset = pressLogical - start.topLeft();

    SnapOptions opt;
    opt.enabled = true;
    opt.gridSize = 8;
    opt.safeMargin = 24;
    opt.magnetThreshold = 6;
    opt.magnetToScreen = true;
    opt.magnetToOtherWidgets = true;
    QVector<QRect> others;
    others << editor.rectFor(WidgetKind::Cpu)
           << editor.rectFor(WidgetKind::Memory)
           << editor.rectFor(WidgetKind::Network);
    const QRect candidate(targetLogical - dragOffset, start.size());
    const QRect expected = LayoutGeometry::snapRect(candidate, screen, opt, others);

    QTest::mousePress(cv, Qt::LeftButton, Qt::NoModifier, pressView);
    QCOMPARE(editor.selectedWidget(), WidgetKind::Time);
    QTest::mouseMove(cv, targetView);
    QTest::mouseRelease(cv, Qt::LeftButton, Qt::NoModifier, targetView);

    QCOMPARE(editor.rectFor(WidgetKind::Time), expected);
    QVERIFY(expected.x() % 8 == 0 || expected.y() % 8 == 0);
    const Place place = editor.place(WidgetKind::Time);
    QCOMPARE(place.anchor, Anchor::TopLeft);
    QCOMPARE(editor.rectFor(WidgetKind::Time), resolveRect(place, screen, start.size(), 24));
    QVERIFY(child<QPushButton>(editor, "layoutUndoBtn")->isEnabled());

    // 撤销一次回到拖动前
    editor.undo();
    QCOMPARE(editor.place(WidgetKind::Time), defaultPlace(WidgetKind::Time));
    QCOMPARE(editor.rectFor(WidgetKind::Time), start);
}

void TstLayoutEditor::resetDefaultsAndCommitWritesConfig()
{
    LayoutEditorWidget editor;
    editor.setScreenRect(QRect(0, 0, 1920, 1080));
    QSignalSpy acceptedSpy(&editor, &LayoutEditorWidget::accepted);
    QSignalSpy layoutSpy(dApp, &Application::layoutChanged);

    editor.selectWidget(WidgetKind::Memory);
    QTest::keyClick(&editor, Qt::Key_Right, Qt::ShiftModifier);
    editor.undo();
    editor.redo();
    const Place expectedMemory{ Anchor::TopLeft, 50, 300 };
    QCOMPARE(editor.place(WidgetKind::Memory), expectedMemory);

    child<QPushButton>(editor, "layoutResetBtn")->click();
    QCOMPARE(editor.place(WidgetKind::Memory), defaultPlace(WidgetKind::Memory));

    child<QPushButton>(editor, "layoutOkBtn")->click();
    QCOMPARE(acceptedSpy.count(), 1);
    QCOMPARE(layoutSpy.count(), 1);

    IniManager *ini = IniManager::instance();
    QCOMPARE(ini->value("Layout/Version").toInt(), 2);
    QCOMPARE(ini->value("Layout/SnapToGrid").toBool(), true);
    QCOMPARE(ini->value("Layout/GridSize").toInt(), 8);
    QCOMPARE(ini->value("Layout/SafeMargin").toInt(), 24);
    QCOMPARE(ini->value("TimeDisplay/Anchor").toString(), QStringLiteral("br"));
    QCOMPARE(ini->value("TimeDisplay/OffsetX").toInt(), 50);
    QCOMPARE(ini->value("TimeDisplay/OffsetY").toInt(), 100);
    QCOMPARE(ini->value("TimeDisplay/X").toInt(), 1410);
    QCOMPARE(ini->value("TimeDisplay/Y").toInt(), 872);
    QCOMPARE(ini->value("CpuDisplay/Anchor").toString(), QStringLiteral("tl"));
    QCOMPARE(ini->value("CpuDisplay/OffsetX").toInt(), 40);
    QCOMPARE(ini->value("MemoryDisplay/OffsetY").toInt(), 300);
    QCOMPARE(ini->value("NetworkDisplay/Anchor").toString(), QStringLiteral("br"));
    QCOMPARE(ini->value("NetworkDisplay/OffsetY").toInt(), 220);
}

void TstLayoutEditor::settingsTogglePersistOnCommit()
{
    LayoutEditorWidget editor;
    editor.setScreenRect(QRect(0, 0, 1920, 1080));
    QCheckBox *snap = child<QCheckBox>(editor, "layoutSnapCheck");
    QComboBox *grid = child<QComboBox>(editor, "layoutGridCombo");
    QCheckBox *safe = child<QCheckBox>(editor, "layoutSafeCheck");

    snap->click();
    grid->setCurrentIndex(grid->findData(16));
    QVERIFY(!editor.layoutSettings().snapToGrid);
    QCOMPARE(editor.layoutSettings().gridSize, 16);
    QVERIFY(safe->isChecked());
    safe->click();
    QVERIFY(!safe->isChecked());

    // 未点完成前不落盘
    QVERIFY(!IniManager::instance()->contains("Layout/SnapToGrid"));

    child<QPushButton>(editor, "layoutOkBtn")->click();
    IniManager *ini = IniManager::instance();
    QCOMPARE(ini->value("Layout/SnapToGrid").toBool(), false);
    QCOMPARE(ini->value("Layout/GridSize").toInt(), 16);

    // 重新加载回填设置
    LayoutEditorWidget editor2;
    QVERIFY(!child<QCheckBox>(editor2, "layoutSnapCheck")->isChecked());
    QCOMPARE(child<QComboBox>(editor2, "layoutGridCombo")->currentData().toInt(), 16);
}

void TstLayoutEditor::cancelDoesNotWriteConfig()
{
    LayoutEditorWidget editor;
    editor.setScreenRect(QRect(0, 0, 1920, 1080));
    QSignalSpy cancelledSpy(&editor, &LayoutEditorWidget::cancelled);
    QSignalSpy layoutSpy(dApp, &Application::layoutChanged);

    editor.selectWidget(WidgetKind::Cpu);
    child<QPushButton>(editor, "layoutAnchorBtn8")->click();
    child<QPushButton>(editor, "layoutCancelBtn")->click();

    QCOMPARE(cancelledSpy.count(), 1);
    QCOMPARE(layoutSpy.count(), 0);
    IniManager *ini = IniManager::instance();
    QVERIFY(!ini->contains("CpuDisplay/Anchor"));
    QVERIFY(!ini->contains("Layout/SnapToGrid"));
}

int main(int argc, char **argv)
{
    Application app(argc, argv);
    TstLayoutEditor tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "tst_layouteditor.moc"
