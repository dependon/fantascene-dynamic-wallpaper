/*
 * tst_othersetdialog - 「其他显示控件」设置页开关与默认值规则 UI 层单元测试
 *
 * 覆盖：
 *   1. 卡片背景开关默认值、勾选状态持久化、背景颜色按钮联动置灰；
 *   2. 四个控件 Visible 开关与卡片背景开关的真实 dApp 信号广播（QSignalSpy）与无串扰；
 *   3. 真实鼠标事件（QTest::mouseClick）点按开关后的状态、ini 与信号一致性；
 *   4. 重新打开设置页时从 ini 恢复勾选状态且不误触发卡片模式广播；
 *   5. 卡片开关与 Visible 开关互不干扰；
 *   6. 默认尺寸/默认格式回填、非法尺寸/字号回退、老用户已保存配置不被覆盖。
 */

#include <QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QLineEdit>
#include <QComboBox>
#include <QFontComboBox>
#include <QPushButton>
#include <QSignalSpy>

#include "application.h"
#include "inimanager.h"
#include "othersetdialog.h"

class TstOtherSetDialog : public QObject
{
    Q_OBJECT

private:
    template <typename T>
    static T *child(QWidget &w, const char *name)
    {
        return w.findChild<T *>(QString::fromLatin1(name));
    }

    static QCheckBox *checkBox(QWidget &w, const char *name)
    {
        return child<QCheckBox>(w, name);
    }

private Q_SLOTS:
    void init();
    void cardSwitchDefaultsAndPersistence();
    void switchesBroadcastSignalsAndPersist();
    void switchesRestoreFromIniWithoutCrossTalk();
    void mouseClickOnSwitches();
    void defaultUiFieldsAndFallback();
    void existingUserConfigPreserved();
};

void TstOtherSetDialog::init()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();
}

void TstOtherSetDialog::cardSwitchDefaultsAndPersistence()
{
    OtherSetDialog dlg(nullptr, true);
    QCheckBox *cb = checkBox(dlg, "checkBoxCardMode");
    QPushButton *cpuBgBtn = child<QPushButton>(dlg, "selectBtn_cpu_3");
    QPushButton *memBgBtn = child<QPushButton>(dlg, "selectBtn_memory_3");
    QVERIFY(cb != nullptr && cpuBgBtn != nullptr && memBgBtn != nullptr);

    // 默认开启卡片背景，背景颜色按钮可用
    QVERIFY(cb->isChecked());
    QVERIFY(cpuBgBtn->isEnabled());
    QVERIFY(memBgBtn->isEnabled());

    // 点击关闭：写 ini + 背景颜色按钮置灰
    cb->click();
    QVERIFY(!cb->isChecked());
    QVERIFY(!IniManager::instance()->value("MonitorStyle/CardEnabled", true).toBool());
    QVERIFY(!cpuBgBtn->isEnabled());
    QVERIFY(!memBgBtn->isEnabled());

    // 重新打开设置页：从 ini 恢复无卡片状态，且构造函数回填不误触发信号覆盖
    {
        OtherSetDialog dlg2(nullptr, true);
        QCheckBox *cb2 = checkBox(dlg2, "checkBoxCardMode");
        QVERIFY(cb2 != nullptr);
        QVERIFY(!cb2->isChecked());
        QVERIFY(!child<QPushButton>(dlg2, "selectBtn_cpu_3")->isEnabled());
        QVERIFY(!IniManager::instance()->value("MonitorStyle/CardEnabled", true).toBool());
    }

    // 再点回开启：恢复 ini=true 与按钮可用
    cb->click();
    QVERIFY(cb->isChecked());
    QVERIFY(IniManager::instance()->value("MonitorStyle/CardEnabled", false).toBool());
    QVERIFY(cpuBgBtn->isEnabled());
    QVERIFY(memBgBtn->isEnabled());
}

