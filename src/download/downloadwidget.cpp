#include "downloadwidget.h"
#include "ui_downloadwidget.h"
#include <QDesktopServices>
#include <QIcon>
#include <QUrl>
#include <QScreen>
#include "utils/customtitlebar.h"

DownloadWidget::DownloadWidget(QWidget *parent, bool embedded) :
    QWidget(parent),
    ui(new Ui::DownloadWidget),
    m_embedded(embedded)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    if (m_embedded) {
        setMinimumSize(720, 320);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    } else {
        setFixedSize(760, 340);
    }

    // ---- QSS v2：图标与变体 ----
    ui->label_headerIcon->setPixmap(QIcon(":/icons/download.svg").pixmap(16, 16));
    ui->label_bannerIcon->setPixmap(QIcon(":/icons/info.svg").pixmap(16, 16));
    ui->btnCloseX->setIcon(QIcon(":/icons/close.svg"));
    ui->btnCloseX->setIconSize(QSize(14, 14));
    ui->loadBtn->setIcon(QIcon(":/icons/external-white.svg"));
    ui->loadBtn->setIconSize(QSize(15, 15));
    const auto closeAction = [this]() {
        if (m_embedded) {
            Q_EMIT backRequested();
        } else {
            close();
        }
    };
    connect(ui->btnCloseX, &QPushButton::clicked, this, closeAction);
    connect(ui->closeBtn, &QPushButton::clicked, this, closeAction);

    ui->comboBox->addItem("https://livewallp.com/");
    ui->comboBox->addItem("https://zhutix.com/animated/");
    ui->comboBox->addItem("https://livewallpaper.giantapp.cn/wallpapers");
    ui->comboBox->addItem("https://mylivewallpapers.com/");
    ui->comboBox->addItem("https://www.livewallpaperpc.com/");
    ui->comboBox->addItem("https://wallpaperwaifu.com/");
    ui->comboBox->addItem("https://www.videezy.com/");
    ui->comboBox->addItem("https://www.pexels.com/videos/");
    ui->comboBox->addItem("https://pixabay.com/videos/");
    ui->comboBox->addItem("https://coverr.co/");
    ui->comboBox->addItem("https://www.videvo.net/");
    QLocale locale = QLocale::system();
    QString language = locale.name();
    if (language == "zh_CN") {
        // 当前语言环境是中文
        ui->comboBox->setCurrentIndex(1);
    } else {
        // 当前语言环境不是中文
        ui->comboBox->setCurrentIndex(0);
    }
    setWindowTitle(tr("下载渠道"));
    if (m_embedded) {
        // 嵌入右侧显示区：不再安装独立窗口标题栏，右上角关闭按钮改为返回
        ui->btnCloseX->hide();
    } else {
        FramelessWindowHelper::install(this, windowTitle());
    }
}

DownloadWidget::~DownloadWidget()
{
    delete ui;
}

/**
 * @brief 响应界面元素「loadBtn」点击的槽函数
 */
void DownloadWidget::on_loadBtn_clicked()
{
    QUrl url(ui->comboBox->currentText());
    QDesktopServices::openUrl(url);
}
