#include "othersetdialog.h"
#include <QHBoxLayout>
#include "ui_othersetdialog.h"
#include "audioanalyzer.h"
#include "ini/inimanager.h"
#include "application.h"
#include "utils/customtitlebar.h"
#include "utils/inpageui.h"
#include "layouteditorwidget.h"
#include "runtime/layoutstore.h"
#include <QCheckBox>
#include <QColorDialog>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QStyle>
#include <QPushButton>
#include <QSignalBlocker>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QResizeEvent>
#include <QVBoxLayout>
#include <QVector>

namespace {

const char *const kAudioStyleKeys[] = { "bars", "mirror", "wave", "ring" };
const char *const kAudioPaletteKeys[] = { "neon", "rainbow", "ice", "sunset", "custom" };
const char *const kAudioSmoothKeys[] = { "soft", "standard", "sharp" };

int keyIndexFor(const QString &key, const char *const *keys, int count, int fallback = 0)
{
    const QString k = key.trimmed().toLower();
    for (int i = 0; i < count; ++i) {
        if (k == QLatin1String(keys[i]))
            return i;
    }
    return fallback;
}

QString formatPx(double value)
{
    QString s = QString::number(value, 'f', 1);
    if (s.endsWith(QLatin1String(".0")))
        s.chop(2);
    return s;
}

QString paletteGradientStyle(const QVector<QColor> &colors)
{
    QStringList stops;
    const int n = colors.size();
    if (n <= 0)
        return QString();
    if (n == 1) {
        stops << QStringLiteral("stop:0 %1").arg(colors.first().name(QColor::HexRgb));
    } else {
        for (int i = 0; i < n; ++i) {
            const double pos = static_cast<double>(i) / (n - 1);
            stops << QStringLiteral("stop:%1 %2")
                         .arg(QString::number(pos, 'f', 2), colors.at(i).name(QColor::HexRgb));
        }
    }
    return QStringLiteral("background: qlineargradient(x1:0, y1:0, x2:1, y2:0, %1); "
                          "border: 1px solid #D2DAE6; border-radius: 5px;")
            .arg(stops.join(QStringLiteral(", ")));
}

void emitWidgetCardEnabled(LayoutGeometry::WidgetKind kind, bool enabled)
{
    switch (kind) {
    case LayoutGeometry::WidgetKind::Time:
        Q_EMIT dApp->setTimeCardEnabled(enabled);
        break;
    case LayoutGeometry::WidgetKind::Cpu:
        Q_EMIT dApp->setCpuCardEnabled(enabled);
        break;
    case LayoutGeometry::WidgetKind::Memory:
        Q_EMIT dApp->setMemoryCardEnabled(enabled);
        break;
    case LayoutGeometry::WidgetKind::Network:
        Q_EMIT dApp->setNetworkCardEnabled(enabled);
        break;
    case LayoutGeometry::WidgetKind::AudioVisualizer:
        Q_EMIT dApp->setAudioCardEnabled(enabled);
        break;
    }
}

void emitWidgetBackgroundColor(LayoutGeometry::WidgetKind kind, const QColor &color)
{
    switch (kind) {
    case LayoutGeometry::WidgetKind::Time:
        Q_EMIT dApp->setTimeBackgroundColor(color);
        break;
    case LayoutGeometry::WidgetKind::Cpu:
        Q_EMIT dApp->setCpuBackgroundColor(color);
        break;
    case LayoutGeometry::WidgetKind::Memory:
        Q_EMIT dApp->setMemoryBackgroundColor(color);
        break;
    case LayoutGeometry::WidgetKind::Network:
        Q_EMIT dApp->setNetworkBackgroundColor(color);
        break;
    case LayoutGeometry::WidgetKind::AudioVisualizer:
        Q_EMIT dApp->setAudioBackgroundColor(color);
        break;
    }
}

} // namespace

/**
 * @brief 从配置读取颜色值
 * @param key 键名
 * @param def 默认值
 * @return 处理结果
 */
static QColor otherIniColor(const QString &key, const QColor &def)
{
    QVariant v = IniManager::instance()->value(key, def);
    if (v.canConvert<QColor>()) {
        QColor c = v.value<QColor>();
        if (c.isValid())
            return c;
    }
    return def;
}

