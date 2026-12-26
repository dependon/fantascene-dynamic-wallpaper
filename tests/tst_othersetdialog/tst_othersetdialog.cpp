/*
 * tst_othersetdialog - 「其他显示控件」设置页开关与默认值规则 UI 层单元测试
 *
 * 覆盖：
 *   1. 五个组件各自的卡片背景开关默认关闭、持久化、背景色行随开关显隐；
 *   2. 四个控件 Visible 开关与五路卡片背景开关的 dApp 信号广播与互不串扰；
 *   3. 真实鼠标事件（QTest::mouseClick）点按开关后的状态、ini 与信号一致性；
 *   4. 重新打开设置页时从 ini 恢复各组件状态且不误触发广播，旧全局键被忽略；
 *   5. 各组件背景色独立读写、取色信号互不串扰；
 *   6. 默认尺寸/默认格式回填、非法尺寸/字号回退、老用户已保存配置不被覆盖。
 */

#include <QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QLineEdit>
#include <QComboBox>
#include <QFontComboBox>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QLabel>
#include <QSignalSpy>
#include <QGuiApplication>
#include <QScreen>
#include <QFrame>
#include <QFile>
#include <QStyle>
#include <QStyleOptionFrame>

#include "application.h"
#include "inimanager.h"
#include "othersetdialog.h"
#include "layouteditorwidget.h"
#include "runtime/layoutstore.h"

static QPoint expectedLegacy(LayoutGeometry::WidgetKind kind, const LayoutGeometry::Place &p)
{
    const QRect screen = QGuiApplication::screens().isEmpty()
            ? QRect(0, 0, 1920, 1080)
            : QGuiApplication::screens().at(0)->geometry();
    const int margin = LayoutStore::loadSettings().safeMargin;
    return LayoutGeometry::resolveRect(p, screen, LayoutStore::storedSize(kind), margin).topLeft();
}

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

    static QColor iniColor(const char *key)
    {
        const QVariant v = IniManager::instance()->value(key);
        return v.canConvert<QColor>() ? v.value<QColor>() : QColor();
    }

private Q_SLOTS:
    void init();
    void cardSwitchDefaultsAndPersistence();
    void switchesBroadcastSignalsAndPersist();
    void switchesRestoreFromIniWithoutCrossTalk();
    void mouseClickOnSwitches();
    void defaultUiFieldsAndFallback();
    void existingUserConfigPreserved();
    void defaultColorSwatchesAndTransparencyLabels();
    void timeFormatFontAndSizeSignals();
    void timePositionColorAndTransparency();
    void cpuPositionSizeColorsAndTransparency();
    void memoryPositionSizeColorsAndTransparency();
    void networkPositionSizeColorsAndTransparency();
    void closeAndRejectBehavior();
    void layoutSummariesAndAdvancedToggle();
    void layoutEditorEntryCommitAndCancel();
    void compactNumericFieldsFitDigits();
    void audioCardDefaultsComputedAndSignals();
    void audioLayoutEntrySingleOpenAndRestore();
    void componentCardColorsAndSignals();
    void audioStatusHintOnOpen();
};

void TstOtherSetDialog::init()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();
}

void TstOtherSetDialog::cardSwitchDefaultsAndPersistence()
{
    OtherSetDialog dlg(nullptr, true);
    QVERIFY(checkBox(dlg, "checkBoxCardMode") == nullptr);

    struct Spec {
        const char *check;
        const char *row;
        const char *key;
    };
    const Spec specs[] = {
        { "checkBoxCardTime",    "bgRowTime",    "TimeDisplay/CardEnabled" },
        { "checkBoxCardCpu",     "bgRowCpu",     "CpuDisplay/CardEnabled" },
        { "checkBoxCardMemory",  "bgRowMemory",  "MemoryDisplay/CardEnabled" },
        { "checkBoxCardNetwork", "bgRowNetwork", "NetworkDisplay/CardEnabled" },
        { "checkBoxCardAudio",   "bgRowAudio",   "AudioDisplay/CardEnabled" },
    };

    // 默认全部关闭：五卡开关未勾选、五条背景色行隐藏、五键未写入
    for (const Spec &sp : specs) {
        QCheckBox *cb = checkBox(dlg, sp.check);
        QWidget *row = child<QWidget>(dlg, sp.row);
        QVERIFY2(cb != nullptr, sp.check);
        QVERIFY2(row != nullptr, sp.row);
        QVERIFY2(!cb->isChecked(), sp.check);
        QVERIFY2(row->isHidden(), sp.row);
        QVERIFY2(!IniManager::instance()->value(sp.key, false).toBool(), sp.key);
    }

    // 逐个开启：只写自己的键、只显示自己的背景色行，其余四卡保持关闭
    for (int i = 0; i < 5; ++i) {
        checkBox(dlg, specs[i].check)->click();
        QVERIFY(IniManager::instance()->value(specs[i].key, false).toBool());
        QVERIFY(!child<QWidget>(dlg, specs[i].row)->isHidden());
        for (int j = 0; j < 5; ++j) {
            if (i == j) continue;
            const bool earlier = j < i;
            QCOMPARE(checkBox(dlg, specs[j].check)->isChecked(), earlier);
            QCOMPARE(child<QWidget>(dlg, specs[j].row)->isHidden(), !earlier);
            QCOMPARE(IniManager::instance()->value(specs[j].key, false).toBool(), earlier);
        }
    }

    // 逐个关闭：只影响自己
    for (int i = 0; i < 5; ++i) {
        checkBox(dlg, specs[i].check)->click();
        QVERIFY(!IniManager::instance()->value(specs[i].key, true).toBool());
        QVERIFY(child<QWidget>(dlg, specs[i].row)->isHidden());
    }

    // 重开设置页回填：勾选与背景色行显隐保持，旧全局键不参与
    IniManager::instance()->setValue("TimeDisplay/CardEnabled", true);
    IniManager::instance()->setValue("AudioDisplay/CardEnabled", true);
    IniManager::instance()->setValue("MonitorStyle/CardEnabled", true);
    OtherSetDialog dlg2(nullptr, true);
    QVERIFY(checkBox(dlg2, "checkBoxCardTime")->isChecked());
    QVERIFY(checkBox(dlg2, "checkBoxCardAudio")->isChecked());
    QVERIFY(!child<QWidget>(dlg2, "bgRowTime")->isHidden());
    QVERIFY(!child<QWidget>(dlg2, "bgRowAudio")->isHidden());
    QVERIFY(!checkBox(dlg2, "checkBoxCardCpu")->isChecked());
    QVERIFY(child<QWidget>(dlg2, "bgRowCpu")->isHidden());
    QVERIFY(!IniManager::instance()->value("CpuDisplay/CardEnabled", false).toBool());
}

