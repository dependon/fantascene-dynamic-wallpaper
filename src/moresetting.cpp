/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * Author:     LiuMingHang <liuminghang0821@gmail.com>
 *
 * Maintainer: LiuMingHang <liuminghang0821@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "moresetting.h"
#include <QHBoxLayout>
#include <QFrame>
#include <QLineEdit>
#include <QComboBox>
#include "ui_moresetting.h"
#include "application.h"
#include "utils/customtitlebar.h"
#include "utils/inpageui.h"
#include "othertools/backuppanel.h"
#include "othertools/playbackpolicypanel.h"
#include "othertools/rendereffectspanel.h"
#include "othertools/slideshowpanel.h"

#include <QTimer>
#include <QDBusInterface>
#include <QDBusPendingCall>
#include <QMessageBox>
#include <QIcon>
#include <QFileDialog>
#include "ini/inimanager.h"
MoreSetting::MoreSetting(QWidget *parent, bool embedded) :
    QWidget(parent),
    ui(new Ui::MoreSetting),
    m_embedded(embedded)
{
    ui->setupUi(this);
    ui->fpsbox->setItemData(0, QStringLiteral("default"));
    for (int i = 0; i < ui->hwdecBox->count(); ++i) {
        if (ui->hwdecBox->itemText(i) == QLatin1String("other")) {
            ui->hwdecBox->setItemData(i, QStringLiteral("other"));
        }
    }
    for (int i = 0; i < ui->voBox->count(); ++i) {
        if (ui->voBox->itemText(i) == QLatin1String("other")) {
            ui->voBox->setItemData(i, QStringLiteral("other"));
        }
    }
    setAttribute(Qt::WA_StyledBackground, true);
    if (m_embedded) {
        setMinimumSize(960, 600);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        if (QHBoxLayout *body = qobject_cast<QHBoxLayout *>(ui->bodyLayout)) {
            body->setStretch(0, 1);
            body->setStretch(1, 1);
        }
        // 行内标签与控件紧凑相邻，控件宽度随列宽自适应但有上限；多余空间由行尾吸收
        auto tightenRows = [](QWidget *card) {
            QLayout *root = card ? card->layout() : nullptr;
            if (!root)
                return;
            for (int i = 0; i < root->count(); ++i) {
                QHBoxLayout *row = qobject_cast<QHBoxLayout *>(root->itemAt(i)->layout());
                if (!row)
                    continue;
                bool hasControl = false;
                for (int j = 0; j < row->count(); ++j) {
                    if (QWidget *w = row->itemAt(j)->widget()) {
                        if (QComboBox *combo = qobject_cast<QComboBox *>(w)) {
                            combo->setMinimumWidth(220);
                            combo->setMaximumWidth(280);
                            hasControl = true;
                        } else if (QLineEdit *edit = qobject_cast<QLineEdit *>(w)) {
                            edit->setMaximumWidth(280);
                            hasControl = true;
                        }
                    }
                }
                if (hasControl)
                    row->addStretch(1);
            }
        };
        tightenRows(ui->cardPlay);
        tightenRows(ui->cardDesktop);
        tightenRows(ui->cardLang);
        tightenRows(ui->cardPaths);
    } else {
        resize(1000, 640);
    }
    this->setWindowTitle(tr("高级设置"));

    // ---- QSS v2：图标与变体 ----
    ui->moreIcon->setPixmap(QIcon(":/icons/sliders.svg").pixmap(18, 18));
    ui->moreIcon->setProperty("role", "bigIcon");
    ui->moreClose->setProperty("variant", "ghost");
    ui->moreClose->setIcon(QIcon(":/icons/close.svg"));
    ui->moreClose->setIconSize(QSize(15, 15));
    ui->playIcon->setPixmap(QIcon(":/icons/pulse.svg").pixmap(16, 16));
    ui->langIcon->setPixmap(QIcon(":/icons/nav-settings.svg").pixmap(16, 16));
    ui->desktopIcon->setPixmap(QIcon(":/icons/nav-local.svg").pixmap(16, 16));
    ui->pathsIcon->setPixmap(QIcon(":/icons/folder.svg").pixmap(16, 16));
    ui->okBtn->setProperty("variant", "primary");
    ui->okBtn->setIcon(QIcon(":/icons/check-white.svg"));
    ui->okBtn->setIconSize(QSize(15, 15));
    ui->btn_path1->setProperty("variant", "ghost");
    ui->btn_path2->setProperty("variant", "ghost");
    ui->btn_path1->setIcon(QIcon(":/icons/folder.svg"));
    ui->btn_path2->setIcon(QIcon(":/icons/folder.svg"));
    ui->btn_path1->setIconSize(QSize(16, 16));
    ui->btn_path2->setIconSize(QSize(16, 16));
    ui->setWorkPaper->setIcon(QIcon(":/icons/check.svg"));
    ui->setWorkPaper_2->setIcon(QIcon(":/icons/refresh.svg"));
    ui->setWorkPaper->setIconSize(QSize(15, 15));
    ui->setWorkPaper_2->setIconSize(QSize(15, 15));

    connect(ui->moreClose, &QPushButton::clicked, this, [this]() {
        if (m_embedded) {
            Q_EMIT backRequested();
        } else {
            close();
        }
    });
    connect(ui->desktop_transparency, &QSlider::valueChanged, this, [this](int v) {
        ui->label_desktopValue->setText(QString::number(v) + "%");
    });
    connect(ui->back_transparency, &QSlider::valueChanged, this, [this](int v) {
        ui->label_backValue->setText(QString::number(v) + "%");
    });
    connect(ui->btn_path1, &QPushButton::clicked, this, [this]() {
        InPageUi::FileRequest req;
        req.preset = InPageUi::FileRequest::Preset::WallpaperVideo;
        req.startDir = ui->DefaultPath1Edit->text();
        QString path = InPageUi::pickFile(this, req);
        if (!path.isEmpty())
            ui->DefaultPath1Edit->setText(path);
    });
    connect(ui->btn_path2, &QPushButton::clicked, this, [this]() {
        InPageUi::FileRequest req;
        req.preset = InPageUi::FileRequest::Preset::WallpaperVideo;
        req.startDir = ui->DefaultPath2Edit->text();
        QString path = InPageUi::pickFile(this, req);
        if (!path.isEmpty())
            ui->DefaultPath2Edit->setText(path);
    });

    m_languageMap["en"] = u8"English";
    m_languageMap["zh_CN"] = u8"中文";
    m_languageMap["zh_TW"] = u8"繁體中文(中国台湾)";
    m_languageMap["zh_HK"] = u8"繁體中文(中国香港)";
    m_languageMap["es"] = u8"Español";
    m_languageMap["pl"] = u8"Polski";
    m_languageMap["ja"] = u8"日本語";
    m_languageMap["de"] = u8"Deutsch";
    m_languageMap["ko"] = u8"한국어";
    m_languageMap["it"] = u8"Italiano";
    m_languageMap["fr"] = u8"Français";
    m_languageMap["ru"] = u8"Русский";
    m_languageMap["pt"] = u8"Português";
    m_languageMap["pt_BR"] = u8"Português (Brasil)";
    m_languageMap["fi"] = u8"Suomi";
    m_languageMap["vi"] = u8"Tiếng Việt";
    m_languageMap["tr"] = u8"Türkçe";
    m_languageMap["th"] = u8"ภาษาไทย";
    m_languageMap["hu"] = u8"Magyar";
    m_languageMap["sv"] = u8"Svenska";
    m_languageMap["sk"] = u8"Slovenčina";
    m_languageMap["ro"] = u8"Română";
    m_languageMap["ms"] = u8"Bahasa Melayu";
    m_languageMap["nl"] = u8"Nederlands";
    m_languageMap["et"] = u8"Eesti keel";
    m_languageMap["bg"] = u8"Български";
    m_languageMap["cs"] = u8"Čeština";
    m_languageMap["da"] = u8"Dansk sprog";
    m_languageMap["el"] = u8"Ελληνική γλώσσα";

    // 播放策略分组：三张卡片（全屏自动暂停 / 电池省电 / 锁屏与休眠）
    m_policyPanel = new PlaybackPolicyPanel(this);
    ui->policyHostLayout->addWidget(m_policyPanel);
    if (dApp) {
        connect(dApp, &Application::presenceChanged, this, [this]() {
            refreshPolicyPresence();
        });
        refreshPolicyPresence();
    }

    // 配置备份卡片：导入/撤销后刷新播放策略面板
    m_backupPanel = new BackupPanel(this);
    ui->backupHostLayout->addWidget(m_backupPanel);
    connect(m_backupPanel, &BackupPanel::settingsApplied, this, [this]() {
        if (m_policyPanel)
            m_policyPanel->reload();
        if (m_renderPanel)
            m_renderPanel->reload();
        if (m_slideshowPanel)
            m_slideshowPanel->reload();
        refreshPolicyPresence();
    });

    // 画面增强（填充方式 + 效果滑杆）与图片轮播（素材库）
    m_renderPanel = new RenderEffectsPanel(this);
    ui->renderHostLayout->addWidget(m_renderPanel);
    m_slideshowPanel = new SlideshowPanel(this);
    ui->slideshowHostLayout->addWidget(m_slideshowPanel);

    setLanguageCombox();
    if (m_embedded) {
        // 嵌入右侧显示区：不再安装独立窗口标题栏，右上角关闭按钮改为返回
        ui->moreClose->hide();
    } else {
        FramelessWindowHelper::install(this, windowTitle());
    }
}