OtherSetDialog::OtherSetDialog(QWidget *parent, bool embedded)
    : QDialog(parent)
    , ui(new Ui::OtherSetDialog)
    , m_embedded(embedded)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    if (m_embedded) {
        setMinimumSize(1000, 640);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        if (QHBoxLayout *body = qobject_cast<QHBoxLayout *>(ui->bodyLayout)) {
            body->setStretch(0, 1);
            body->setStretch(1, 1);
        }
    } else {
        setFixedSize(1040, 670);
    }
    setupLayoutUi();

    // ---- QSS v2：图标与变体 ----
    ui->label_headerIcon->setPixmap(QIcon(":/icons/sliders.svg").pixmap(18, 18));
    ui->icon_time->setPixmap(QIcon(":/icons/clock.svg").pixmap(16, 16));
    ui->icon_cpu->setPixmap(QIcon(":/icons/cpu.svg").pixmap(16, 16));
    ui->icon_mem->setPixmap(QIcon(":/icons/memory.svg").pixmap(16, 16));
    ui->icon_net->setPixmap(QIcon(":/icons/pulse.svg").pixmap(16, 16));
    ui->closeBtn->setProperty("variant", "primary");
    ui->closeBtn->setIcon(QIcon(":/icons/check-white.svg"));
    ui->closeBtn->setIconSize(QSize(15, 15));
    QString FontName = IniManager::instance()->value("TimeDisplay/FontName", QFont().defaultFamily()).toString();
    if (FontName.isEmpty()) FontName = QFont().defaultFamily();
    int FontSize = IniManager::instance()->value("TimeDisplay/FontSize",25).toInt();
    int FontX= IniManager::instance()->value("TimeDisplay/X",0).toInt();
    int FontY = IniManager::instance()->value("TimeDisplay/Y",0).toInt();

    QString timeFormat = IniManager::instance()->value("TimeDisplay/TimeFormat","HH:mm:ss").toString();

    QColor color = QColor(243,247,253);
    QVariant variantColor = IniManager::instance()->value("TimeDisplay/Color",color);
    if (variantColor.canConvert<QColor>()) {
        color = variantColor.value<QColor>();
    } else {
        color = QColor(170,255,255);
    }
    ui->trSlider->setValue(color.alpha());

    ui->comboBoxFormat->setCurrentText(timeFormat);
    ui->x->setText(QString::number(FontX));
    ui->y->setText(QString::number(FontY));
    ui->fontComboBox->setCurrentText(FontName);

    ui->fontSizeEdit->setText(QString::number(FontSize));

    bool bVisible = IniManager::instance()->value("TimeDisplay/Visible",false).toBool();
    ui->checkBoxTimeVisible->setChecked(bVisible);


    bool bCpuVisible = IniManager::instance()->value("CpuDisplay/Visible",false).toBool();
    int CpuX= IniManager::instance()->value("CpuDisplay/X",0).toInt();
    int CpuY = IniManager::instance()->value("CpuDisplay/Y",0).toInt();
    int CpuWidth= IniManager::instance()->value("CpuDisplay/Width",224).toInt();
    int CpuHeight= IniManager::instance()->value("CpuDisplay/Height",144).toInt();
    if (CpuWidth <= 0) CpuWidth = 224;
    if (CpuHeight <= 0) CpuHeight = 144;

    color = QColor(56,189,248);
    variantColor = IniManager::instance()->value("CpuDisplay/Color",color);
    if (variantColor.canConvert<QColor>()) {
        color = variantColor.value<QColor>();
    } else {
        color = QColor(56,189,248);
    }
    ui->trSlider_cpu->setValue(color.alpha());
    ui->x_cpu->setText(QString::number(CpuX));
    ui->y_cpu->setText(QString::number(CpuY));
    ui->width_cpu->setText(QString::number(CpuWidth));
    ui->height_cpu->setText(QString::number(CpuHeight));

    ui->checkBoxCpuVisible->setChecked(bCpuVisible);

    bool bMemoryVisible = IniManager::instance()->value("MemoryDisplay/Visible",false).toBool();

    int MemoryX= IniManager::instance()->value("MemoryDisplay/X",0).toInt();
    int MemoryY = IniManager::instance()->value("MemoryDisplay/Y",0).toInt();

    int MemoryWidth= IniManager::instance()->value("MemoryDisplay/Width",224).toInt();
    int MemoryHeight= IniManager::instance()->value("MemoryDisplay/Height",144).toInt();
    if (MemoryWidth <= 0) MemoryWidth = 224;
    if (MemoryHeight <= 0) MemoryHeight = 144;

    color = QColor(167,139,250);
    variantColor = IniManager::instance()->value("MemoryDisplay/Color",color);
    if (variantColor.canConvert<QColor>()) {
        color = variantColor.value<QColor>();
    } else {
        color = QColor(167,139,250);
    }
    ui->trSlider_memory->setValue(color.alpha());
    ui->x_memory->setText(QString::number(MemoryX));
    ui->y_memory->setText(QString::number(MemoryY));
    ui->width_memory->setText(QString::number(MemoryWidth));
    ui->height_memory->setText(QString::number(MemoryHeight));

    ui->checkBoxMemoryVisible->setChecked(bMemoryVisible);


    bool bNetworkVisible = IniManager::instance()->value("NetworkDisplay/Visible",false).toBool();
    int NetworkX= IniManager::instance()->value("NetworkDisplay/X",0).toInt();
    int NetworkY = IniManager::instance()->value("NetworkDisplay/Y",0).toInt();

    int NetworkWidth= IniManager::instance()->value("NetworkDisplay/Width",460).toInt();
    int NetworkHeight= IniManager::instance()->value("NetworkDisplay/Height",112).toInt();
    if (NetworkWidth <= 0) NetworkWidth = 460;
    if (NetworkHeight <= 0) NetworkHeight = 112;

    color = QColor(52,211,153);
    variantColor = IniManager::instance()->value("NetworkDisplay/Color_Up",color);
    if (variantColor.canConvert<QColor>()) {
        color = variantColor.value<QColor>();
    } else {
        color = QColor(52,211,153);
    }
    ui->trSlider_network->setValue(color.alpha());

    ui->x_network->setText(QString::number(NetworkX));
    ui->y_network->setText(QString::number(NetworkY));
    ui->width_network->setText(QString::number(NetworkWidth));
    ui->height_network->setText(QString::number(NetworkHeight));

    ui->checkBoxNetworkVisible->setChecked(bNetworkVisible);

    setupAudioUi();
    setupCardBackgroundUi();

    this->setWindowTitle(tr("其他显示控件"));

    connect(ui->trSlider, &QSlider::valueChanged, this, &OtherSetDialog::updateTransparencyLabels);
    connect(ui->trSlider_cpu, &QSlider::valueChanged, this, &OtherSetDialog::updateTransparencyLabels);
    connect(ui->trSlider_memory, &QSlider::valueChanged, this, &OtherSetDialog::updateTransparencyLabels);
    connect(ui->trSlider_network, &QSlider::valueChanged, this, &OtherSetDialog::updateTransparencyLabels);
    connect(ui->trSlider_audio, &QSlider::valueChanged, this, &OtherSetDialog::updateTransparencyLabels);
    refreshColorUi();
    refreshAudioUi();
    updateTransparencyLabels();
    refreshLayoutSummary();
    if (!m_embedded) {
        FramelessWindowHelper::install(this, windowTitle());
    }
}

namespace {
QRect primaryScreenGeometry()
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    if (screens.isEmpty())
        return QRect(0, 0, 1920, 1080);
    return screens.at(0)->geometry();
}
} // namespace

