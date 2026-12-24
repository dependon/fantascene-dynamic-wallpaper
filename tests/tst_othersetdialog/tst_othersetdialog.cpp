/*
 * tst_othersetdialog - 「其他显示控件」设置页新增卡片开关与默认值规则单元测试
 *
 * 覆盖：卡片背景开关默认值与勾选状态持久化、背景颜色按钮联动置灰、
 *       设置页默认尺寸/默认格式回填、非法尺寸/字号回退、老用户已保存配置不被覆盖。
 */

#include <QtTest>
#include <QCheckBox>
#include <QLineEdit>
#include <QComboBox>
#include <QFontComboBox>
#include <QPushButton>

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

private Q_SLOTS:
    void init();
    void cardSwitchDefaultsAndPersistence();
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
    QCheckBox *cb = child<QCheckBox>(dlg, "checkBoxCardMode");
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
        QCheckBox *cb2 = child<QCheckBox>(dlg2, "checkBoxCardMode");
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
    QVERIFY(!child<QCheckBox>(dlg, "checkBoxCardMode")->isChecked());
}

QTEST_MAIN(TstOtherSetDialog)
#include "tst_othersetdialog.moc"