MoreSetting::~MoreSetting()
{
    delete ui;
}

void MoreSetting::refreshPolicyPresence()
{
    if (m_policyPanel && dApp)
        m_policyPanel->setPresence(dApp->presenceStatus());
}

/**
 * @brief 加载设置数据到界面控件
 * @param data 数据
 */
void MoreSetting::setData(const MoreSetData &data)
{
    if (data.fps != 0) {
        ui->fpsbox->setCurrentText(QString::number(data.fps));
    } else {
        int defaultFpsIndex = ui->fpsbox->findData(QStringLiteral("default"));
        if (defaultFpsIndex >= 0) {
            ui->fpsbox->setCurrentIndex(defaultFpsIndex);
        }
    }
    if (data.hwdec.contains("gpu")  ||
            data.hwdec.contains("vaapi")  ||
            data.hwdec.contains("vdpau")  ||
            data.hwdec.contains("none")  ||
            data.hwdec.contains("auto")
       ) {
        ui->hwdecEdit->hide();
        ui->hwdecBox->setCurrentText(data.hwdec);
    } else {
        int otherIndex = ui->hwdecBox->findData(QStringLiteral("other"));
        if (otherIndex >= 0) {
            ui->hwdecBox->setCurrentIndex(otherIndex);
        }
        ui->hwdecEdit->setText(data.hwdec);
        // 自定义参数时确保输入框可见（例如从标准参数重新回填已保存的自定义值）
        ui->hwdecEdit->show();
    }

    if (data.vo == "libmpv"  ||
        data.vo == ""  ||
        data.vo == "opengl"  ||
        data.vo == "opengl-cb"
        ) 
	{
        ui->voEdit->hide();
        ui->voBox->setCurrentText(data.vo);
    } else {
        int otherIndex = ui->voBox->findData(QStringLiteral("other"));
        if (otherIndex >= 0) {
            ui->voBox->setCurrentIndex(otherIndex);
        }
        ui->voEdit->setText(data.vo);
        ui->voEdit->show();
    }


    ui->desktopShowSwitch->setChecked(data.isShowDesktopIcon);
    ui->topSwitch->setChecked(data.isTop);
    ui->eventSwitch->setChecked(data.isEventPenetration);
    ui->label_name->setText(dApp->m_currentDesktopName);
    ui->desktop_transparency->setValue(dApp->m_moreData.m_DesktopTransparency *100.0);
    ui->back_transparency->setValue(dApp->m_moreData.m_WallpaperTransparency *100.0);

    ui->fontBox->setCurrentText(dApp->m_moreData.fontColor);
    ui->langbox->setCurrentText(m_languageMap.value(dApp->m_moreData.language));

    ui->check_deepin->setChecked(dApp->m_isDDE23);

    int videoPlugin = IniManager::instance()->value("Media/CurrentPlugin",0).toInt();
    ui->comboxVideoPlugin->setCurrentIndex(videoPlugin);

    // themeBox 的显示文本会被翻译，这里按索引（0=dark, 1=white）设置
    ui->themeBox->setCurrentIndex(data.theme == "white" ? 1 : 0);

    ui->DefaultPath1Edit->setText(data.defaultPath1);
    ui->DefaultPath2Edit->setText(data.defaultPath2);
}