void OtherSetDialog::setupLayoutUi()
{
    // 紧凑数值输入框：配合 QSS 减小左右内边距，保证 4~5 位数字完整可见
    const QStringList compactEdits = {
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
    for (const QString &name : compactEdits) {
        if (QLineEdit *edit = findChild<QLineEdit *>(name))
            edit->setProperty("role", "compact");
    }

    struct CardRef {
        LayoutGeometry::WidgetKind kind;
        QVBoxLayout *layout;
        QLabel *summary;
        QPushButton *entry;
        QVector<QWidget *> advanced;
        const char *advName;
    };

    const QVector<CardRef> cards = {
        { LayoutGeometry::WidgetKind::Time, ui->cardTimeLayout, ui->timeSummary, ui->btnTimeLayout,
          { ui->label_xTime, ui->x, ui->label_yTime, ui->y, ui->label_px }, "btnAdvTime" },
        { LayoutGeometry::WidgetKind::Cpu, ui->cardCpuLayout, ui->cpuSummary, ui->btnCpuLayout,
          { ui->label_xCpu, ui->x_cpu, ui->label_yCpu, ui->y_cpu }, "btnAdvCpu" },
        { LayoutGeometry::WidgetKind::Network, ui->cardNetworkLayout, ui->netSummary, ui->btnNetLayout,
          { ui->label_xNet, ui->x_network, ui->label_yNet, ui->y_network }, "btnAdvNet" },
        { LayoutGeometry::WidgetKind::Memory, ui->cardMemoryLayout, ui->memSummary, ui->btnMemLayout,
          { ui->label_xMem, ui->x_memory, ui->label_yMem, ui->y_memory }, "btnAdvMem" },
        { LayoutGeometry::WidgetKind::AudioVisualizer, ui->cardAudioLayout, ui->audioSummary, ui->btnAudioLayout,
          { ui->audioAdvPos }, "btnAdvAudio" }
    };

    for (const CardRef &ref : cards) {
        if (ref.entry) {
            const LayoutGeometry::WidgetKind kind = ref.kind;
            connect(ref.entry, &QPushButton::clicked, this, [this, kind]() {
                openLayoutEditor(kind);
            });
        }
        auto *advBtn = new QPushButton(this);
        advBtn->setObjectName(QString::fromLatin1(ref.advName));
        advBtn->setProperty("variant", "link");
        advBtn->setCheckable(true);
        advBtn->setText(tr("高级：手动输入偏移"));
        for (QWidget *w : ref.advanced) {
            if (w)
                w->setVisible(false);
        }
        connect(advBtn, &QPushButton::toggled, this, [ref](bool checked) {
            for (QWidget *w : ref.advanced) {
                if (w)
                    w->setVisible(checked);
            }
        });
        if (ref.layout)
            ref.layout->addWidget(advBtn);
    }

    if (ui->btnLayoutEditor) {
        connect(ui->btnLayoutEditor, &QPushButton::clicked, this, [this]() {
            openLayoutEditor(LayoutGeometry::WidgetKind::Time);
        });
    }
}

void OtherSetDialog::refreshLayoutSummary()
{
    const QRect screen = primaryScreenGeometry();
    const LayoutGeometry::LayoutSettings ls = LayoutStore::loadSettings();

    auto update = [&](LayoutGeometry::WidgetKind kind, QLabel *summary,
                      QLineEdit *offsetX, QLineEdit *offsetY) {
        const LayoutGeometry::Place p = LayoutStore::loadPlace(kind);
        const QSize sz = LayoutStore::storedSize(kind);
        if (summary) {
            QString text = LayoutGeometry::describePlace(p);
            if (LayoutGeometry::isClamped(p, screen, sz, ls.safeMargin))
                text += tr(" · 已贴边");
            summary->setText(text);
        }
        if (offsetX) {
            const QSignalBlocker blocker(offsetX);
            offsetX->setText(QString::number(p.offsetX));
        }
        if (offsetY) {
            const QSignalBlocker blocker(offsetY);
            offsetY->setText(QString::number(p.offsetY));
        }
    };

    update(LayoutGeometry::WidgetKind::Time, ui->timeSummary, ui->x, ui->y);
    update(LayoutGeometry::WidgetKind::Cpu, ui->cpuSummary, ui->x_cpu, ui->y_cpu);
    update(LayoutGeometry::WidgetKind::Network, ui->netSummary, ui->x_network, ui->y_network);
    update(LayoutGeometry::WidgetKind::Memory, ui->memSummary, ui->x_memory, ui->y_memory);
    update(LayoutGeometry::WidgetKind::AudioVisualizer, ui->audioSummary, ui->x_audio, ui->y_audio);
}

void OtherSetDialog::applyOffsetEdit(LayoutGeometry::WidgetKind kind, bool horizontal, int value)
{
    const QRect screen = primaryScreenGeometry();
    const LayoutGeometry::LayoutSettings ls = LayoutStore::loadSettings();
    LayoutGeometry::Place p = LayoutStore::loadPlace(kind);
    if (horizontal)
        p.offsetX = value;
    else
        p.offsetY = value;
    const QSize sz = LayoutStore::storedSize(kind);
    const QRect resolved = LayoutGeometry::resolveRect(p, screen, sz, ls.safeMargin);
    LayoutStore::savePlace(kind, p, resolved.topLeft());
    refreshLayoutSummary();
    if (qobject_cast<Application *>(QCoreApplication::instance()))
        Q_EMIT dApp->layoutChanged();
}

void OtherSetDialog::openLayoutEditor(LayoutGeometry::WidgetKind kind)
{
    if (!m_layoutEditor) {
        m_layoutEditor = new LayoutEditorWidget(this);
        m_layoutEditor->hide();
        connect(m_layoutEditor, &LayoutEditorWidget::accepted, this, [this]() {
            closeLayoutEditor();
            refreshLayoutSummary();
        });
        connect(m_layoutEditor, &LayoutEditorWidget::cancelled, this, [this]() {
            closeLayoutEditor();
        });
    }
    // 已在编辑中时只切换选中控件，避免重复进入清空待恢复列表导致返回后整页空白
    if (m_layoutEditor->isVisible()) {
        m_layoutEditor->selectWidget(kind);
        m_layoutEditor->raise();
        m_layoutEditor->setFocus();
        return;
    }
    m_layoutEditor->reloadFromStore();
    m_layoutEditor->selectWidget(kind);
    m_layoutEditor->setGeometry(rect());
    m_hiddenForEditor.clear();
    const QList<QWidget *> children = findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget *w : children) {
        if (w == m_layoutEditor)
            continue;
        if (w->isVisible()) {
            m_hiddenForEditor.append(w);
            w->hide();
        }
    }
    m_layoutEditor->show();
    m_layoutEditor->raise();
    m_layoutEditor->setFocus();
}

void OtherSetDialog::closeLayoutEditor()
{
    if (m_layoutEditor)
        m_layoutEditor->hide();
    for (QWidget *w : m_hiddenForEditor) {
        if (w)
            w->show();
    }
    m_hiddenForEditor.clear();
}

void OtherSetDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    if (m_layoutEditor && m_layoutEditor->isVisible())
        m_layoutEditor->setGeometry(rect());
}

/**
 * @brief 嵌入模式下按 Esc 返回主页而不是隐藏页面
 */
void OtherSetDialog::reject()
{
    if (m_embedded) {
        Q_EMIT backRequested();
        return;
    }
    QDialog::reject();
}

/**
 * @brief 应用色板选择
 * @param swatch 色板对象
 * @param hexLabel 十六进制颜色标签控件
 * @param color 颜色
 */
void OtherSetDialog::applySwatch(QLabel *swatch, QLabel *hexLabel, const QColor &color)
{
    const QString name = color.name(QColor::HexRgb).toUpper();
    hexLabel->setText(name);
    swatch->setStyleSheet(QString("background-color: %1; border: 1px solid #D2DAE6; border-radius: 5px;").arg(name));
}

/**
 * @brief 五张卡片各自独立的「卡片背景」开关与背景色入口（默认关闭，互不影响）
 */