void TstOtherSetDialog::switchesBroadcastSignalsAndPersist()
{
    // main() 创建的 Application 就是 QCoreApplication::instance()，dApp 广播可被 QSignalSpy 捕获
    QVERIFY(qobject_cast<Application *>(QCoreApplication::instance()) != nullptr);

    OtherSetDialog dlg(nullptr, true);
    QSignalSpy timeSpy(dApp, &Application::setTimeVisible);
    QSignalSpy cpuSpy(dApp, &Application::setCpuVisible);
    QSignalSpy memSpy(dApp, &Application::setMemoryVisible);
    QSignalSpy netSpy(dApp, &Application::setNetworkVisible);
    QSignalSpy audioSpy(dApp, &Application::setAudioVisible);
    QVERIFY(timeSpy.isValid() && cpuSpy.isValid() && memSpy.isValid()
            && netSpy.isValid() && audioSpy.isValid());

    struct SwitchSpec {
        const char *widgetName;
        const char *iniKey;
        QSignalSpy *spy;
    };
    const SwitchSpec specs[] = {
        { "checkBoxTimeVisible",    "TimeDisplay/Visible",    &timeSpy },
        { "checkBoxCpuVisible",     "CpuDisplay/Visible",     &cpuSpy },
        { "checkBoxMemoryVisible",  "MemoryDisplay/Visible",  &memSpy },
        { "checkBoxNetworkVisible", "NetworkDisplay/Visible", &netSpy },
        { "checkBoxAudioVisible",   "AudioDisplay/Visible",   &audioSpy },
    };

    const auto totalSignals = [&]() {
        return timeSpy.count() + cpuSpy.count() + memSpy.count() + netSpy.count() + audioSpy.count();
    };

    for (const SwitchSpec &sp : specs) {
        QCheckBox *cb = checkBox(dlg, sp.widgetName);
        QVERIFY2(cb != nullptr, sp.widgetName);
        QVERIFY2(!cb->isChecked(), sp.widgetName);
        QCOMPARE(totalSignals(), 0);

        // 打开：ini 与对应 dApp 信号同步为 true，其他四路不误触发
        cb->click();
        QVERIFY2(cb->isChecked(), sp.widgetName);
        QVERIFY2(IniManager::instance()->value(sp.iniKey, false).toBool(), sp.iniKey);
        QCOMPARE(sp.spy->count(), 1);
        QCOMPARE(sp.spy->value(0).at(0).toBool(), true);
        QCOMPARE(totalSignals(), 1);
        sp.spy->clear();

        // 关闭：ini 与对应 dApp 信号同步为 false
        cb->click();
        QVERIFY2(!cb->isChecked(), sp.widgetName);
        QVERIFY2(!IniManager::instance()->value(sp.iniKey, true).toBool(), sp.iniKey);
        QCOMPARE(sp.spy->count(), 1);
        QCOMPARE(sp.spy->value(0).at(0).toBool(), false);
        QCOMPARE(totalSignals(), 1);
        sp.spy->clear();
    }
}

void TstOtherSetDialog::switchesRestoreFromIniWithoutCrossTalk()
{
    // 预置：时间/内存可见，CPU/网速隐藏；时间与音频开启卡片，其余关闭；旧全局键=true 应被忽略
    IniManager *ini = IniManager::instance();
    ini->setValue("TimeDisplay/Visible", true);
    ini->setValue("CpuDisplay/Visible", false);
    ini->setValue("MemoryDisplay/Visible", true);
    ini->setValue("NetworkDisplay/Visible", false);
    ini->setValue("TimeDisplay/CardEnabled", true);
    ini->setValue("AudioDisplay/CardEnabled", true);
    ini->setValue("MonitorStyle/CardEnabled", true);
    ini->sync();

    QSignalSpy timeCardSpy(dApp, &Application::setTimeCardEnabled);
    QSignalSpy cpuCardSpy(dApp, &Application::setCpuCardEnabled);
    QSignalSpy memCardSpy(dApp, &Application::setMemoryCardEnabled);
    QSignalSpy netCardSpy(dApp, &Application::setNetworkCardEnabled);
    QSignalSpy audioCardSpy(dApp, &Application::setAudioCardEnabled);

    OtherSetDialog dlg(nullptr, true);
    // 构造回填不得广播任何卡片开关信号，也不得改写 ini
    QCOMPARE(timeCardSpy.count(), 0);
    QCOMPARE(cpuCardSpy.count(), 0);
    QCOMPARE(memCardSpy.count(), 0);
    QCOMPARE(netCardSpy.count(), 0);
    QCOMPARE(audioCardSpy.count(), 0);
    QVERIFY(IniManager::instance()->value("TimeDisplay/CardEnabled", false).toBool());
    QVERIFY(IniManager::instance()->value("AudioDisplay/CardEnabled", false).toBool());
    QVERIFY(checkBox(dlg, "checkBoxCardTime")->isChecked());
    QVERIFY(!child<QWidget>(dlg, "bgRowTime")->isHidden());
    QVERIFY(checkBox(dlg, "checkBoxCardAudio")->isChecked());
    QVERIFY(!child<QWidget>(dlg, "bgRowAudio")->isHidden());
    QVERIFY(!checkBox(dlg, "checkBoxCardCpu")->isChecked());
    QVERIFY(child<QWidget>(dlg, "bgRowCpu")->isHidden());
    QVERIFY(!checkBox(dlg, "checkBoxCardMemory")->isChecked());
    QVERIFY(child<QWidget>(dlg, "bgRowMemory")->isHidden());
    QVERIFY(!checkBox(dlg, "checkBoxCardNetwork")->isChecked());
    QVERIFY(child<QWidget>(dlg, "bgRowNetwork")->isHidden());
    // 旧全局键不迁移：即使其为 true，其余三卡仍默认关闭
    QVERIFY(!IniManager::instance()->value("CpuDisplay/CardEnabled", false).toBool());

    QVERIFY(checkBox(dlg, "checkBoxTimeVisible")->isChecked());
    QVERIFY(!checkBox(dlg, "checkBoxCpuVisible")->isChecked());
    QVERIFY(checkBox(dlg, "checkBoxMemoryVisible")->isChecked());
    QVERIFY(!checkBox(dlg, "checkBoxNetworkVisible")->isChecked());

    // 切换 CPU 卡片开关：只广播 cpuCardSpy，只改 CPU 键与行，不动 Visible / 其它卡片
    QSignalSpy timeVisSpy(dApp, &Application::setTimeVisible);
    QSignalSpy memVisSpy(dApp, &Application::setMemoryVisible);
    checkBox(dlg, "checkBoxCardCpu")->click();
    QCOMPARE(cpuCardSpy.count(), 1);
    QCOMPARE(cpuCardSpy.value(0).at(0).toBool(), true);
    QCOMPARE(timeCardSpy.count(), 0);
    QCOMPARE(memCardSpy.count(), 0);
    QCOMPARE(netCardSpy.count(), 0);
    QCOMPARE(audioCardSpy.count(), 0);
    QCOMPARE(timeVisSpy.count(), 0);
    QCOMPARE(memVisSpy.count(), 0);
    QVERIFY(IniManager::instance()->value("CpuDisplay/CardEnabled", false).toBool());
    QVERIFY(!child<QWidget>(dlg, "bgRowCpu")->isHidden());
    QVERIFY(checkBox(dlg, "checkBoxCardTime")->isChecked());
    QVERIFY(checkBox(dlg, "checkBoxCardAudio")->isChecked());
    QVERIFY(!checkBox(dlg, "checkBoxCardMemory")->isChecked());

    // 切换 Visible 不影响卡片状态与开关
    checkBox(dlg, "checkBoxCpuVisible")->click();
    QVERIFY(IniManager::instance()->value("CpuDisplay/Visible", false).toBool());
    QVERIFY(checkBox(dlg, "checkBoxCardCpu")->isChecked());
    QVERIFY(IniManager::instance()->value("CpuDisplay/CardEnabled", false).toBool());
    QCOMPARE(cpuCardSpy.count(), 1);
}