/**
 * @brief 初始化语言下拉框并选中当前语言
 */
void MoreSetting::setLanguageCombox()
{

    for (const QString &file : m_languageMap) {
        ui->langbox->addItem(file);
    }
}

/**
 * @brief 处理 Qt 事件（主要是语言/主题变更事件）
 * @param event 事件
 */
void MoreSetting::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        ui->retranslateUi(this);
    }
    QWidget::changeEvent(event);
}

/**
 * @brief 响应界面元素「okBtn」点击的槽函数
 */
void MoreSetting::on_okBtn_clicked()
{
    dApp->m_moreData.fps = ui->fpsbox->currentText().toInt();
    //    dApp->setMpvValue("correct-pts", "no");
    dApp->m_moreData.fps = ui->fpsbox->currentText().toInt();
    if (ui->fpsbox->currentData().toString() != QLatin1String("default")) {
        dApp->setMpvValue("fps", ui->fpsbox->currentText());
    } else {
        dApp->setMpvValue("fps", "0");
    }

    if (ui->hwdecBox->currentData().toString() == QLatin1String("other")) {
        dApp->m_moreData.hwdec = ui->hwdecEdit->text();
    } else {
        dApp->m_moreData.hwdec = ui->hwdecBox->currentText();
    }

    if (ui->voBox->currentData().toString() == QLatin1String("other")) {
        dApp->m_moreData.vo = ui->voEdit->text();
    } else {
        dApp->m_moreData.vo = ui->voBox->currentText();
    }

    dApp->m_moreData.isShowDesktopIcon = ui->desktopShowSwitch->isChecked();

    if (ui->topSwitch->isChecked()) {
        if(dApp->m_moreData.isTop!= true)
        {
            Q_EMIT dApp->sigWallpaperTopChanged(true);
        }
        dApp->m_moreData.isTop = true;
    } else {
        if(dApp->m_moreData.isTop!= false)
        {
            Q_EMIT dApp->sigWallpaperTopChanged(false);
        }
        dApp->m_moreData.isTop = false;
    }
    if (ui->eventSwitch->isChecked()) {
        if(dApp->m_moreData.isEventPenetration!= true)
        {
            Q_EMIT dApp->sigWallpaperEventChanged(true);
        }
        dApp->m_moreData.isEventPenetration = true;
    } else {
        if(dApp->m_moreData.isEventPenetration!= false)
        {
            Q_EMIT dApp->sigWallpaperEventChanged(false);
        }
        dApp->m_moreData.isEventPenetration = false;
    }

    if (dApp->m_moreData.fontColor != ui->fontBox->currentText()) {
        InPageUi::info(tr("Tips"), tr("The text color change will take effect after restarting this software!"));
    }
    dApp->m_moreData.fontColor = ui->fontBox->currentText();
    dApp->m_moreData.language  = m_languageMap.key(ui->langbox->currentText());

    const int index = ui->themeBox->currentIndex();
    const QString theme = (index == 1) ? QStringLiteral("white") : QStringLiteral("dark");
    if (dApp->m_moreData.theme != theme) {
        InPageUi::info(tr("Tips"), tr("The theme change will take effect after restarting this software!"));
    }
    dApp->m_moreData.theme = theme;
    dApp->m_moreData.defaultPath1 = ui->DefaultPath1Edit->text();
    dApp->m_moreData.defaultPath2 = ui->DefaultPath2Edit->text();

    IniManager::instance()->setValue("WallPaper/theme", theme);
    IniManager::instance()->setValue("WallPaper/defaultPath1",ui->DefaultPath1Edit->text());
    IniManager::instance()->setValue("WallPaper/defaultPath2",ui->DefaultPath2Edit->text());

    Q_EMIT dApp->moreSettingSave();

    dApp->setSpecialDesktop();

    const int pluginIndex = ui->comboxVideoPlugin->currentIndex();
    const int savedPlugin = IniManager::instance()->value("Media/CurrentPlugin", 0).toInt();
    IniManager::instance()->setValue("Media/CurrentPlugin", pluginIndex);
    // 仅在播放器后端真正切换时才重建，否则会销毁正在播放的 MpvWidget
    // 且在 OpenGL 渲染上下文建立前 loadfile，导致黑屏
    if (pluginIndex != savedPlugin) {
        VideoWidgetType type = VideoWidgetType(pluginIndex);
        dApp->sigSetMeidaType(type);
    }

    if (m_embedded) {
        Q_EMIT backRequested();
    } else {
        close();
    }
}