void OtherSetDialog::setupCardBackgroundUi()
{
    struct Entry {
        LayoutGeometry::WidgetKind kind;
        const char *prefix;
        QCheckBox *check;
        QWidget *row;
        QLabel *swatch;
        QLabel *hex;
    };
    const QVector<Entry> entries = {
        { LayoutGeometry::WidgetKind::Time, "TimeDisplay", ui->checkBoxCardTime, ui->bgRowTime, ui->sw_timeBg, ui->hex_timeBg },
        { LayoutGeometry::WidgetKind::Cpu, "CpuDisplay", ui->checkBoxCardCpu, ui->bgRowCpu, ui->sw_cpuBg, ui->hex_cpuBg },
        { LayoutGeometry::WidgetKind::Memory, "MemoryDisplay", ui->checkBoxCardMemory, ui->bgRowMemory, ui->sw_memBg, ui->hex_memBg },
        { LayoutGeometry::WidgetKind::Network, "NetworkDisplay", ui->checkBoxCardNetwork, ui->bgRowNetwork, ui->sw_netBg, ui->hex_netBg },
        { LayoutGeometry::WidgetKind::AudioVisualizer, "AudioDisplay", ui->checkBoxCardAudio, ui->bgRowAudio, ui->sw_audioBg, ui->hex_audioBg }
    };

    for (const Entry &e : entries) {
        if (!e.check || !e.row)
            continue;
        if (e.row->layout())
            e.row->layout()->setContentsMargins(0, 0, 0, 0);
        const QString enabledKey = QString::fromLatin1(e.prefix) + QStringLiteral("/CardEnabled");
        const bool enabled = IniManager::instance()->value(enabledKey, false).toBool();
        {
            const QSignalBlocker blocker(e.check);
            e.check->setChecked(enabled);
        }
        e.row->setVisible(enabled);

        connect(e.check, &QCheckBox::toggled, this, [e, enabledKey](bool checked) {
            IniManager::instance()->setValue(enabledKey, checked);
            if (e.row)
                e.row->setVisible(checked);
            emitWidgetCardEnabled(e.kind, checked);
        });
    }

    const auto bindPicker = [this](QPushButton *btn, LayoutGeometry::WidgetKind kind,
                                   const char *prefix, QLabel *swatch, QLabel *hex) {
        if (!btn || !swatch || !hex)
            return;
        const QString key = QString::fromLatin1(prefix) + QStringLiteral("/Color_Background");
        connect(btn, &QPushButton::clicked, this, [this, kind, key, swatch, hex]() {
            const QColor def(15, 22, 36, 170);
            const QColor color = InPageUi::pickColor(otherIniColor(key, def), true);
            if (!color.isValid())
                return;
            IniManager::instance()->setValue(key, color);
            applySwatch(swatch, hex, color);
            emitWidgetBackgroundColor(kind, color);
        });
    };
    bindPicker(ui->selectBtn_timeBg, LayoutGeometry::WidgetKind::Time, "TimeDisplay", ui->sw_timeBg, ui->hex_timeBg);
    bindPicker(ui->selectBtn_netBg, LayoutGeometry::WidgetKind::Network, "NetworkDisplay", ui->sw_netBg, ui->hex_netBg);
    bindPicker(ui->selectBtn_audioBg, LayoutGeometry::WidgetKind::AudioVisualizer, "AudioDisplay", ui->sw_audioBg, ui->hex_audioBg);
}

/**
 * @brief 刷新颜色选择界面
 */
void OtherSetDialog::refreshColorUi()
{
    applySwatch(ui->sw_time, ui->hex_time, otherIniColor("TimeDisplay/Color", QColor(243, 247, 253)));
    applySwatch(ui->sw_cpuColor, ui->hex_cpuColor, otherIniColor("CpuDisplay/Color", QColor(56, 189, 248)));
    applySwatch(ui->sw_cpuFont, ui->hex_cpuFont, otherIniColor("CpuDisplay/Color_Font", QColor(243, 247, 253)));
    applySwatch(ui->sw_cpuBg, ui->hex_cpuBg, otherIniColor("CpuDisplay/Color_Background", QColor(15, 22, 36, 170)));
    applySwatch(ui->sw_memColor, ui->hex_memColor, otherIniColor("MemoryDisplay/Color", QColor(167, 139, 250)));
    applySwatch(ui->sw_memFont, ui->hex_memFont, otherIniColor("MemoryDisplay/Color_Font", QColor(243, 247, 253)));
    applySwatch(ui->sw_memBg, ui->hex_memBg, otherIniColor("MemoryDisplay/Color_Background", QColor(15, 22, 36, 170)));
    applySwatch(ui->sw_netUp, ui->hex_netUp, otherIniColor("NetworkDisplay/Color_Up", QColor(52, 211, 153)));
    applySwatch(ui->sw_netDown, ui->hex_netDown, otherIniColor("NetworkDisplay/Color_Down", QColor(56, 189, 248)));
    const QColor defBg(15, 22, 36, 170);
    applySwatch(ui->sw_timeBg, ui->hex_timeBg, otherIniColor("TimeDisplay/Color_Background", defBg));
    applySwatch(ui->sw_netBg, ui->hex_netBg, otherIniColor("NetworkDisplay/Color_Background", defBg));
    applySwatch(ui->sw_audioBg, ui->hex_audioBg, otherIniColor("AudioDisplay/Color_Background", defBg));
}

/**
 * @brief 更新透明度标签文本
 */
void OtherSetDialog::updateTransparencyLabels()
{
    const auto percent = [](int v) { return QString::number(qRound(v * 100.0 / 255.0)) + "%"; };
    ui->label_timeValue->setText(percent(ui->trSlider->value()));
    ui->label_cpuValue->setText(percent(ui->trSlider_cpu->value()));
    ui->label_memValue->setText(percent(ui->trSlider_memory->value()));
    ui->label_netValue->setText(percent(ui->trSlider_network->value()));
    ui->label_audioValue->setText(QString::number(ui->trSlider_audio->value()) + QStringLiteral("%"));
}