void TstOtherSetDialog::switchesBroadcastSignalsAndPersist()
{
    // main() 创建的 Application 就是 QCoreApplication::instance()，dApp 广播可被 QSignalSpy 捕获
    QVERIFY(qobject_cast<Application *>(QCoreApplication::instance()) != nullptr);

    OtherSetDialog dlg(nullptr, true);
    QSignalSpy cardSpy(dApp, &Application::setMonitorCardEnabled);
    QSignalSpy timeSpy(dApp, &Application::setTimeVisible);
    QSignalSpy cpuSpy(dApp, &Application::setCpuVisible);
    QSignalSpy memSpy(dApp, &Application::setMemoryVisible);
    QSignalSpy netSpy(dApp, &Application::setNetworkVisible);
    QVERIFY(cardSpy.isValid() && timeSpy.isValid() && cpuSpy.isValid()
            && memSpy.isValid() && netSpy.isValid());

    struct SwitchSpec {
        const char *widgetName;
        const char *iniKey;
        QSignalSpy *spy;
    };
    const SwitchSpec specs[] = {
        { "checkBoxTimeVisible",   "TimeDisplay/Visible",    &timeSpy },
        { "checkBoxCpuVisible",    "CpuDisplay/Visible",     &cpuSpy },
        { "checkBoxMemoryVisible", "MemoryDisplay/Visible",  &memSpy },
        { "checkBoxNetworkVisible","NetworkDisplay/Visible", &netSpy },
    };

    const auto totalSignals = [&]() {
        return cardSpy.count() + timeSpy.count() + cpuSpy.count() + memSpy.count() + netSpy.count();
    };

    for (const SwitchSpec &s : specs) {
        QCheckBox *cb = checkBox(dlg, s.widgetName);
        QVERIFY2(cb != nullptr, s.widgetName);
        QVERIFY2(!cb->isChecked(), s.widgetName);
        QCOMPARE(totalSignals(), 0);

        // 打开：ini 与对应 dApp 信号同步为 true，其他三路 + 卡片开关不误触发
        cb->click();
        QVERIFY2(cb->isChecked(), s.widgetName);
        QVERIFY2(IniManager::instance()->value(s.iniKey, false).toBool(), s.iniKey);
        QCOMPARE(s.spy->count(), 1);
        QCOMPARE(s.spy->value(0).at(0).toBool(), true);
        QCOMPARE(totalSignals(), 1);
        s.spy->clear();

        // 关闭：ini 与对应 dApp 信号同步为 false
        cb->click();
        QVERIFY2(!cb->isChecked(), s.widgetName);
        QVERIFY2(!IniManager::instance()->value(s.iniKey, true).toBool(), s.iniKey);
        QCOMPARE(s.spy->count(), 1);
        QCOMPARE(s.spy->value(0).at(0).toBool(), false);
        QCOMPARE(totalSignals(), 1);
        s.spy->clear();
    }

    // 卡片背景开关同样广播 false / true，且不影响四个 Visible 信号
    QCheckBox *card = checkBox(dlg, "checkBoxCardMode");
    QVERIFY(card != nullptr && card->isChecked());
    card->click();
    QCOMPARE(cardSpy.count(), 1);
    QCOMPARE(cardSpy.value(0).at(0).toBool(), false);
    QVERIFY(!IniManager::instance()->value("MonitorStyle/CardEnabled", true).toBool());
    QVERIFY(!child<QPushButton>(dlg, "selectBtn_cpu_3")->isEnabled());
    QCOMPARE(totalSignals(), 1);
    cardSpy.clear();

    card->click();
    QCOMPARE(cardSpy.count(), 1);
    QCOMPARE(cardSpy.value(0).at(0).toBool(), true);
    QVERIFY(IniManager::instance()->value("MonitorStyle/CardEnabled", false).toBool());
    QVERIFY(child<QPushButton>(dlg, "selectBtn_cpu_3")->isEnabled());
    QCOMPARE(totalSignals(), 1);
}