void TstOtherSetDialog::mouseClickOnSwitches()
{
    // 走真实鼠标事件路径，验证开关可见、可点、不被遮挡，且信号/ini 正确联动
    OtherSetDialog dlg(nullptr, true);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));

    QSignalSpy timeCardSpy(dApp, &Application::setTimeCardEnabled);
    QSignalSpy timeSpy(dApp, &Application::setTimeVisible);
    QCheckBox *card = checkBox(dlg, "checkBoxCardTime");
    QCheckBox *time = checkBox(dlg, "checkBoxTimeVisible");
    QVERIFY(card != nullptr && time != nullptr);
    QVERIFY(card->isVisible() && card->isEnabled());
    QVERIFY(time->isVisible() && time->isEnabled());
    QVERIFY(child<QWidget>(dlg, "bgRowTime")->isHidden());

    QTest::mouseClick(card, Qt::LeftButton);
    QVERIFY(card->isChecked());
    QVERIFY(IniManager::instance()->value("TimeDisplay/CardEnabled", false).toBool());
    QVERIFY(!child<QWidget>(dlg, "bgRowTime")->isHidden());
    QCOMPARE(timeCardSpy.count(), 1);
    QCOMPARE(timeCardSpy.value(0).at(0).toBool(), true);

    QTest::mouseClick(card, Qt::LeftButton);
    QVERIFY(!card->isChecked());
    QVERIFY(!IniManager::instance()->value("TimeDisplay/CardEnabled", true).toBool());
    QVERIFY(child<QWidget>(dlg, "bgRowTime")->isHidden());
    QCOMPARE(timeCardSpy.count(), 2);

    QTest::mouseClick(time, Qt::LeftButton);
    QVERIFY(time->isChecked());
    QVERIFY(IniManager::instance()->value("TimeDisplay/Visible", false).toBool());
    QCOMPARE(timeSpy.count(), 1);
    QCOMPARE(timeSpy.value(0).at(0).toBool(), true);
    QCOMPARE(timeCardSpy.count(), 2);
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
    IniManager::instance()->setValue("MonitorStyle/CardEnabled", true); // 旧全局键应被忽略
    IniManager::instance()->setValue("TimeDisplay/CardEnabled", true);
    IniManager::instance()->sync();

    OtherSetDialog dlg(nullptr, true);
    QCOMPARE(child<QLineEdit>(dlg, "width_cpu")->text(), QStringLiteral("300"));
    QCOMPARE(child<QLineEdit>(dlg, "height_cpu")->text(), QStringLiteral("200"));
    QCOMPARE(child<QComboBox>(dlg, "comboBoxFormat")->currentText(), QStringLiteral("yyyy-MM-dd"));
    QCOMPARE(child<QLineEdit>(dlg, "fontSizeEdit")->text(), QStringLiteral("40"));
    QVERIFY(checkBox(dlg, "checkBoxCardTime")->isChecked());
    QVERIFY(!checkBox(dlg, "checkBoxCardCpu")->isChecked());
    QVERIFY(checkBox(dlg, "checkBoxCardMode") == nullptr);
}

void TstOtherSetDialog::defaultColorSwatchesAndTransparencyLabels()
{
    OtherSetDialog dlg(nullptr, true);
    const struct { const char *hex; const char *expected; } swatches[] = {
        { "hex_time",     "#F3F7FD" },
        { "hex_cpuColor", "#38BDF8" },
        { "hex_cpuFont",  "#F3F7FD" },
        { "hex_cpuBg",    "#0F1624" },
        { "hex_memColor", "#A78BFA" },
        { "hex_memFont",  "#F3F7FD" },
        { "hex_memBg",    "#0F1624" },
        { "hex_netUp",    "#34D399" },
        { "hex_netDown",  "#38BDF8" },
        { "hex_timeBg",   "#0F1624" },
        { "hex_netBg",    "#0F1624" },
        { "hex_audioBg",  "#0F1624" },
    };
    for (const auto &s : swatches) {
        QCOMPARE(child<QLabel>(dlg, s.hex)->text(), QString::fromLatin1(s.expected));
    }
    // 默认颜色 alpha=255，透明度标签为 100%
    QCOMPARE(child<QLabel>(dlg, "label_timeValue")->text(), QStringLiteral("100%"));
    QCOMPARE(child<QLabel>(dlg, "label_cpuValue")->text(), QStringLiteral("100%"));
    QCOMPARE(child<QLabel>(dlg, "label_memValue")->text(), QStringLiteral("100%"));
    QCOMPARE(child<QLabel>(dlg, "label_netValue")->text(), QStringLiteral("100%"));
}

void TstOtherSetDialog::timeFormatFontAndSizeSignals()
{
    OtherSetDialog dlg(nullptr, true);
    QSignalSpy fmtSpy(dApp, &Application::setTimeFormat);
    QSignalSpy fontSpy(dApp, &Application::setTimeFontFamily);
    QSignalSpy sizeSpy(dApp, &Application::setTimeFontPointSize);

    QComboBox *fmt = child<QComboBox>(dlg, "comboBoxFormat");
    QVERIFY(fmt != nullptr);
    fmt->setCurrentText(QStringLiteral("HH:mm"));
    QCOMPARE(IniManager::instance()->value("TimeDisplay/TimeFormat").toString(), QStringLiteral("HH:mm"));
    QCOMPARE(fmtSpy.count(), 1);
    QCOMPARE(fmtSpy.value(0).at(0).toString(), QStringLiteral("HH:mm"));
    // 切换格式会顺带刷新字号广播
    QVERIFY(sizeSpy.count() >= 1);

    QFontComboBox *font = child<QFontComboBox>(dlg, "fontComboBox");
    QVERIFY(font != nullptr);
    // 干净容器只装 DejaVu 字体时列表首项即 DejaVu Sans，setCurrentText 不会发
    // currentTextChanged；先切到另一字体，确保 ini 写入与信号广播路径被覆盖。
    if (font->currentText() == QStringLiteral("DejaVu Sans")) {
        QVERIFY(font->count() > 1);
        font->setCurrentText(font->itemText((font->currentIndex() + 1) % font->count()));
    }
    font->setCurrentText(QStringLiteral("DejaVu Sans"));
    QCOMPARE(IniManager::instance()->value("TimeDisplay/FontName").toString(), QStringLiteral("DejaVu Sans"));
    QVERIFY(fontSpy.count() >= 1);
    QCOMPARE(fontSpy.last().at(0).toString(), QStringLiteral("DejaVu Sans"));

    QLineEdit *fs = child<QLineEdit>(dlg, "fontSizeEdit");
    fs->setText(QStringLiteral("42"));
    emit fs->editingFinished();
    QCOMPARE(IniManager::instance()->value("TimeDisplay/FontSize").toInt(), 42);
    QCOMPARE(sizeSpy.last().at(0).toInt(), 42);
}

void TstOtherSetDialog::timePositionColorAndTransparency()
{
    OtherSetDialog dlg(nullptr, true);
    QSignalSpy layoutSpy(dApp, &Application::layoutChanged);
    QSignalSpy colorSpy(dApp, &Application::setTimeFontColor);

    QLineEdit *x = child<QLineEdit>(dlg, "x");
    QLineEdit *y = child<QLineEdit>(dlg, "y");
    // 默认锚点右下，偏移字段回填 50 / 100
    QCOMPARE(x->text(), QStringLiteral("50"));
    QCOMPARE(y->text(), QStringLiteral("100"));
    QCOMPARE(child<QLabel>(dlg, "timeSummary")->text(), QStringLiteral("右下 · 距右 50 · 距底 100"));

    x->setText(QStringLiteral("120"));
    emit x->editingFinished();
    QCOMPARE(IniManager::instance()->value("TimeDisplay/OffsetX").toInt(), 120);
    QCOMPARE(IniManager::instance()->value("TimeDisplay/Anchor").toString(), QStringLiteral("br"));
    QCOMPARE(IniManager::instance()->value("TimeDisplay/X").toInt(),
             expectedLegacy(LayoutGeometry::WidgetKind::Time,
                            LayoutGeometry::Place{ LayoutGeometry::Anchor::BottomRight, 120, 100 }).x());
    QCOMPARE(layoutSpy.count(), 1);
    QCOMPARE(child<QLabel>(dlg, "timeSummary")->text(), QStringLiteral("右下 · 距右 120 · 距底 100"));

    y->setText(QStringLiteral("80"));
    emit y->editingFinished();
    QCOMPARE(IniManager::instance()->value("TimeDisplay/OffsetY").toInt(), 80);
    QCOMPARE(IniManager::instance()->value("TimeDisplay/Y").toInt(),
             expectedLegacy(LayoutGeometry::WidgetKind::Time,
                            LayoutGeometry::Place{ LayoutGeometry::Anchor::BottomRight, 120, 80 }).y());
    QCOMPARE(layoutSpy.count(), 2);
    QCOMPARE(child<QLabel>(dlg, "timeSummary")->text(), QStringLiteral("右下 · 距右 120 · 距底 80"));

    QSlider *slider = child<QSlider>(dlg, "trSlider");
    slider->setValue(128);
    QCOMPARE(child<QLabel>(dlg, "label_timeValue")->text(), QStringLiteral("50%"));
    emit slider->sliderReleased();
    QCOMPARE(iniColor("TimeDisplay/Color").alpha(), 128);
    QCOMPARE(iniColor("TimeDisplay/Color").red(), 243);
    QCOMPARE(iniColor("TimeDisplay/Color").green(), 247);
    QCOMPARE(iniColor("TimeDisplay/Color").blue(), 253);
    QCOMPARE(colorSpy.count(), 1);
    QCOMPARE(colorSpy.value(0).at(0).value<QColor>().alpha(), 128);

    // 颜色按钮沿用当前 ini 颜色并套用滑块 alpha
    child<QPushButton>(dlg, "selectBtn")->click();
    QCOMPARE(colorSpy.count(), 2);
    QCOMPARE(iniColor("TimeDisplay/Color").alpha(), 128);
    QCOMPARE(child<QLabel>(dlg, "hex_time")->text(), QStringLiteral("#F3F7FD"));
}