void OtherSetDialog::setupAudioUi()
{
    IniManager *ini = IniManager::instance();
    ui->icon_audio->setPixmap(QIcon(":/icons/equalizer.svg").pixmap(16, 16));

    ui->comboBoxAudioStyle->clear();
    ui->comboBoxAudioStyle->addItem(tr("频谱柱"), QStringLiteral("bars"));
    ui->comboBoxAudioStyle->addItem(tr("镜像柱"), QStringLiteral("mirror"));
    ui->comboBoxAudioStyle->addItem(tr("律动波浪"), QStringLiteral("wave"));
    ui->comboBoxAudioStyle->addItem(tr("环形律动"), QStringLiteral("ring"));

    ui->comboBoxAudioPalette->clear();
    ui->comboBoxAudioPalette->addItem(tr("霓虹渐变"), QStringLiteral("neon"));
    ui->comboBoxAudioPalette->addItem(tr("彩虹"), QStringLiteral("rainbow"));
    ui->comboBoxAudioPalette->addItem(tr("冰蓝"), QStringLiteral("ice"));
    ui->comboBoxAudioPalette->addItem(tr("暖橙"), QStringLiteral("sunset"));
    ui->comboBoxAudioPalette->addItem(tr("自定义"), QStringLiteral("custom"));

    ui->comboBoxAudioSmooth->clear();
    ui->comboBoxAudioSmooth->addItem(tr("柔和"), QStringLiteral("soft"));
    ui->comboBoxAudioSmooth->addItem(tr("标准"), QStringLiteral("standard"));
    ui->comboBoxAudioSmooth->addItem(tr("灵敏"), QStringLiteral("sharp"));

    const int styleIdx = keyIndexFor(ini->value("AudioDisplay/Style", "bars").toString(),
                                     kAudioStyleKeys, 4, 0);
    const int paletteIdx = keyIndexFor(ini->value("AudioDisplay/Palette", "neon").toString(),
                                       kAudioPaletteKeys, 5, 0);
    const int smoothIdx = keyIndexFor(ini->value("AudioDisplay/Smooth", "standard").toString(),
                                      kAudioSmoothKeys, 3, 1);
    const int columns = qBound(16, ini->value("AudioDisplay/Columns", 48).toInt(), 96);
    const int sensitivity = qRound(qBound(50.0, ini->value("AudioDisplay/Sensitivity", 150).toDouble(), 300.0));
    const int opacity = qBound(0, ini->value("AudioDisplay/Opacity", 100).toInt(), 100);
    const int width = qBound(200, ini->value("AudioDisplay/Width", 560).toInt(), 1600);
    const int height = qBound(60, ini->value("AudioDisplay/Height", 160).toInt(), 600);
    const bool visible = ini->value("AudioDisplay/Visible", false).toBool();

    ui->comboBoxAudioStyle->setCurrentIndex(styleIdx);
    ui->comboBoxAudioPalette->setCurrentIndex(paletteIdx);
    ui->comboBoxAudioSmooth->setCurrentIndex(smoothIdx);
    ui->spinAudioColumns->setValue(columns);
    ui->trSlider_audioSensitivity->setValue(sensitivity);
    ui->trSlider_audio->setValue(opacity);
    ui->width_audio->setText(QString::number(width));
    ui->height_audio->setText(QString::number(height));
    ui->checkBoxAudioVisible->setChecked(visible);
    ui->label_audioSensValue->setText(QString::number(sensitivity) + QStringLiteral("%"));
    // 卡片底部 hint 复用为采集状态位：正常显示默认说明，异常时替换为具体提示，不额外占行
    const QString defaultAudioHint = ui->audioStatusHint->text();

    connect(ui->checkBoxAudioVisible, &QCheckBox::toggled, this, [this](bool checked) {
        IniManager::instance()->setValue("AudioDisplay/Visible", checked);
        Q_EMIT dApp->setAudioVisible(checked);
    });

    connect(ui->comboBoxAudioStyle, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        const int i = qBound(0, idx, 3);
        IniManager::instance()->setValue("AudioDisplay/Style", QString::fromLatin1(kAudioStyleKeys[i]));
        refreshAudioInfoLabel();
        Q_EMIT dApp->setAudioStyle(i);
    });

    connect(ui->comboBoxAudioPalette, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        const int i = qBound(0, idx, 4);
        IniManager::instance()->setValue("AudioDisplay/Palette", QString::fromLatin1(kAudioPaletteKeys[i]));
        refreshAudioUi();
        Q_EMIT dApp->setAudioPalette(i);
    });

    connect(ui->comboBoxAudioSmooth, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        const int i = qBound(0, idx, 2);
        IniManager::instance()->setValue("AudioDisplay/Smooth", QString::fromLatin1(kAudioSmoothKeys[i]));
        Q_EMIT dApp->setAudioSmooth(i);
    });

    connect(ui->spinAudioColumns, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) {
        const int c = qBound(16, v, 96);
        if (v != c) {
            const QSignalBlocker blocker(ui->spinAudioColumns);
            ui->spinAudioColumns->setValue(c);
        }
        IniManager::instance()->setValue("AudioDisplay/Columns", c);
        refreshAudioInfoLabel();
        Q_EMIT dApp->setAudioColumns(c);
    });

    connect(ui->trSlider_audioSensitivity, &QSlider::valueChanged, this, [this](int v) {
        const int s = qBound(50, v, 300);
        IniManager::instance()->setValue("AudioDisplay/Sensitivity", s);
        ui->label_audioSensValue->setText(QString::number(s) + QStringLiteral("%"));
        Q_EMIT dApp->setAudioSensitivity(static_cast<double>(s));
    });

    connect(ui->trSlider_audio, &QSlider::valueChanged, this, [this](int v) {
        const int o = qBound(0, v, 100);
        IniManager::instance()->setValue("AudioDisplay/Opacity", o);
        Q_EMIT dApp->setAudioOpacity(o);
    });

    auto applyAudioSize = [this]() {
        int w = ui->width_audio->text().toInt();
        int h = ui->height_audio->text().toInt();
        if (w <= 0) w = 560;
        if (h <= 0) h = 160;
        w = qBound(200, w, 1600);
        h = qBound(60, h, 600);
        const QSignalBlocker bw(ui->width_audio);
        const QSignalBlocker bh(ui->height_audio);
        ui->width_audio->setText(QString::number(w));
        ui->height_audio->setText(QString::number(h));
        IniManager::instance()->setValue("AudioDisplay/Width", w);
        IniManager::instance()->setValue("AudioDisplay/Height", h);
        refreshAudioInfoLabel();
        Q_EMIT dApp->setAudioSize(w, h);
    };
    connect(ui->width_audio, &QLineEdit::editingFinished, this, applyAudioSize);
    connect(ui->height_audio, &QLineEdit::editingFinished, this, applyAudioSize);

    connect(ui->x_audio, &QLineEdit::editingFinished, this, [this]() {
        applyOffsetEdit(LayoutGeometry::WidgetKind::AudioVisualizer, true, ui->x_audio->text().toInt());
    });
    connect(ui->y_audio, &QLineEdit::editingFinished, this, [this]() {
        applyOffsetEdit(LayoutGeometry::WidgetKind::AudioVisualizer, false, ui->y_audio->text().toInt());
    });

    const auto emitCustomColors = [this]() {
        const QColor a = otherIniColor("AudioDisplay/Color_A", QColor(0x22, 0xd3, 0xee));
        const QColor b = otherIniColor("AudioDisplay/Color_B", QColor(0xf4, 0x72, 0xb6));
        Q_EMIT dApp->setAudioCustomColors(a, b);
    };
    connect(ui->selectBtn_audioA, &QPushButton::clicked, this, [this, emitCustomColors]() {
        QColor color = InPageUi::pickColor(otherIniColor("AudioDisplay/Color_A", QColor(0x22, 0xd3, 0xee)), false);
        if (color.isValid()) {
            color.setAlpha(255);
            IniManager::instance()->setValue("AudioDisplay/Color_A", color);
            refreshAudioUi();
            emitCustomColors();
        }
    });
    connect(ui->selectBtn_audioB, &QPushButton::clicked, this, [this, emitCustomColors]() {
        QColor color = InPageUi::pickColor(otherIniColor("AudioDisplay/Color_B", QColor(0xf4, 0x72, 0xb6)), false);
        if (color.isValid()) {
            color.setAlpha(255);
            IniManager::instance()->setValue("AudioDisplay/Color_B", color);
            refreshAudioUi();
            emitCustomColors();
        }
    });

    connect(dApp, &Application::audioStatusChanged, this, [this, defaultAudioHint](const QString &message) {
        ui->audioStatusHint->setText(message.isEmpty() ? defaultAudioHint : message);
    });
    // 音频控件可能在本页打开前就已进入失败态（只广播一次），打开页面时主动拉一次当前状态
    if (dApp)
        Q_EMIT dApp->requestAudioStatus();
}