/**
 * @brief 响应界面元素「cancelBtn」点击的槽函数
 */
void MoreSetting::on_cancelBtn_clicked()
{
    if (m_embedded) {
        Q_EMIT backRequested();
    } else {
        close();
    }
}

/**
 * @brief 响应界面元素「hwdecBox」选中的槽函数
 * @param arg1 参数一
 */
void MoreSetting::on_hwdecBox_activated(int index)
{
    // Qt6 QComboBox 仅提供 activated(int)，槽函数须用 int 签名才能自动连接
    const QString data = ui->hwdecBox->itemData(index >= 0 ? index : ui->hwdecBox->currentIndex()).toString();
    if (data == QLatin1String("other")) {
        ui->hwdecEdit->show();
    } else {
        ui->hwdecEdit->hide();
    }
}


/**
 * @brief 响应界面元素「desktop transparency」数值变化的槽函数：持久化配置
 * @param value 值
 */
void MoreSetting::on_desktop_transparency_valueChanged(int value)
{
    double dop = (double)value/100.0;
    dApp->changePidOpacity(dop);
    dApp->m_moreData.m_DesktopTransparency = dop;
    IniManager::instance()->setValue("WallPaper/DesktopTransparency",QString::number(dop));

}

/**
 * @brief 响应界面元素「back transparency」数值变化的槽函数：持久化配置
 * @param value 值
 */