void TstOtherSetDialog::cpuPositionSizeColorsAndTransparency()
{
    OtherSetDialog dlg(nullptr, true);
    QSignalSpy sizeSpy(dApp, &Application::setCpuSize);
    QSignalSpy accentSpy(dApp, &Application::setCpuColor);
    QSignalSpy fontSpy(dApp, &Application::setCpuFontColor);
    QSignalSpy bgSpy(dApp, &Application::setCpuBackgroundColor);

    QLineEdit *x = child<QLineEdit>(dlg, "x_cpu");
    QLineEdit *y = child<QLineEdit>(dlg, "y_cpu");
    // 默认锚点左上，偏移 40 / 40
    QCOMPARE(x->text(), QStringLiteral("40"));
    QCOMPARE(y->text(), QStringLiteral("40"));
    x->setText(QStringLiteral("100"));
    emit x->editingFinished();
    y->setText(QStringLiteral("60"));
    emit y->editingFinished();
    QCOMPARE(IniManager::instance()->value("CpuDisplay/Anchor").toString(), QStringLiteral("tl"));
    QCOMPARE(IniManager::instance()->value("CpuDisplay/OffsetX").toInt(), 100);
    QCOMPARE(IniManager::instance()->value("CpuDisplay/OffsetY").toInt(), 60);
    QCOMPARE(IniManager::instance()->value("CpuDisplay/X").toInt(), 100);
    QCOMPARE(IniManager::instance()->value("CpuDisplay/Y").toInt(), 60);

    QLineEdit *w = child<QLineEdit>(dlg, "width_cpu");
    QLineEdit *h = child<QLineEdit>(dlg, "height_cpu");
    w->setText(QStringLiteral("260"));
    emit w->editingFinished();
    h->setText(QStringLiteral("180"));
    emit h->editingFinished();
    QCOMPARE(IniManager::instance()->value("CpuDisplay/Width").toInt(), 260);
    QCOMPARE(IniManager::instance()->value("CpuDisplay/Height").toInt(), 180);
    QCOMPARE(sizeSpy.count(), 2);
    QCOMPARE(sizeSpy.last().at(0).toInt(), 260);
    QCOMPARE(sizeSpy.last().at(1).toInt(), 180);

    QSlider *slider = child<QSlider>(dlg, "trSlider_cpu");
    slider->setValue(180);
    QCOMPARE(child<QLabel>(dlg, "label_cpuValue")->text(), QStringLiteral("71%"));
    emit slider->sliderReleased();
    QCOMPARE(iniColor("CpuDisplay/Color").alpha(), 180);
    QCOMPARE(accentSpy.count(), 1);

    child<QPushButton>(dlg, "selectBtn_cpu")->click();
    QCOMPARE(accentSpy.count(), 2);
    QCOMPARE(iniColor("CpuDisplay/Color").alpha(), 180);
    QCOMPARE(child<QLabel>(dlg, "hex_cpuColor")->text(), QStringLiteral("#38BDF8"));

    child<QPushButton>(dlg, "selectBtn_cpu_2")->click();
    QCOMPARE(fontSpy.count(), 1);
    QCOMPARE(iniColor("CpuDisplay/Color_Font"), QColor(243, 247, 253));
    QCOMPARE(child<QLabel>(dlg, "hex_cpuFont")->text(), QStringLiteral("#F3F7FD"));

    child<QPushButton>(dlg, "selectBtn_cpu_3")->click();
    QCOMPARE(bgSpy.count(), 1);
    QCOMPARE(iniColor("CpuDisplay/Color_Background"), QColor(15, 22, 36, 170));
    QCOMPARE(child<QLabel>(dlg, "hex_cpuBg")->text(), QStringLiteral("#0F1624"));
}

void TstOtherSetDialog::memoryPositionSizeColorsAndTransparency()
{
    OtherSetDialog dlg(nullptr, true);
    QSignalSpy sizeSpy(dApp, &Application::setMemorySize);
    QSignalSpy accentSpy(dApp, &Application::setMemoryColor);
    QSignalSpy fontSpy(dApp, &Application::setMemoryFontColor);
    QSignalSpy bgSpy(dApp, &Application::setMemoryBackgroundColor);

    QLineEdit *x = child<QLineEdit>(dlg, "x_memory");
    QLineEdit *y = child<QLineEdit>(dlg, "y_memory");
    // 默认锚点左上，偏移 40 / 300
    QCOMPARE(x->text(), QStringLiteral("40"));
    QCOMPARE(y->text(), QStringLiteral("300"));
    x->setText(QStringLiteral("120"));
    emit x->editingFinished();
    y->setText(QStringLiteral("160"));
    emit y->editingFinished();
    QCOMPARE(IniManager::instance()->value("MemoryDisplay/Anchor").toString(), QStringLiteral("tl"));
    QCOMPARE(IniManager::instance()->value("MemoryDisplay/OffsetX").toInt(), 120);
    QCOMPARE(IniManager::instance()->value("MemoryDisplay/OffsetY").toInt(), 160);
    QCOMPARE(IniManager::instance()->value("MemoryDisplay/X").toInt(), 120);
    QCOMPARE(IniManager::instance()->value("MemoryDisplay/Y").toInt(), 160);

    QLineEdit *w = child<QLineEdit>(dlg, "width_memory");
    QLineEdit *h = child<QLineEdit>(dlg, "height_memory");
    w->setText(QStringLiteral("250"));
    emit w->editingFinished();
    h->setText(QStringLiteral("150"));
    emit h->editingFinished();
    QCOMPARE(IniManager::instance()->value("MemoryDisplay/Width").toInt(), 250);
    QCOMPARE(IniManager::instance()->value("MemoryDisplay/Height").toInt(), 150);
    QCOMPARE(sizeSpy.count(), 2);
    QCOMPARE(sizeSpy.last().at(1).toInt(), 150);

    QSlider *slider = child<QSlider>(dlg, "trSlider_memory");
    slider->setValue(200);
    QCOMPARE(child<QLabel>(dlg, "label_memValue")->text(), QStringLiteral("78%"));
    emit slider->sliderReleased();
    QCOMPARE(iniColor("MemoryDisplay/Color").alpha(), 200);
    QCOMPARE(accentSpy.count(), 1);

    child<QPushButton>(dlg, "selectBtn_memory")->click();
    QCOMPARE(accentSpy.count(), 2);
    QCOMPARE(iniColor("MemoryDisplay/Color").alpha(), 200);
    QCOMPARE(child<QLabel>(dlg, "hex_memColor")->text(), QStringLiteral("#A78BFA"));

    child<QPushButton>(dlg, "selectBtn_memory_2")->click();
    QCOMPARE(fontSpy.count(), 1);
    QCOMPARE(iniColor("MemoryDisplay/Color_Font"), QColor(243, 247, 253));

    child<QPushButton>(dlg, "selectBtn_memory_3")->click();
    QCOMPARE(bgSpy.count(), 1);
    QCOMPARE(iniColor("MemoryDisplay/Color_Background"), QColor(15, 22, 36, 170));
}