void OtherSetDialog::refreshAudioUi()
{
    const int paletteIdx = qBound(0, ui->comboBoxAudioPalette->currentIndex(), 4);
    const QColor a = otherIniColor("AudioDisplay/Color_A", QColor(0x22, 0xd3, 0xee));
    const QColor b = otherIniColor("AudioDisplay/Color_B", QColor(0xf4, 0x72, 0xb6));

    const QVector<QColor> colors = AudioAnalyzer::paletteColors(
            static_cast<AudioAnalyzer::Palette>(paletteIdx), a, b);
    ui->sw_audio->setStyleSheet(paletteGradientStyle(colors));

    applySwatch(ui->sw_audioA, ui->hex_audioA, a);
    applySwatch(ui->sw_audioB, ui->hex_audioB, b);
    ui->audioCustomBox->setVisible(paletteIdx == 4);

    refreshAudioInfoLabel();
}

void OtherSetDialog::refreshAudioInfoLabel()
{
    const int style = qBound(0, ui->comboBoxAudioStyle->currentIndex(), 3);
    const int columns = qBound(16, ui->spinAudioColumns->value(), 96);
    int w = ui->width_audio->text().toInt();
    int h = ui->height_audio->text().toInt();
    if (w <= 0) w = 560;
    if (h <= 0) h = 160;
    w = qBound(200, w, 1600);
    h = qBound(60, h, 600);

    const double padX = qMin(22.0, w * 0.08);
    const double padTop = qMin(15.0, h * 0.12);
    const double padBottom = qMin(13.0, h * 0.10);
    const double plotW = qMax(1.0, w - 2.0 * padX);
    const double plotH = qMax(1.0, h - padTop - padBottom);

    if (style <= 1) {
        const AudioAnalyzer::BarMetrics m = AudioAnalyzer::barMetrics(plotW, columns);
        ui->label_audioBarInfo->setText(tr("自适应 · 单柱约 %1px").arg(formatPx(m.barWidth)));
    } else if (style == 2) {
        const double slot = plotW / qMax(2, columns);
        ui->label_audioBarInfo->setText(tr("自适应 · 线宽约 %1px")
                                                .arg(formatPx(AudioAnalyzer::waveStrokeWidth(slot))));
    } else {
        const double radius = qMin(w, h) * 0.20;
        QString info = tr("自适应 · 径向线宽约 %1px")
                               .arg(formatPx(AudioAnalyzer::ringStrokeWidth(radius, columns)));
        // 环形律动按短边取半径：长宽接近正方形时观感最佳，非方形尺寸给一行提示
        if (qAbs(w - h) > qMin(w, h) * 0.25)
            info += tr(" · 方形尺寸更佳");
        ui->label_audioBarInfo->setText(info);
    }
    Q_UNUSED(plotH);
}

OtherSetDialog::~OtherSetDialog()
{
    delete ui;
}

/**
 * @brief 响应界面元素「closeBtn」点击的槽函数
 */
void OtherSetDialog::on_closeBtn_clicked()
{
    if (m_embedded) {
        Q_EMIT backRequested();
        return;
    }
    this->close();
}

/**
 * @brief 响应界面元素「comboBoxFormat」当前文本变化的槽函数：持久化配置
 * @param arg1 参数一
 */
void OtherSetDialog::on_comboBoxFormat_currentTextChanged(const QString &arg1)
{
    IniManager::instance()->setValue("TimeDisplay/TimeFormat",arg1);
    Q_EMIT dApp->setTimeFormat(arg1);
    //刷新下字体大小
    on_fontSizeEdit_editingFinished();
}


/**
 * @brief 响应界面元素「x」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_x_editingFinished()
{
    applyOffsetEdit(LayoutGeometry::WidgetKind::Time, true, ui->x->text().toInt());
}


/**
 * @brief 响应界面元素「y」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_y_editingFinished()
{
    applyOffsetEdit(LayoutGeometry::WidgetKind::Time, false, ui->y->text().toInt());
}


/**
 * @brief 响应界面元素「fontComboBox」当前文本变化的槽函数：持久化配置
 * @param arg1 参数一
 */
void OtherSetDialog::on_fontComboBox_currentTextChanged(const QString &arg1)
{
    IniManager::instance()->setValue("TimeDisplay/FontName",arg1);
    Q_EMIT dApp->setTimeFontFamily(arg1);
}


/**
 * @brief 响应界面元素「checkBoxTimeVisible」开关状态变化的槽函数：持久化配置
 * @param checked 选中状态
 */
void OtherSetDialog::on_checkBoxTimeVisible_toggled(bool checked)
{
    IniManager::instance()->setValue("TimeDisplay/Visible", checked);
    Q_EMIT dApp->setTimeVisible(checked);
}


/**
 * @brief 响应界面元素「selectBtn」点击的槽函数：持久化配置
 */
void OtherSetDialog::on_selectBtn_clicked()
{
    QColor color = InPageUi::pickColor(otherIniColor("TimeDisplay/Color", QColor(243,247,253)), false);
    int sliderValue = ui->trSlider->value();
    if (color.isValid())
    {
        color.setAlpha(sliderValue);
        IniManager::instance()->setValue("TimeDisplay/Color",color);
        Q_EMIT dApp->setTimeFontColor(color);
        refreshColorUi();
    }
}


/**
 * @brief 响应界面元素「fontSizeEdit」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_fontSizeEdit_editingFinished()
{
    int FontSize = ui->fontSizeEdit->text().toInt();
    if (FontSize <= 0 || FontSize >= 200) {
        FontSize = 25;
        ui->fontSizeEdit->setText(QString::number(FontSize));
    }
    IniManager::instance()->setValue("TimeDisplay/FontSize",FontSize);
    Q_EMIT dApp->setTimeFontPointSize(FontSize);
}


/**
 * @brief 响应界面元素「trSlider」滑杆释放的槽函数：持久化配置
 */