void MoreSetting::on_back_transparency_valueChanged(int value)
{
    double dop = (double)value/100.0;
    dApp->changeMeOpacity(dop);
    dApp->m_moreData.m_WallpaperTransparency = dop;
    IniManager::instance()->setValue("WallPaper/WallpaperTransparency",QString::number(dop));
}

/**
 * @brief 响应界面元素「voBox」当前文本变化的槽函数
 * @param arg1 参数一
 */
void MoreSetting::on_voBox_currentTextChanged(const QString &arg1)
{
    Q_UNUSED(arg1);
    if (ui->voBox->currentData().toString() == QLatin1String("other")) {
        ui->voEdit->show();
    } else {
        ui->voEdit->hide();
    }
}


/**
 * @brief 响应界面元素「check deepin」状态变化的槽函数
 * @param arg1 参数一
 */
void MoreSetting::on_check_deepin_stateChanged(int arg1)
{
    dApp->m_isDDE23 = ui->check_deepin->isChecked();
}


/**
 * @brief 响应界面元素「setWorkPaper」点击的槽函数：文件操作，DBus 通信
 */
void MoreSetting::on_setWorkPaper_clicked()
{
    QDBusInterface iface("com.deepin.daemon.Appearance",
                         "/com/deepin/daemon/Appearance",
                         "com.deepin.daemon.Appearance",
                         QDBusConnection::sessionBus());
    //dde25更新了接口
    QDBusInterface iface2("org.deepin.dde.Appearance1",
                          "/org/deepin/dde/Appearance1",
                          "org.deepin.dde.Appearance1",
                          QDBusConnection::sessionBus());
    if(QFile::exists("/usr/share/fantascene-dynamic-wallpaper/normal/touming.png"))
    {
        iface.asyncCall("SetCurrentWorkspaceBackground", "/usr/share/fantascene-dynamic-wallpaper/normal/touming.png");
        iface2.asyncCall("SetCurrentWorkspaceBackground", "/usr/share/fantascene-dynamic-wallpaper/normal/touming.png");
    }
    else if(QFile::exists("/usr/share/fantascene-dynamic-wallpaper/normal/deepin/touming.png"))
    {
        iface.asyncCall("SetCurrentWorkspaceBackground", "/usr/share/fantascene-dynamic-wallpaper/normal/deepin/touming.png");
        iface2.asyncCall("SetCurrentWorkspaceBackground", "/usr/share/fantascene-dynamic-wallpaper/normal/deepin/touming.png");
    }

}