void TstOtherSetDialog::switchesRestoreFromIniWithoutCrossTalk()
{
    // 预置混合状态：时间/内存可见，CPU/网速隐藏，卡片关闭
    IniManager::instance()->setValue("TimeDisplay/Visible", true);
    IniManager::instance()->setValue("CpuDisplay/Visible", false);
    IniManager::instance()->setValue("MemoryDisplay/Visible", true);
    IniManager::instance()->setValue("NetworkDisplay/Visible", false);
    IniManager::instance()->setValue("MonitorStyle/CardEnabled", false);
    IniManager::instance()->sync();

    QSignalSpy cardSpy(dApp, &Application::setMonitorCardEnabled);
    OtherSetDialog dlg(nullptr, true);
    // 卡片开关构造回填时主动阻断信号，不得广播，也不得把 ini 改写
    QCOMPARE(cardSpy.count(), 0);
    QVERIFY(!IniManager::instance()->value("MonitorStyle/CardEnabled", true).toBool());
    QVERIFY(checkBox(dlg, "checkBoxCardMode") != nullptr
            && !checkBox(dlg, "checkBoxCardMode")->isChecked());

    QVERIFY(checkBox(dlg, "checkBoxTimeVisible")->isChecked());
    QVERIFY(!checkBox(dlg, "checkBoxCpuVisible")->isChecked());
    QVERIFY(checkBox(dlg, "checkBoxMemoryVisible")->isChecked());
    QVERIFY(!checkBox(dlg, "checkBoxNetworkVisible")->isChecked());
    QVERIFY(IniManager::instance()->value("TimeDisplay/Visible", false).toBool());
    QVERIFY(IniManager::instance()->value("MemoryDisplay/Visible", false).toBool());

    // 从无卡片切回卡片，四个 Visible 开关与 ini 均不受影响
    QSignalSpy timeSpy(dApp, &Application::setTimeVisible);
    QSignalSpy memSpy(dApp, &Application::setMemoryVisible);
    checkBox(dlg, "checkBoxCardMode")->click();
    QVERIFY(IniManager::instance()->value("MonitorStyle/CardEnabled", false).toBool());
    QVERIFY(checkBox(dlg, "checkBoxTimeVisible")->isChecked());
    QVERIFY(checkBox(dlg, "checkBoxMemoryVisible")->isChecked());
    QVERIFY(!checkBox(dlg, "checkBoxCpuVisible")->isChecked());
    QVERIFY(!checkBox(dlg, "checkBoxNetworkVisible")->isChecked());
    QCOMPARE(timeSpy.count(), 0);
    QCOMPARE(memSpy.count(), 0);

    // Visible 开关变化也不影响卡片模式与背景颜色按钮（此时卡片模式已切回开启）
    checkBox(dlg, "checkBoxCpuVisible")->click();
    QVERIFY(IniManager::instance()->value("CpuDisplay/Visible", false).toBool());
    QVERIFY(IniManager::instance()->value("MonitorStyle/CardEnabled", false).toBool());
    QVERIFY(child<QPushButton>(dlg, "selectBtn_cpu_3")->isEnabled());
    QVERIFY(checkBox(dlg, "checkBoxCardMode")->isChecked());
}

void TstOtherSetDialog::mouseClickOnSwitches()
{
    // 走真实鼠标事件路径，验证开关可见、可点、不被遮挡，且信号/ini 正确联动
    OtherSetDialog dlg(nullptr, true);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));

    QSignalSpy cardSpy(dApp, &Application::setMonitorCardEnabled);
    QSignalSpy timeSpy(dApp, &Application::setTimeVisible);
    QCheckBox *card = checkBox(dlg, "checkBoxCardMode");
    QCheckBox *time = checkBox(dlg, "checkBoxTimeVisible");
    QVERIFY(card != nullptr && time != nullptr);
    QVERIFY(card->isVisible() && card->isEnabled());
    QVERIFY(time->isVisible() && time->isEnabled());

    QTest::mouseClick(card, Qt::LeftButton);
    QVERIFY(!card->isChecked());
    QVERIFY(!IniManager::instance()->value("MonitorStyle/CardEnabled", true).toBool());
    QCOMPARE(cardSpy.count(), 1);
    QCOMPARE(cardSpy.value(0).at(0).toBool(), false);
    QVERIFY(!child<QPushButton>(dlg, "selectBtn_cpu_3")->isEnabled());

    QTest::mouseClick(time, Qt::LeftButton);
    QVERIFY(time->isChecked());
    QVERIFY(IniManager::instance()->value("TimeDisplay/Visible", false).toBool());
    QCOMPARE(timeSpy.count(), 1);
    QCOMPARE(timeSpy.value(0).at(0).toBool(), true);
    QCOMPARE(cardSpy.count(), 1);
}

