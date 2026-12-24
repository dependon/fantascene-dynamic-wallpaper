/*
 * tst_settingsui - 历史页循环播放开关与壁纸引擎路径设置 UI 层测试
 *
 * 覆盖：historyWidget::loopBox 切换 m_isPlayList + saveSetting 广播；
 *       wallpaperEnginePlugin 路径必须包含 steam（忽略大小写）、ini 持久化与返回信号。
 */

#include <QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QDir>

#include "application.h"
#include "historywidget.h"
#include "inimanager.h"
#include "wallpaperengineplugin.h"

class TstSettingsUi : public QObject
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
    void historyLoopBoxPersistsAndBroadcasts();
    void wallpaperEnginePathRequiresSteam();
};

void TstSettingsUi::init()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();
}

void TstSettingsUi::historyLoopBoxPersistsAndBroadcasts()
{
    dApp->m_isPlayList = false;
    dApp->m_allPath.clear();
    dApp->m_playlistPath.clear();

    historyWidget w(nullptr, true);
    QCheckBox *loop = child<QCheckBox>(w, "loopBox");
    QVERIFY(loop != nullptr);
    QVERIFY(!loop->isChecked());
    QSignalSpy saveSpy(dApp, &Application::saveSetting);

    loop->click();
    QVERIFY(loop->isChecked());
    QVERIFY(dApp->m_isPlayList);
    QVERIFY(saveSpy.count() >= 1);

    loop->click();
    QVERIFY(!loop->isChecked());
    QVERIFY(!dApp->m_isPlayList);
    QVERIFY(saveSpy.count() >= 2);
}

void TstSettingsUi::wallpaperEnginePathRequiresSteam()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString steamDir = tmp.path() + QStringLiteral("/Steam/steamapps");
    QVERIFY(QDir().mkpath(steamDir));

    dApp->m_wallpaperEnginePath.clear();
    wallpaperEnginePlugin w(nullptr, true);
    QLineEdit *edit = child<QLineEdit>(w, "enginePath");
    QPushButton *setBtn = child<QPushButton>(w, "setBtn");
    QVERIFY(edit && setBtn);
    QSignalSpy backSpy(&w, &wallpaperEnginePlugin::backRequested);

    // 不含 steam 的路径被拒绝，不写入 ini
    edit->setText(QStringLiteral("/opt/not-a-game-dir"));
    setBtn->click();
    QVERIFY(!IniManager::instance()->contains("WallPaper/wallpaperEnginePath"));
    QVERIFY(dApp->m_wallpaperEnginePath != QStringLiteral("/opt/not-a-game-dir"));

    // 含 steam（忽略大小写）的路径被接受并持久化
    edit->setText(steamDir);
    setBtn->click();
    QCOMPARE(IniManager::instance()->value("WallPaper/wallpaperEnginePath").toString(), steamDir);
    QCOMPARE(dApp->m_wallpaperEnginePath, steamDir);

    child<QPushButton>(w, "btnClose")->click();
    QCOMPARE(backSpy.count(), 1);
    child<QPushButton>(w, "cancelBtn")->click();
    QCOMPARE(backSpy.count(), 2);
}

int main(int argc, char **argv)
{
    Application app(argc, argv);
    TstSettingsUi tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "tst_settingsui.moc"
