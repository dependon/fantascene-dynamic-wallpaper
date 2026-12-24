/*
 * tst_playlistsetting - 「循环播放设置」对话框 UI 层单元测试
 *
 * 覆盖：默认 600s 回填、预设芯片联动、手动输入、非法值回退、
 *       okBtn/returnPressed 持久化与 saveSetting 广播、cancelBtn 不保存。
 */

#include <QtTest>
#include <QApplication>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>

#include "application.h"
#include "listview/playlistsettingdialog.h"

extern int g_playListTimerCalls;

class TstPlaylistSetting : public QObject
{
    Q_OBJECT

private:
    template <typename T>
    static T *child(QWidget &w, const char *name)
    {
        return w.findChild<T *>(QString::fromLatin1(name));
    }

private Q_SLOTS:
    void init();
    void initialAndPresetChips();
    void manualInputAndLabel();
    void okPersistsAndInvalidFallback();
    void returnPressedAndCancel();
};

void TstPlaylistSetting::init()
{
    dApp->m_PlaylistTimer = 0;
    g_playListTimerCalls = 0;
}

void TstPlaylistSetting::initialAndPresetChips()
{
    PlaylistSettingDialog dlg(nullptr, true);
    QLineEdit *edit = child<QLineEdit>(dlg, "timeEdit");
    QLabel *label = child<QLabel>(dlg, "label_current");
    QVERIFY(edit && label);
    QCOMPARE(edit->text(), QStringLiteral("600"));
    QVERIFY(child<QPushButton>(dlg, "btn600")->isChecked());
    QVERIFY(label->text().contains(QStringLiteral("10")));

    const struct { const char *btn; int value; } chips[] = {
        { "btn60", 60 }, { "btn300", 300 }, { "btn600", 600 },
        { "btn1800", 1800 }, { "btn3600", 3600 }
    };
    for (const auto &c : chips) {
        child<QPushButton>(dlg, c.btn)->click();
        QCOMPARE(edit->text(), QString::number(c.value));
        QVERIFY(child<QPushButton>(dlg, c.btn)->isChecked());
        for (const auto &other : chips) {
            if (other.btn != c.btn) {
                QVERIFY(!child<QPushButton>(dlg, other.btn)->isChecked());
            }
        }
    }
    QVERIFY(label->text().contains(QStringLiteral("1")));
}

void TstPlaylistSetting::manualInputAndLabel()
{
    PlaylistSettingDialog dlg(nullptr, true);
    QLineEdit *edit = child<QLineEdit>(dlg, "timeEdit");
    edit->setText(QStringLiteral("125"));
    QVERIFY(!child<QPushButton>(dlg, "btn60")->isChecked());
    QVERIFY(!child<QPushButton>(dlg, "btn600")->isChecked());
    QVERIFY(child<QLabel>(dlg, "label_current")->text().contains(QStringLiteral("2")));
    QVERIFY(child<QLabel>(dlg, "label_current")->text().contains(QStringLiteral("5")));
}

void TstPlaylistSetting::okPersistsAndInvalidFallback()
{
    dApp->m_PlaylistTimer = 300;
    PlaylistSettingDialog dlg(nullptr, true);
    QSignalSpy saveSpy(dApp, &Application::saveSetting);

    child<QLineEdit>(dlg, "timeEdit")->setText(QStringLiteral("120"));
    child<QPushButton>(dlg, "okBtn")->click();
    QCOMPARE(dApp->m_PlaylistTimer, 120);
    QCOMPARE(g_playListTimerCalls, 1);
    QCOMPARE(saveSpy.count(), 1);
    QVERIFY(!dlg.isVisible());

    // 非法输入回退到当前已保存值，且不触发保存
    dlg.show();
    child<QLineEdit>(dlg, "timeEdit")->setText(QStringLiteral("0"));
    child<QPushButton>(dlg, "okBtn")->click();
    QCOMPARE(child<QLineEdit>(dlg, "timeEdit")->text(), QStringLiteral("120"));
    QCOMPARE(dApp->m_PlaylistTimer, 120);
    QCOMPARE(g_playListTimerCalls, 1);
    QCOMPARE(saveSpy.count(), 1);
    QVERIFY(dlg.isVisible());

    child<QLineEdit>(dlg, "timeEdit")->setText(QStringLiteral("-9"));
    child<QPushButton>(dlg, "okBtn")->click();
    QCOMPARE(child<QLineEdit>(dlg, "timeEdit")->text(), QStringLiteral("120"));

    child<QLineEdit>(dlg, "timeEdit")->setText(QStringLiteral("abc"));
    child<QPushButton>(dlg, "okBtn")->click();
    QCOMPARE(child<QLineEdit>(dlg, "timeEdit")->text(), QStringLiteral("120"));
    QCOMPARE(saveSpy.count(), 1);
}

void TstPlaylistSetting::returnPressedAndCancel()
{
    PlaylistSettingDialog dlg(nullptr, true);
    QSignalSpy saveSpy(dApp, &Application::saveSetting);
    QLineEdit *edit = child<QLineEdit>(dlg, "timeEdit");

    edit->setText(QStringLiteral("900"));
    emit edit->returnPressed();
    QCOMPARE(dApp->m_PlaylistTimer, 900);
    QCOMPARE(saveSpy.count(), 1);

    dlg.show();
    edit->setText(QStringLiteral("60"));
    child<QPushButton>(dlg, "cancelBtn")->click();
    QCOMPARE(dApp->m_PlaylistTimer, 900);
    QCOMPARE(saveSpy.count(), 1);
    QVERIFY(!dlg.isVisible());
}

int main(int argc, char **argv)
{
    Application app(argc, argv);
    TstPlaylistSetting tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "tst_playlistsetting.moc"