void TstOtherSetDialog::networkPositionSizeColorsAndTransparency()
{
    OtherSetDialog dlg(nullptr, true);
    QSignalSpy sizeSpy(dApp, &Application::setNetworkSize);
    QSignalSpy upSpy(dApp, &Application::setNetworkUpFontColor);
    QSignalSpy downSpy(dApp, &Application::setNetworkDownFontColor);

    QLineEdit *x = child<QLineEdit>(dlg, "x_network");
    QLineEdit *y = child<QLineEdit>(dlg, "y_network");
    // 默认锚点右下，偏移 50 / 220
    QCOMPARE(x->text(), QStringLiteral("50"));
    QCOMPARE(y->text(), QStringLiteral("220"));
    x->setText(QStringLiteral("120"));
    emit x->editingFinished();
    y->setText(QStringLiteral("320"));
    emit y->editingFinished();
    const LayoutGeometry::Place np{ LayoutGeometry::Anchor::BottomRight, 120, 320 };
    QCOMPARE(IniManager::instance()->value("NetworkDisplay/Anchor").toString(), QStringLiteral("br"));
    QCOMPARE(IniManager::instance()->value("NetworkDisplay/OffsetX").toInt(), 120);
    QCOMPARE(IniManager::instance()->value("NetworkDisplay/OffsetY").toInt(), 320);
    QCOMPARE(IniManager::instance()->value("NetworkDisplay/X").toInt(),
             expectedLegacy(LayoutGeometry::WidgetKind::Network, np).x());
    QCOMPARE(IniManager::instance()->value("NetworkDisplay/Y").toInt(),
             expectedLegacy(LayoutGeometry::WidgetKind::Network, np).y());

    QLineEdit *w = child<QLineEdit>(dlg, "width_network");
    QLineEdit *h = child<QLineEdit>(dlg, "height_network");
    w->setText(QStringLiteral("480"));
    emit w->editingFinished();
    h->setText(QStringLiteral("120"));
    emit h->editingFinished();
    QCOMPARE(IniManager::instance()->value("NetworkDisplay/Width").toInt(), 480);
    QCOMPARE(IniManager::instance()->value("NetworkDisplay/Height").toInt(), 120);
    QCOMPARE(sizeSpy.count(), 2);
    QCOMPARE(sizeSpy.last().at(0).toInt(), 480);

    QSlider *slider = child<QSlider>(dlg, "trSlider_network");
    slider->setValue(90);
    QCOMPARE(child<QLabel>(dlg, "label_netValue")->text(), QStringLiteral("35%"));
    emit slider->sliderReleased();
    // 网络滑块同时作用于上行与下行颜色
    QCOMPARE(iniColor("NetworkDisplay/Color_Up").alpha(), 90);
    QCOMPARE(iniColor("NetworkDisplay/Color_Down").alpha(), 90);
    QCOMPARE(upSpy.count(), 1);
    QCOMPARE(downSpy.count(), 1);

    child<QPushButton>(dlg, "selectBtn_networkUp")->click();
    QCOMPARE(upSpy.count(), 2);
    QCOMPARE(downSpy.count(), 1);
    QCOMPARE(iniColor("NetworkDisplay/Color_Up").alpha(), 90);
    QCOMPARE(child<QLabel>(dlg, "hex_netUp")->text(), QStringLiteral("#34D399"));

    child<QPushButton>(dlg, "selectBtn_networkDown")->click();
    QCOMPARE(downSpy.count(), 2);
    QCOMPARE(iniColor("NetworkDisplay/Color_Down").alpha(), 90);
    QCOMPARE(child<QLabel>(dlg, "hex_netDown")->text(), QStringLiteral("#38BDF8"));
}

void TstOtherSetDialog::closeAndRejectBehavior()
{
    OtherSetDialog dlg(nullptr, true);
    QSignalSpy backSpy(&dlg, &OtherSetDialog::backRequested);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    child<QPushButton>(dlg, "closeBtn")->click();
    QCOMPARE(backSpy.count(), 1);
    QVERIFY(dlg.isVisible()); // 嵌入模式只请求返回，不隐藏自己

    // Esc 触发 QDialog::reject()，嵌入模式应转为 backRequested
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QTest::keyClick(&dlg, Qt::Key_Escape);
    QCOMPARE(backSpy.count(), 2);
    QVERIFY(dlg.isVisible());

    OtherSetDialog standalone(nullptr, false);
    QSignalSpy standaloneBack(&standalone, &OtherSetDialog::backRequested);
    standalone.show();
    QVERIFY(QTest::qWaitForWindowExposed(&standalone));
    QTest::keyClick(&standalone, Qt::Key_Escape);
    QCOMPARE(standaloneBack.count(), 0);
    QVERIFY(!standalone.isVisible());
}

void TstOtherSetDialog::layoutSummariesAndAdvancedToggle()
{
    OtherSetDialog dlg(nullptr, true);
    QLabel *timeSummary = child<QLabel>(dlg, "timeSummary");
    QLabel *cpuSummary = child<QLabel>(dlg, "cpuSummary");
    QLabel *netSummary = child<QLabel>(dlg, "netSummary");
    QLabel *memSummary = child<QLabel>(dlg, "memSummary");
    QVERIFY(timeSummary && cpuSummary && netSummary && memSummary);
    QCOMPARE(timeSummary->text(), QStringLiteral("右下 · 距右 50 · 距底 100"));
    QCOMPARE(cpuSummary->text(), QStringLiteral("左上 · 距左 40 · 距上 40"));
    QCOMPARE(netSummary->text(), QStringLiteral("右下 · 距右 50 · 距底 220"));
    QCOMPARE(memSummary->text(), QStringLiteral("左上 · 距左 40 · 距上 300"));

    // 旧 X/Y 输入框默认收起为"高级：手动输入偏移"
    QLineEdit *x = child<QLineEdit>(dlg, "x");
    QLineEdit *y = child<QLineEdit>(dlg, "y");
    QVERIFY(x->isHidden());
    QVERIFY(y->isHidden());
    QPushButton *advTime = child<QPushButton>(dlg, "btnAdvTime");
    QVERIFY(advTime);
    QVERIFY(!advTime->isChecked());
    advTime->click();
    QVERIFY(!x->isHidden());
    QVERIFY(!y->isHidden());
    advTime->click();
    QVERIFY(x->isHidden());

    // 卡片尺寸字段不属于高级偏移区，始终可见
    QVERIFY(!child<QLineEdit>(dlg, "width_cpu")->isHidden());
    QVERIFY(child<QLineEdit>(dlg, "x_cpu")->isHidden());

    // 已保存锚点配置的摘要回填
    IniManager::instance()->setValue("TimeDisplay/Anchor", "tc");
    IniManager::instance()->setValue("TimeDisplay/OffsetX", 12);
    IniManager::instance()->setValue("TimeDisplay/OffsetY", 30);
    OtherSetDialog dlg2(nullptr, true);
    QCOMPARE(child<QLabel>(dlg2, "timeSummary")->text(), QStringLiteral("上中 · 水平居中 +12 · 距上 30"));
    QCOMPARE(child<QLineEdit>(dlg2, "x")->text(), QStringLiteral("12"));
    QCOMPARE(child<QLineEdit>(dlg2, "y")->text(), QStringLiteral("30"));
}