void OtherSetDialog::on_trSlider_sliderReleased()
{
    QColor color = QColor(243,247,253);
    QVariant variantColor = IniManager::instance()->value("TimeDisplay/Color",color);
    if (variantColor.canConvert<QColor>()) {
        color = variantColor.value<QColor>();
    } else {
        color = QColor(170,255,255);
    }

    int sliderValue = ui->trSlider->value();
    if (color.isValid())
    {
        color.setAlpha(sliderValue);
        IniManager::instance()->setValue("TimeDisplay/Color",color);
        Q_EMIT dApp->setTimeFontColor(color);
    }
}


/**
 * @brief 响应界面元素「checkBoxCpuVisible」开关状态变化的槽函数：持久化配置
 * @param checked 选中状态
 */
void OtherSetDialog::on_checkBoxCpuVisible_toggled(bool checked)
{
    IniManager::instance()->setValue("CpuDisplay/Visible", checked);
    Q_EMIT dApp->setCpuVisible(checked);
}

/**
 * @brief 响应界面元素「checkBoxMemoryVisible」开关状态变化的槽函数：持久化配置
 * @param checked 选中状态
 */
void OtherSetDialog::on_checkBoxMemoryVisible_toggled(bool checked)
{
    IniManager::instance()->setValue("MemoryDisplay/Visible", checked);
    Q_EMIT dApp->setMemoryVisible(checked);
}

/**
 * @brief 响应界面元素「x memory」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_x_memory_editingFinished()
{
    applyOffsetEdit(LayoutGeometry::WidgetKind::Memory, true, ui->x_memory->text().toInt());
}

/**
 * @brief 响应界面元素「y memory」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_y_memory_editingFinished()
{
    applyOffsetEdit(LayoutGeometry::WidgetKind::Memory, false, ui->y_memory->text().toInt());
}

/**
 * @brief 响应界面元素「selectBtn memory」点击的槽函数：持久化配置
 */
void OtherSetDialog::on_selectBtn_memory_clicked()
{
    QColor color = InPageUi::pickColor(otherIniColor("MemoryDisplay/Color", QColor(167,139,250)), false);
    int sliderValue = ui->trSlider_memory->value();
    if (color.isValid())
    {
        color.setAlpha(sliderValue);
        IniManager::instance()->setValue("MemoryDisplay/Color",color);
        Q_EMIT dApp->setMemoryColor(color);
        refreshColorUi();
    }
}

/**
 * @brief 响应界面元素「trSlider memory」滑杆释放的槽函数：持久化配置
 */
void OtherSetDialog::on_trSlider_memory_sliderReleased()
{
    QColor color = QColor(167,139,250);
    QVariant variantColor = IniManager::instance()->value("MemoryDisplay/Color",color);
    if (variantColor.canConvert<QColor>()) {
        color = variantColor.value<QColor>();
    } else {
        color = QColor(170,255,255);
    }

    int sliderValue = ui->trSlider_memory->value();
    if (color.isValid())
    {
        color.setAlpha(sliderValue);
        IniManager::instance()->setValue("MemoryDisplay/Color",color);
        Q_EMIT dApp->setMemoryColor(color);
    }
}


/**
 * @brief 响应界面元素「x cpu」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_x_cpu_editingFinished()
{
    applyOffsetEdit(LayoutGeometry::WidgetKind::Cpu, true, ui->x_cpu->text().toInt());
}

/**
 * @brief 响应界面元素「y cpu」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_y_cpu_editingFinished()
{
    applyOffsetEdit(LayoutGeometry::WidgetKind::Cpu, false, ui->y_cpu->text().toInt());
}

/**
 * @brief 响应界面元素「trSlider cpu」滑杆释放的槽函数：持久化配置
 */
void OtherSetDialog::on_trSlider_cpu_sliderReleased()
{
    {
        QColor color = QColor(56,189,248);
        QVariant variantColor = IniManager::instance()->value("CpuDisplay/Color",color);
        if (variantColor.canConvert<QColor>()) {
            color = variantColor.value<QColor>();
        } else {
            color = QColor(170,255,255);
        }

        int sliderValue = ui->trSlider_cpu->value();
        if (color.isValid())
        {
            color.setAlpha(sliderValue);
            IniManager::instance()->setValue("CpuDisplay/Color",color);
            Q_EMIT dApp->setCpuColor(color);
        }
    }
}
/**
 * @brief 响应界面元素「selectBtn cpu」点击的槽函数：持久化配置
 */
void OtherSetDialog::on_selectBtn_cpu_clicked()
{
    QColor color = InPageUi::pickColor(otherIniColor("CpuDisplay/Color", QColor(56,189,248)), false);
    int sliderValue = ui->trSlider_cpu->value();
    if (color.isValid())
    {
        color.setAlpha(sliderValue);
        IniManager::instance()->setValue("CpuDisplay/Color",color);
        Q_EMIT dApp->setCpuColor(color);
        refreshColorUi();
    }
}

/**
 * @brief 响应界面元素「width cpu」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_width_cpu_editingFinished()
{
    if (ui->width_cpu->text().toInt() <= 0) ui->width_cpu->setText(QStringLiteral("224"));
    IniManager::instance()->setValue("CpuDisplay/Width",ui->width_cpu->text().toInt());
    Q_EMIT dApp->setCpuSize(ui->width_cpu->text().toInt(),ui->height_cpu->text().toInt());
}


/**
 * @brief 响应界面元素「height cpu」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_height_cpu_editingFinished()
{
    if (ui->height_cpu->text().toInt() <= 0) ui->height_cpu->setText(QStringLiteral("144"));
    IniManager::instance()->setValue("CpuDisplay/Height",ui->height_cpu->text().toInt());
    Q_EMIT dApp->setCpuSize(ui->width_cpu->text().toInt(),ui->height_cpu->text().toInt());
}


/**
 * @brief 响应界面元素「width memory」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_width_memory_editingFinished()
{
    if (ui->width_memory->text().toInt() <= 0) ui->width_memory->setText(QStringLiteral("224"));
    IniManager::instance()->setValue("MemoryDisplay/Width",ui->width_memory->text().toInt());
    Q_EMIT dApp->setMemorySize(ui->width_memory->text().toInt(),ui->height_memory->text().toInt());
}


/**
 * @brief 响应界面元素「height memory」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_height_memory_editingFinished()
{
    if (ui->height_memory->text().toInt() <= 0) ui->height_memory->setText(QStringLiteral("144"));
    IniManager::instance()->setValue("MemoryDisplay/Height",ui->height_memory->text().toInt());
    Q_EMIT dApp->setMemorySize(ui->width_memory->text().toInt(),ui->height_memory->text().toInt());
}


/**
 * @brief 响应界面元素「selectBtn memory 2」点击的槽函数：持久化配置
 */