void TstOtherSetDialog::defaultUiFieldsAndFallback()
{
    OtherSetDialog dlg(nullptr, true);
    QCOMPARE(child<QLineEdit>(dlg, "width_cpu")->text(), QStringLiteral("224"));
    QCOMPARE(child<QLineEdit>(dlg, "height_cpu")->text(), QStringLiteral("144"));
    QCOMPARE(child<QLineEdit>(dlg, "width_memory")->text(), QStringLiteral("224"));
    QCOMPARE(child<QLineEdit>(dlg, "height_memory")->text(), QStringLiteral("144"));
    QCOMPARE(child<QLineEdit>(dlg, "width_network")->text(), QStringLiteral("460"));
    QCOMPARE(child<QLineEdit>(dlg, "height_network")->text(), QStringLiteral("112"));
    QCOMPARE(child<QComboBox>(dlg, "comboBoxFormat")->currentText(), QStringLiteral("HH:mm:ss"));
    QCOMPARE(child<QLineEdit>(dlg, "fontSizeEdit")->text(), QStringLiteral("25"));
    QFontComboBox *fc = child<QFontComboBox>(dlg, "fontComboBox");
    QVERIFY(fc != nullptr && !fc->currentText().isEmpty());

    // 非法宽高（0 或负数）回退到各自默认尺寸并同步写回 ini 与输入框
    QLineEdit *wc = child<QLineEdit>(dlg, "width_cpu");
    wc->setText("0");
    emit wc->editingFinished();
    QCOMPARE(wc->text(), QStringLiteral("224"));
    QCOMPARE(IniManager::instance()->value("CpuDisplay/Width").toInt(), 224);

    QLineEdit *hc = child<QLineEdit>(dlg, "height_cpu");
    hc->setText("-3");
    emit hc->editingFinished();
    QCOMPARE(hc->text(), QStringLiteral("144"));
    QCOMPARE(IniManager::instance()->value("CpuDisplay/Height").toInt(), 144);

    QLineEdit *wn = child<QLineEdit>(dlg, "width_network");
    wn->setText("0");
    emit wn->editingFinished();
    QCOMPARE(wn->text(), QStringLiteral("460"));
    QCOMPARE(IniManager::instance()->value("NetworkDisplay/Width").toInt(), 460);

    // 非法字号回退为 25，合法字号正常保存
    QLineEdit *fs = child<QLineEdit>(dlg, "fontSizeEdit");
    fs->setText("500");
    emit fs->editingFinished();
    QCOMPARE(fs->text(), QStringLiteral("25"));
    QCOMPARE(IniManager::instance()->value("TimeDisplay/FontSize").toInt(), 25);

    fs->setText("32");
    emit fs->editingFinished();
    QCOMPARE(IniManager::instance()->value("TimeDisplay/FontSize").toInt(), 32);
}

void TstOtherSetDialog::existingUserConfigPreserved()
{
    // 模拟老用户已保存的位置/宽高/格式/开关
    IniManager::instance()->setValue("CpuDisplay/Width", 300);
    IniManager::instance()->setValue("CpuDisplay/Height", 200);
    IniManager::instance()->setValue("TimeDisplay/TimeFormat", "yyyy-MM-dd");
    IniManager::instance()->setValue("TimeDisplay/FontSize", 40);
    IniManager::instance()->setValue("MonitorStyle/CardEnabled", false);
    IniManager::instance()->sync();

    OtherSetDialog dlg(nullptr, true);
    QCOMPARE(child<QLineEdit>(dlg, "width_cpu")->text(), QStringLiteral("300"));
    QCOMPARE(child<QLineEdit>(dlg, "height_cpu")->text(), QStringLiteral("200"));
    QCOMPARE(child<QComboBox>(dlg, "comboBoxFormat")->currentText(), QStringLiteral("yyyy-MM-dd"));
    QCOMPARE(child<QLineEdit>(dlg, "fontSizeEdit")->text(), QStringLiteral("40"));
    QVERIFY(!checkBox(dlg, "checkBoxCardMode")->isChecked());
}

int main(int argc, char **argv)
{
    Application app(argc, argv);
    TstOtherSetDialog tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "tst_othersetdialog.moc"