void TstOtherSetDialog::layoutEditorEntryCommitAndCancel()
{
    OtherSetDialog dlg(nullptr, true);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));

    QLabel *timeSummary = child<QLabel>(dlg, "timeSummary");
    QCheckBox *timeVisible = child<QCheckBox>(dlg, "checkBoxTimeVisible");
    QVERIFY(timeSummary && timeVisible);
    QSignalSpy layoutSpy(dApp, &Application::layoutChanged);

    // 从卡片「调整位置」进入：页内替换内容，其他控件隐藏，默认选中该控件
    child<QPushButton>(dlg, "btnTimeLayout")->click();
    LayoutEditorWidget *editor = dlg.findChild<LayoutEditorWidget *>("layoutEditorWidget");
    QVERIFY(editor);
    QVERIFY(!editor->isHidden());
    QVERIFY(!timeVisible->isVisible());
    QCOMPARE(editor->selectedWidget(), LayoutGeometry::WidgetKind::Time);

    // 点九宫格左上锚点：保持当前矩形不动，重算偏移
    const QRect before = editor->rectFor(LayoutGeometry::WidgetKind::Time);
    child<QPushButton>(*editor, "layoutAnchorBtn0")->click();
    QCOMPARE(editor->place(LayoutGeometry::WidgetKind::Time).anchor, LayoutGeometry::Anchor::TopLeft);
    QCOMPARE(editor->rectFor(LayoutGeometry::WidgetKind::Time), before);

    // 完成：写入配置、隐藏编辑器、恢复内容区并刷新摘要
    child<QPushButton>(*editor, "layoutOkBtn")->click();
    QVERIFY(editor->isHidden());
    QVERIFY(timeVisible->isVisible());
    QCOMPARE(IniManager::instance()->value("TimeDisplay/Anchor").toString(), QStringLiteral("tl"));
    QCOMPARE(IniManager::instance()->value("Layout/Version").toInt(), 2);
    QCOMPARE(layoutSpy.count(), 1);
    QVERIFY(timeSummary->text().startsWith(QStringLiteral("左上 · 距左")));

    // 从页头「调整桌面布局」再次进入，改锚点后取消：不写配置
    child<QPushButton>(dlg, "btnLayoutEditor")->click();
    QVERIFY(!editor->isHidden());
    child<QPushButton>(*editor, "layoutAnchorBtn8")->click(); // 右下
    child<QPushButton>(*editor, "layoutCancelBtn")->click();
    QVERIFY(editor->isHidden());
    QVERIFY(timeVisible->isVisible());
    QCOMPARE(IniManager::instance()->value("TimeDisplay/Anchor").toString(), QStringLiteral("tl"));
    QCOMPARE(layoutSpy.count(), 1);
    QVERIFY(timeSummary->text().startsWith(QStringLiteral("左上 · 距左")));
}


void TstOtherSetDialog::compactNumericFieldsFitDigits()
{
    // 复现真实主题样式（全局 QLineEdit padding 较大，紧凑框需 role="compact" 收紧）
    QFile qss(QStringLiteral(OTHERSET_QSS_PATH));
    QVERIFY2(qss.open(QIODevice::ReadOnly), qPrintable(qss.errorString()));
    const QString oldSheet = qApp->styleSheet();
    qApp->setStyleSheet(QString::fromUtf8(qss.readAll()));

    OtherSetDialog dlg(nullptr, true);
    const QStringList names = {
        QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("fontSizeEdit"),
        QStringLiteral("x_cpu"), QStringLiteral("y_cpu"),
        QStringLiteral("width_cpu"), QStringLiteral("height_cpu"),
        QStringLiteral("x_network"), QStringLiteral("y_network"),
        QStringLiteral("width_network"), QStringLiteral("height_network"),
        QStringLiteral("x_memory"), QStringLiteral("y_memory"),
        QStringLiteral("width_memory"), QStringLiteral("height_memory"),
        QStringLiteral("x_audio"), QStringLiteral("y_audio"),
        QStringLiteral("width_audio"), QStringLiteral("height_audio")
    };
    for (const QString &name : names) {
        QLineEdit *edit = child<QLineEdit>(dlg, name.toUtf8().constData());
        QVERIFY2(edit != nullptr, qPrintable(name));
        QCOMPARE(edit->property("role").toString(), QStringLiteral("compact"));
        QVERIFY2(edit->width() >= 68, qPrintable(name));
        QVERIFY2(edit->height() <= 36, qPrintable(name));

        // 4~5 位数字（如 1920、-1000）在真实文本区内应完整可见
        QStyleOptionFrame opt;
        opt.initFrom(edit);
        const int textWidth = edit->style()->subElementRect(QStyle::SE_LineEditContents, &opt, edit).width();
        const int needed = edit->fontMetrics().horizontalAdvance(QStringLiteral("1920"));
        QVERIFY2(textWidth >= needed + 2, qPrintable(name + QStringLiteral(" textWidth=%1 needed=%2")
                                                     .arg(textWidth).arg(needed)));
    }

    qApp->setStyleSheet(oldSheet);
}