void OtherSetDialog::on_selectBtn_memory_2_clicked()
{
    // 设置选项，使对话框显示透明度选择
    QColor color = InPageUi::pickColor(otherIniColor("MemoryDisplay/Color_Font", QColor(243,247,253)), true);
    if (color.isValid())
    {
        IniManager::instance()->setValue("MemoryDisplay/Color_Font",color);
        Q_EMIT dApp->setMemoryFontColor(color);
        refreshColorUi();
    }
}


/**
 * @brief 响应界面元素「selectBtn memory 3」点击的槽函数：持久化配置
 */
void OtherSetDialog::on_selectBtn_memory_3_clicked()
{
    // 设置选项，使对话框显示透明度选择
    QColor color = InPageUi::pickColor(otherIniColor("MemoryDisplay/Color_Background", QColor(15,22,36,170)), true);
    if (color.isValid())
    {
        IniManager::instance()->setValue("MemoryDisplay/Color_Background",color);
        Q_EMIT dApp->setMemoryBackgroundColor(color);
        refreshColorUi();
    }
}


/**
 * @brief 响应界面元素「selectBtn cpu 2」点击的槽函数：持久化配置
 */
void OtherSetDialog::on_selectBtn_cpu_2_clicked()
{
    // 设置选项，使对话框显示透明度选择
    QColor color = InPageUi::pickColor(otherIniColor("CpuDisplay/Color_Font", QColor(243,247,253)), true);
    if (color.isValid())
    {
        IniManager::instance()->setValue("CpuDisplay/Color_Font",color);
        Q_EMIT dApp->setCpuFontColor(color);
        refreshColorUi();
    }
}


/**
 * @brief 响应界面元素「selectBtn cpu 3」点击的槽函数：持久化配置
 */
void OtherSetDialog::on_selectBtn_cpu_3_clicked()
{
    // 设置选项，使对话框显示透明度选择
    QColor color = InPageUi::pickColor(otherIniColor("CpuDisplay/Color_Background", QColor(15,22,36,170)), true);
    if (color.isValid())
    {
        IniManager::instance()->setValue("CpuDisplay/Color_Background",color);
        Q_EMIT dApp->setCpuBackgroundColor(color);
        refreshColorUi();
    }

}



/**
 * @brief 响应界面元素「checkBoxNetworkVisible」开关状态变化的槽函数：持久化配置
 * @param checked 选中状态
 */
void OtherSetDialog::on_checkBoxNetworkVisible_toggled(bool checked)
{
    IniManager::instance()->setValue("NetworkDisplay/Visible", checked);
    Q_EMIT dApp->setNetworkVisible(checked);
}

/**
 * @brief 响应界面元素「x network」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_x_network_editingFinished()
{
    applyOffsetEdit(LayoutGeometry::WidgetKind::Network, true, ui->x_network->text().toInt());
}

/**
 * @brief 响应界面元素「y network」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_y_network_editingFinished()
{
    applyOffsetEdit(LayoutGeometry::WidgetKind::Network, false, ui->y_network->text().toInt());
}

/**
 * @brief 响应界面元素「selectBtn networkUp」点击的槽函数：持久化配置
 */
void OtherSetDialog::on_selectBtn_networkUp_clicked()
{
    QColor color = InPageUi::pickColor(otherIniColor("NetworkDisplay/Color_Up", QColor(52,211,153)), false);
    int sliderValue = ui->trSlider_network->value();
    if (color.isValid())
    {
        color.setAlpha(sliderValue);
        IniManager::instance()->setValue("NetworkDisplay/Color_Up",color);
        Q_EMIT dApp->setNetworkUpFontColor(color);
        refreshColorUi();
    }
}

/**
 * @brief 响应界面元素「selectBtn networkDown」点击的槽函数：持久化配置
 */
void OtherSetDialog::on_selectBtn_networkDown_clicked()
{
    QColor color = InPageUi::pickColor(otherIniColor("NetworkDisplay/Color_Down", QColor(56,189,248)), false);
    int sliderValue = ui->trSlider_network->value();
    if (color.isValid())
    {
        color.setAlpha(sliderValue);
        IniManager::instance()->setValue("NetworkDisplay/Color_Down",color);
        Q_EMIT dApp->setNetworkDownFontColor(color);
        refreshColorUi();
    }
}

/**
 * @brief 响应界面元素「trSlider network」滑杆释放的槽函数：持久化配置
 */
void OtherSetDialog::on_trSlider_network_sliderReleased()
{
    {
        QColor color = QColor(52,211,153);
        QVariant variantColor = IniManager::instance()->value("NetworkDisplay/Color_Up",color);
        if (variantColor.canConvert<QColor>()) {
            color = variantColor.value<QColor>();
        } else {
            color = QColor(170,255,255);
        }

        int sliderValue = ui->trSlider_network->value();
        if (color.isValid())
        {
            color.setAlpha(sliderValue);
            IniManager::instance()->setValue("NetworkDisplay/Color_Up",color);
            Q_EMIT dApp->setNetworkUpFontColor(color);
        }
    }

    {
        QColor color = QColor(56,189,248);
        QVariant variantColor = IniManager::instance()->value("NetworkDisplay/Color_Down",color);
        if (variantColor.canConvert<QColor>()) {
            color = variantColor.value<QColor>();
        } else {
            color = QColor(170,255,255);
        }

        int sliderValue = ui->trSlider_network->value();
        if (color.isValid())
        {
            color.setAlpha(sliderValue);
            IniManager::instance()->setValue("NetworkDisplay/Color_Down",color);
            Q_EMIT dApp->setNetworkDownFontColor(color);
        }
    }

}

/**
 * @brief 响应界面元素「width network」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_width_network_editingFinished()
{
    if (ui->width_network->text().toInt() <= 0) ui->width_network->setText(QStringLiteral("460"));
    IniManager::instance()->setValue("NetworkDisplay/Width",ui->width_network->text().toInt());
    Q_EMIT dApp->setNetworkSize(ui->width_network->text().toInt(),ui->height_network->text().toInt());
}

/**
 * @brief 响应界面元素「height network」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_height_network_editingFinished()
{
    if (ui->height_network->text().toInt() <= 0) ui->height_network->setText(QStringLiteral("112"));
    IniManager::instance()->setValue("NetworkDisplay/Height",ui->height_network->text().toInt());
    Q_EMIT dApp->setNetworkSize(ui->width_network->text().toInt(),ui->height_network->text().toInt());
}

