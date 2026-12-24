#include "othersetdialog.h"
#include "ui_othersetdialog.h"
#include "ini/inimanager.h"
#include "application.h"
#include "utils/customtitlebar.h"
#include "utils/inpageui.h"
#include <QColorDialog>
#include <QIcon>
#include <QLabel>
#include <QStyle>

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
    setFixedSize(1040, 670);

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

    // 卡片 / 无卡片开关（先阻断信号再回填，避免打开页面时误触发保存与广播）
    const bool cardEnabled = IniManager::instance()->value("MonitorStyle/CardEnabled", true).toBool();
    if (ui->checkBoxCardMode) {
        ui->checkBoxCardMode->blockSignals(true);
        ui->checkBoxCardMode->setChecked(cardEnabled);
        ui->checkBoxCardMode->blockSignals(false);
    }
    ui->selectBtn_cpu_3->setEnabled(cardEnabled);
    ui->selectBtn_memory_3->setEnabled(cardEnabled);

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

    this->setWindowTitle(tr("其他显示控件"));

    connect(ui->trSlider, &QSlider::valueChanged, this, &OtherSetDialog::updateTransparencyLabels);
    connect(ui->trSlider_cpu, &QSlider::valueChanged, this, &OtherSetDialog::updateTransparencyLabels);
    connect(ui->trSlider_memory, &QSlider::valueChanged, this, &OtherSetDialog::updateTransparencyLabels);
    connect(ui->trSlider_network, &QSlider::valueChanged, this, &OtherSetDialog::updateTransparencyLabels);
    refreshColorUi();
    updateTransparencyLabels();
    if (!m_embedded) {
        FramelessWindowHelper::install(this, windowTitle());
    }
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
    IniManager::instance()->setValue("TimeDisplay/X",ui->x->text().toInt());
    Q_EMIT dApp->setTimeMove(ui->x->text().toInt(),ui->y->text().toInt());
}


/**
 * @brief 响应界面元素「y」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_y_editingFinished()
{
    IniManager::instance()->setValue("TimeDisplay/Y",ui->y->text().toInt());
    Q_EMIT dApp->setTimeMove(ui->x->text().toInt(),ui->y->text().toInt());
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
 * @brief 响应界面元素「checkBoxCardMode」开关：卡片背景 / 无卡片纯字切换（四个控件共用）
 */
void OtherSetDialog::on_checkBoxCardMode_toggled(bool checked)
{
    IniManager::instance()->setValue("MonitorStyle/CardEnabled", checked);
    Q_EMIT dApp->setMonitorCardEnabled(checked);
    if (ui->selectBtn_cpu_3) ui->selectBtn_cpu_3->setEnabled(checked);
    if (ui->selectBtn_memory_3) ui->selectBtn_memory_3->setEnabled(checked);
}
/**
 * @brief 响应界面元素「x memory」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_x_memory_editingFinished()
{
    IniManager::instance()->setValue("MemoryDisplay/X",ui->x_memory->text().toInt());
    Q_EMIT dApp->setMemoryMove(ui->x_memory->text().toInt(),ui->y_memory->text().toInt());
}

/**
 * @brief 响应界面元素「y memory」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_y_memory_editingFinished()
{
    IniManager::instance()->setValue("MemoryDisplay/Y",ui->y_memory->text().toInt());
    Q_EMIT dApp->setMemoryMove(ui->x_memory->text().toInt(),ui->y_memory->text().toInt());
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
    IniManager::instance()->setValue("CpuDisplay/X",ui->x_cpu->text().toInt());
    Q_EMIT dApp->setCpuMove(ui->x_cpu->text().toInt(),ui->y_cpu->text().toInt());
}

/**
 * @brief 响应界面元素「y cpu」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_y_cpu_editingFinished()
{
    IniManager::instance()->setValue("CpuDisplay/Y",ui->y_cpu->text().toInt());
    Q_EMIT dApp->setCpuMove(ui->x_cpu->text().toInt(),ui->y_cpu->text().toInt());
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
    IniManager::instance()->setValue("NetworkDisplay/X",ui->x_network->text().toInt());
    Q_EMIT dApp->setNetworkMove(ui->x_network->text().toInt(),ui->y_network->text().toInt());
}

/**
 * @brief 响应界面元素「y network」编辑完成的槽函数：持久化配置
 */
void OtherSetDialog::on_y_network_editingFinished()
{
    IniManager::instance()->setValue("NetworkDisplay/Y",ui->y_network->text().toInt());
    Q_EMIT dApp->setNetworkMove(ui->x_network->text().toInt(),ui->y_network->text().toInt());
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