void TstOtherSetDialog::audioCardDefaultsComputedAndSignals()
{
    OtherSetDialog dlg(nullptr, true);
    QVERIFY(child<QFrame>(dlg, "cardAudio") != nullptr);
    QCheckBox *vis = child<QCheckBox>(dlg, "checkBoxAudioVisible");
    QComboBox *style = child<QComboBox>(dlg, "comboBoxAudioStyle");
    QComboBox *palette = child<QComboBox>(dlg, "comboBoxAudioPalette");
    QComboBox *smooth = child<QComboBox>(dlg, "comboBoxAudioSmooth");
    QSpinBox *cols = child<QSpinBox>(dlg, "spinAudioColumns");
    QSlider *sens = child<QSlider>(dlg, "trSlider_audioSensitivity");
    QSlider *opacity = child<QSlider>(dlg, "trSlider_audio");
    QLabel *barInfo = child<QLabel>(dlg, "label_audioBarInfo");
    QVERIFY(vis && style && palette && smooth && cols && sens && opacity && barInfo);

    // 默认值：样式频谱柱 / 霓虹 / 标准 / 48 段 / 150% / 100% / 560×160 / 下中距底 48
    QVERIFY(!vis->isChecked());
    QCOMPARE(style->count(), 4);
    QCOMPARE(style->currentIndex(), 0);
    QCOMPARE(palette->count(), 5);
    QCOMPARE(palette->currentIndex(), 0);
    QCOMPARE(smooth->count(), 3);
    QCOMPARE(smooth->currentIndex(), 1);
    QCOMPARE(cols->minimum(), 16);
    QCOMPARE(cols->maximum(), 96);
    QCOMPARE(cols->value(), 48);
    QCOMPARE(sens->minimum(), 50);
    QCOMPARE(sens->maximum(), 300);
    QCOMPARE(sens->value(), 150);
    QCOMPARE(child<QLabel>(dlg, "label_audioSensValue")->text(), QStringLiteral("150%"));
    QCOMPARE(opacity->value(), 100);
    QCOMPARE(child<QLabel>(dlg, "label_audioValue")->text(), QStringLiteral("100%"));
    QCOMPARE(child<QLineEdit>(dlg, "width_audio")->text(), QStringLiteral("560"));
    QCOMPARE(child<QLineEdit>(dlg, "height_audio")->text(), QStringLiteral("160"));
    QCOMPARE(child<QLabel>(dlg, "audioSummary")->text(),
             QStringLiteral("下中 · 水平居中 · 距底 48"));
    // 不存在固定柱宽输入控件
    QVERIFY(child<QSpinBox>(dlg, "spinAudioBarWidth") == nullptr);
    // 516 / 48 → 单柱约 7.74px
    QCOMPARE(barInfo->text(), QStringLiteral("自适应 · 单柱约 7.7px"));
    QVERIFY(child<QWidget>(dlg, "audioCustomBox")->isHidden());
    QVERIFY(child<QWidget>(dlg, "audioAdvPos")->isHidden());
    // 状态提示位复用底部说明：正常时不隐藏，显示默认说明文案
    QVERIFY(!child<QLabel>(dlg, "audioStatusHint")->isHidden());
    QVERIFY(child<QLabel>(dlg, "audioStatusHint")->text().contains(QStringLiteral("仅采集系统音频输出")));

    QSignalSpy visSpy(dApp, &Application::setAudioVisible);
    QSignalSpy styleSpy(dApp, &Application::setAudioStyle);
    QSignalSpy paletteSpy(dApp, &Application::setAudioPalette);
    QSignalSpy colsSpy(dApp, &Application::setAudioColumns);
    QSignalSpy sensSpy(dApp, &Application::setAudioSensitivity);
    QSignalSpy smoothSpy(dApp, &Application::setAudioSmooth);
    QSignalSpy opacitySpy(dApp, &Application::setAudioOpacity);
    QSignalSpy sizeSpy(dApp, &Application::setAudioSize);
    QSignalSpy colorSpy(dApp, &Application::setAudioCustomColors);

    vis->click();
    QVERIFY(vis->isChecked());
    QCOMPARE(visSpy.count(), 1);
    QCOMPARE(visSpy.last().at(0).toBool(), true);
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Visible").toBool(), true);

    // 样式切换：波浪 / 环形 / 镜像 的只读提示按样式自适应
    style->setCurrentIndex(2);
    QCOMPARE(styleSpy.count(), 1);
    QCOMPARE(styleSpy.last().at(0).toInt(), 2);
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Style").toString(), QStringLiteral("wave"));
    QCOMPARE(barInfo->text(), QStringLiteral("自适应 · 线宽约 3.5px"));

    style->setCurrentIndex(3);
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Style").toString(), QStringLiteral("ring"));
    QCOMPARE(barInfo->text(), QStringLiteral("自适应 · 径向线宽约 1.8px · 方形尺寸更佳"));

    // 方形尺寸不再追加「方形尺寸更佳」提示
    QLineEdit *wEdit = child<QLineEdit>(dlg, "width_audio");
    QLineEdit *hEdit = child<QLineEdit>(dlg, "height_audio");
    wEdit->setText(QStringLiteral("200"));
    emit wEdit->editingFinished();
    hEdit->setText(QStringLiteral("200"));
    emit hEdit->editingFinished();
    QCOMPARE(barInfo->text(), QStringLiteral("自适应 · 径向线宽约 2.2px"));
    wEdit->setText(QStringLiteral("560"));
    emit wEdit->editingFinished();
    hEdit->setText(QStringLiteral("160"));
    emit hEdit->editingFinished();
    QCOMPARE(barInfo->text(), QStringLiteral("自适应 · 径向线宽约 1.8px · 方形尺寸更佳"));

    style->setCurrentIndex(1);
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Style").toString(), QStringLiteral("mirror"));
    QCOMPARE(barInfo->text(), QStringLiteral("自适应 · 单柱约 7.7px"));

    // 频段变化即时重排：24 段 → 21.5 槽宽，间距钳到 4，单柱 17.5px
    cols->setValue(24);
    QCOMPARE(colsSpy.count(), 1);
    QCOMPARE(colsSpy.last().at(0).toInt(), 24);
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Columns").toInt(), 24);
    QCOMPARE(barInfo->text(), QStringLiteral("自适应 · 单柱约 17.5px"));
    cols->setValue(48);
    QCOMPARE(barInfo->text(), QStringLiteral("自适应 · 单柱约 7.7px"));

    // 灵敏度 / 平滑 / 透明度
    sens->setValue(220);
    QCOMPARE(sensSpy.count(), 1);
    QCOMPARE(sensSpy.last().at(0).toDouble(), 220.0);
    QCOMPARE(child<QLabel>(dlg, "label_audioSensValue")->text(), QStringLiteral("220%"));
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Sensitivity").toInt(), 220);

    smooth->setCurrentIndex(2);
    QCOMPARE(smoothSpy.count(), 1);
    QCOMPARE(smoothSpy.last().at(0).toInt(), 2);
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Smooth").toString(), QStringLiteral("sharp"));

    opacity->setValue(60);
    QCOMPARE(opacitySpy.count(), 1);
    QCOMPARE(opacitySpy.last().at(0).toInt(), 60);
    QCOMPARE(child<QLabel>(dlg, "label_audioValue")->text(), QStringLiteral("60%"));
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Opacity").toInt(), 60);

    // 尺寸：合法值写入并重算提示；过小值钳制到 200
    // 上方环形样式校验阶段已改过尺寸，先清空计数再核对本次两次广播
    sizeSpy.clear();
    QLineEdit *w = child<QLineEdit>(dlg, "width_audio");
    QLineEdit *h = child<QLineEdit>(dlg, "height_audio");
    w->setText(QStringLiteral("800"));
    emit w->editingFinished();
    h->setText(QStringLiteral("200"));
    emit h->editingFinished();
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Width").toInt(), 800);
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Height").toInt(), 200);
    QCOMPARE(sizeSpy.count(), 2);
    QCOMPARE(sizeSpy.last().at(0).toInt(), 800);
    QCOMPARE(sizeSpy.last().at(1).toInt(), 200);
    // 800-44=756 / 48 → 槽 15.75，间距钳 4 → 单柱 11.75 → 11.8px
    QCOMPARE(barInfo->text(), QStringLiteral("自适应 · 单柱约 11.8px"));

    w->setText(QStringLiteral("50"));
    emit w->editingFinished();
    QCOMPARE(w->text(), QStringLiteral("200"));
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Width").toInt(), 200);
    h->setText(QStringLiteral("99999"));
    emit h->editingFinished();
    QCOMPARE(h->text(), QStringLiteral("600"));
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Height").toInt(), 600);

    // 配色自定义：显示自定义色块行，选色广播两项颜色
    palette->setCurrentIndex(4);
    QCOMPARE(paletteSpy.count(), 1);
    QCOMPARE(paletteSpy.last().at(0).toInt(), 4);
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Palette").toString(), QStringLiteral("custom"));
    QVERIFY(!child<QWidget>(dlg, "audioCustomBox")->isHidden());
    QVERIFY(child<QLabel>(dlg, "sw_audio")->styleSheet().contains(QStringLiteral("qlineargradient")));

    child<QPushButton>(dlg, "selectBtn_audioA")->click();
    QCOMPARE(colorSpy.count(), 1);
    child<QPushButton>(dlg, "selectBtn_audioB")->click();
    QCOMPARE(colorSpy.count(), 2);
    QCOMPARE(colorSpy.last().at(0).value<QColor>(), QColor(0x22, 0xd3, 0xee));
    QCOMPARE(colorSpy.last().at(1).value<QColor>(), QColor(0xf4, 0x72, 0xb6));

    // 高级偏移入口
    child<QPushButton>(dlg, "btnAdvAudio")->click();
    QVERIFY(!child<QWidget>(dlg, "audioAdvPos")->isHidden());
    QLineEdit *ax = child<QLineEdit>(dlg, "x_audio");
    QLineEdit *ay = child<QLineEdit>(dlg, "y_audio");
    QCOMPARE(ax->text(), QStringLiteral("0"));
    QCOMPARE(ay->text(), QStringLiteral("48"));
    ax->setText(QStringLiteral("60"));
    emit ax->editingFinished();
    QCOMPARE(IniManager::instance()->value("AudioDisplay/OffsetX").toInt(), 60);
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Anchor").toString(), QStringLiteral("bc"));

    // 采集状态提示：异常替换默认说明，空串恢复默认说明（均不隐藏，不额外占行）
    Q_EMIT dApp->audioStatusChanged(QStringLiteral("未检测到音频输出 · 等待 PulseAudio / PipeWire"));
    QVERIFY(!child<QLabel>(dlg, "audioStatusHint")->isHidden());
    QCOMPARE(child<QLabel>(dlg, "audioStatusHint")->text(),
             QStringLiteral("未检测到音频输出 · 等待 PulseAudio / PipeWire"));
    Q_EMIT dApp->audioStatusChanged(QString());
    QVERIFY(!child<QLabel>(dlg, "audioStatusHint")->isHidden());
    QVERIFY(child<QLabel>(dlg, "audioStatusHint")->text().contains(QStringLiteral("仅采集系统音频输出")));

    // 重新打开：从 ini 回填已保存配置
    OtherSetDialog dlg2(nullptr, true);
    QVERIFY(child<QCheckBox>(dlg2, "checkBoxAudioVisible")->isChecked());
    QCOMPARE(child<QComboBox>(dlg2, "comboBoxAudioStyle")->currentIndex(), 1);
    QCOMPARE(child<QComboBox>(dlg2, "comboBoxAudioPalette")->currentIndex(), 4);
    QCOMPARE(child<QComboBox>(dlg2, "comboBoxAudioSmooth")->currentIndex(), 2);
    QCOMPARE(child<QSpinBox>(dlg2, "spinAudioColumns")->value(), 48);
    QCOMPARE(child<QSlider>(dlg2, "trSlider_audioSensitivity")->value(), 220);
    QCOMPARE(child<QSlider>(dlg2, "trSlider_audio")->value(), 60);
    QCOMPARE(child<QLineEdit>(dlg2, "width_audio")->text(), QStringLiteral("200"));
    QCOMPARE(child<QLineEdit>(dlg2, "height_audio")->text(), QStringLiteral("600"));
    QVERIFY(!child<QWidget>(dlg2, "audioCustomBox")->isHidden());
}