/**
 * @brief 响应界面元素「setWorkPaper 2」点击的槽函数：DBus 通信
 */
void MoreSetting::on_setWorkPaper_2_clicked()
{
    QDBusInterface iface("com.deepin.daemon.Appearance",
                         "/com/deepin/daemon/Appearance",
                         "com.deepin.daemon.Appearance",
                         QDBusConnection::sessionBus());
    iface.asyncCall("SetCurrentWorkspaceBackground", "");

    //dde25更新了接口
    QDBusInterface iface2("org.deepin.dde.Appearance1",
                          "/org/deepin/dde/Appearance1",
                          "org.deepin.dde.Appearance1",
                          QDBusConnection::sessionBus());
    iface2.asyncCall("SetCurrentWorkspaceBackground", "");

}


/**
 * @brief 响应界面元素「comboxVideoPlugin」当前索引变化的槽函数
 * @param index 索引
 */
void MoreSetting::on_comboxVideoPlugin_currentIndexChanged(int index)
{

    switch (index) {
    case 0:
        ui->label_FPS->setVisible(true);
        ui->label_Decoder->setVisible(true);
        ui->label_vo->setVisible(true);

        ui->hwdecBox->setVisible(true);
        ui->fpsbox->setVisible(true);
        ui->voBox->setVisible(true);
        if (ui->hwdecBox->currentData().toString() == QLatin1String("other"))
        {
            ui->hwdecEdit->setVisible(true);
        }
        if (ui->voBox->currentData().toString() == QLatin1String("other"))
        {
            ui->voEdit->setVisible(true);
        }

        break;
    case 1:
        ui->label_FPS->setVisible(false);
        ui->label_Decoder->setVisible(false);
        ui->label_vo->setVisible(false);

        ui->hwdecBox->setVisible(false);
        ui->fpsbox->setVisible(false);
        ui->voBox->setVisible(false);

        ui->hwdecEdit->setVisible(false);
        ui->voEdit->setVisible(false);
        break;
    default:
        break;
    }
}