void TstOtherSetDialog::audioLayoutEntrySingleOpenAndRestore()
{
    OtherSetDialog dlg(nullptr, true);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));

    QCheckBox *audioVisible = child<QCheckBox>(dlg, "checkBoxAudioVisible");
    QLabel *audioSummary = child<QLabel>(dlg, "audioSummary");
    QPushButton *entry = child<QPushButton>(dlg, "btnAudioLayout");
    QVERIFY(audioVisible && audioSummary && entry);

    // 音频卡片「调整位置」只接一次：进入后内容区隐藏、编辑器显示并选中音频
    entry->click();
    LayoutEditorWidget *editor = dlg.findChild<LayoutEditorWidget *>("layoutEditorWidget");
    QVERIFY(editor);
    QVERIFY(!editor->isHidden());
    QVERIFY(!audioVisible->isVisible());
    QCOMPARE(editor->selectedWidget(), LayoutGeometry::WidgetKind::AudioVisualizer);

    // 编辑器已显示时再次触发入口：不应清空待恢复列表
    entry->click();
    QVERIFY(!editor->isHidden());
    QCOMPARE(editor->selectedWidget(), LayoutGeometry::WidgetKind::AudioVisualizer);

    // 保存后内容区与摘要必须恢复可见（回归：重复进入导致返回后整页空白）
    child<QPushButton>(*editor, "layoutOkBtn")->click();
    QVERIFY(editor->isHidden());
    QVERIFY(audioVisible->isVisible());
    QVERIFY(audioSummary->isVisible());
    const QRect placed = editor->rectFor(LayoutGeometry::WidgetKind::AudioVisualizer);
    QVERIFY(placed.isValid());
    QVERIFY(placed.size() == LayoutStore::storedSize(LayoutGeometry::WidgetKind::AudioVisualizer));
    QCOMPARE(IniManager::instance()->value("AudioDisplay/Anchor").toString(),
             QStringLiteral("bc"));
    QVERIFY(IniManager::instance()->value("AudioDisplay/OffsetY").isValid());
}


void TstOtherSetDialog::componentCardColorsAndSignals()
{
    // 预置三组件各自不同的背景色（含透明度），验证回填、取色广播与互不串扰
    IniManager::instance()->setValue("TimeDisplay/Color_Background", QColor(20, 40, 60, 128));
    IniManager::instance()->setValue("NetworkDisplay/Color_Background", QColor(30, 50, 70, 200));
    IniManager::instance()->setValue("AudioDisplay/Color_Background", QColor(40, 60, 80, 90));

    OtherSetDialog dlg(nullptr, true);
    QCOMPARE(child<QLabel>(dlg, "hex_timeBg")->text(), QStringLiteral("#14283C"));
    QCOMPARE(child<QLabel>(dlg, "hex_netBg")->text(), QStringLiteral("#1E3246"));
    QCOMPARE(child<QLabel>(dlg, "hex_audioBg")->text(), QStringLiteral("#283C50"));

    QSignalSpy timeBgSpy(dApp, &Application::setTimeBackgroundColor);
    QSignalSpy netBgSpy(dApp, &Application::setNetworkBackgroundColor);
    QSignalSpy audioBgSpy(dApp, &Application::setAudioBackgroundColor);
    QSignalSpy cpuBgSpy(dApp, &Application::setCpuBackgroundColor);

    child<QPushButton>(dlg, "selectBtn_timeBg")->click();
    QCOMPARE(timeBgSpy.count(), 1);
    QCOMPARE(timeBgSpy.value(0).at(0).value<QColor>(), QColor(20, 40, 60, 128));
    QCOMPARE(iniColor("TimeDisplay/Color_Background"), QColor(20, 40, 60, 128));
    QCOMPARE(netBgSpy.count(), 0);
    QCOMPARE(audioBgSpy.count(), 0);
    QCOMPARE(cpuBgSpy.count(), 0);

    child<QPushButton>(dlg, "selectBtn_netBg")->click();
    QCOMPARE(netBgSpy.count(), 1);
    QCOMPARE(netBgSpy.value(0).at(0).value<QColor>(), QColor(30, 50, 70, 200));
    QCOMPARE(iniColor("NetworkDisplay/Color_Background"), QColor(30, 50, 70, 200));
    QCOMPARE(timeBgSpy.count(), 1);

    child<QPushButton>(dlg, "selectBtn_audioBg")->click();
    QCOMPARE(audioBgSpy.count(), 1);
    QCOMPARE(audioBgSpy.value(0).at(0).value<QColor>(), QColor(40, 60, 80, 90));
    QCOMPARE(iniColor("AudioDisplay/Color_Background"), QColor(40, 60, 80, 90));
    QCOMPARE(netBgSpy.count(), 1);
    QCOMPARE(timeBgSpy.count(), 1);

    // 关闭卡片后背景色保留；再开启不丢失
    IniManager::instance()->setValue("AudioDisplay/CardEnabled", true);
    OtherSetDialog dlg2(nullptr, true);
    QVERIFY(checkBox(dlg2, "checkBoxCardAudio")->isChecked());
    QCOMPARE(iniColor("AudioDisplay/Color_Background"), QColor(40, 60, 80, 90));
    checkBox(dlg2, "checkBoxCardAudio")->click();
    QVERIFY(!IniManager::instance()->value("AudioDisplay/CardEnabled", true).toBool());
    QCOMPARE(iniColor("AudioDisplay/Color_Background"), QColor(40, 60, 80, 90));
    checkBox(dlg2, "checkBoxCardAudio")->click();
    QVERIFY(IniManager::instance()->value("AudioDisplay/CardEnabled", false).toBool());
    QCOMPARE(iniColor("AudioDisplay/Color_Background"), QColor(40, 60, 80, 90));
}

void TstOtherSetDialog::audioStatusHintOnOpen()
{
    // 模拟音频控件响应 requestAudioStatus：先前已进入“缺工具”失败态，打开设置页应能立即看到提示
    {
        QObject responder;
        QObject::connect(dApp, &Application::requestAudioStatus, &responder, [this]() {
            Q_EMIT dApp->audioStatusChanged(
                    QStringLiteral("未找到音频采集工具 · 请安装 pulseaudio-utils 或 pipewire-bin"));
        });
        OtherSetDialog dlg(nullptr, true);
        dlg.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dlg));
        QLabel *hint = child<QLabel>(dlg, "audioStatusHint");
        QVERIFY(hint != nullptr);
        QVERIFY2(hint->text().contains(QStringLiteral("pulseaudio-utils")),
                 qPrintable(hint->text()));
        QVERIFY2(!hint->isHidden(), "hint should display when audio capture is unavailable");
    }

    // 状态正常（空串）时打开设置页：提示保持隐藏
    {
        QObject responder;
        QObject::connect(dApp, &Application::requestAudioStatus, &responder, [this]() {
            Q_EMIT dApp->audioStatusChanged(QString());
        });
        OtherSetDialog dlg(nullptr, true);
        dlg.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dlg));
        QLabel *hint = child<QLabel>(dlg, "audioStatusHint");
        QVERIFY(hint != nullptr);
        QVERIFY2(hint->text().contains(QStringLiteral("仅采集系统音频输出")),
                 qPrintable(hint->text()));
        QVERIFY(!hint->isHidden());
    }
}

int main(int argc, char **argv)
{
    Application app(argc, argv);
    TstOtherSetDialog tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "tst_othersetdialog.moc"
