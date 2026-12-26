#include "helpdialog.h"
#include "ui_helpdialog.h"

#include <QDesktopServices>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QUrl>
#include "utils/customtitlebar.h"

namespace {
QPushButton *makeLinkRow(QWidget *parent, const QString &iconPath, const QString &title,
                         const QString &url, int maxUrlWidth)
{
    QPushButton *row = new QPushButton(parent);
    row->setProperty("role", "linkRow");
    row->setCursor(Qt::PointingHandCursor);

    QLabel *icon = new QLabel(row);
    icon->setPixmap(QIcon(iconPath).pixmap(15, 15));
    icon->setFixedSize(16, 16);
    icon->setAttribute(Qt::WA_TransparentForMouseEvents);

    QLabel *name = new QLabel(title, row);
    name->setObjectName("linkTitle");
    name->setAttribute(Qt::WA_TransparentForMouseEvents);

    QLabel *urlLabel = new QLabel(row);
    urlLabel->setObjectName("linkUrl");
    urlLabel->setToolTip(url);
    urlLabel->setText(urlLabel->fontMetrics().elidedText(url, Qt::ElideMiddle, maxUrlWidth));
    urlLabel->setAttribute(Qt::WA_TransparentForMouseEvents);

    QLabel *ext = new QLabel(row);
    ext->setPixmap(QIcon(":/icons/external.svg").pixmap(14, 14));
    ext->setFixedSize(14, 14);
    ext->setAttribute(Qt::WA_TransparentForMouseEvents);

    QHBoxLayout *layout = new QHBoxLayout(row);
    layout->setContentsMargins(10, 0, 10, 0);
    layout->setSpacing(8);
    layout->addWidget(icon);
    layout->addWidget(name);
    layout->addStretch();
    layout->addWidget(urlLabel);
    layout->addWidget(ext);

    QObject::connect(row, &QPushButton::clicked, row, [url]() {
        QDesktopServices::openUrl(QUrl(url));
    });
    return row;
}
}

HelpDialog::HelpDialog(QWidget *parent, bool embedded) :
    QDialog(parent),
    ui(new Ui::HelpDialog),
    m_embedded(embedded)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    if (m_embedded) {
        setMinimumSize(580, 560);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    } else {
        setFixedSize(600, 640);
    }
    this->setWindowTitle(tr("帮助"));

    // ---- QSS v2：图标与变体 ----
    ui->label_headerIcon->setPixmap(QIcon(":/icons/help.svg").pixmap(16, 16));
    ui->btnCloseX->setIcon(QIcon(":/icons/close.svg"));
    ui->btnCloseX->setIconSize(QSize(14, 14));
    ui->label_linkIcon->setPixmap(QIcon(":/icons/link.svg").pixmap(15, 15));
    ui->label_aboutIcon->setPixmap(QIcon(":/icons/info.svg").pixmap(15, 15));
    ui->qqIcon->setPixmap(QIcon(":/icons/chat.svg").pixmap(18, 18));
    connect(ui->btnCloseX, &QPushButton::clicked, this, [this]() {
        if (m_embedded) {
            Q_EMIT backRequested();
        } else {
            close();
        }
    });

    // 项目链接行：保留原有全部链接
    ui->linksLayout->addWidget(makeLinkRow(this, ":/icons/spark.svg", tr("官网"),
                                           QStringLiteral("https://www.fantacy.online/"), 250));
    ui->linksLayout->addWidget(makeLinkRow(this, ":/icons/download.svg", tr("最新版下载"),
                                           QStringLiteral("https://software.opensuse.org//download.html?project=home%3Aliuminghang&package=fantascene-dynamic-wallpaper"), 250));
    QPushButton *ghReleaseRow = makeLinkRow(this, ":/icons/download.svg", tr("GitHub 滚动最新版"),
                                           QStringLiteral("https://github.com/dependon/fantascene-dynamic-wallpaper/releases"), 250);
    ghReleaseRow->setObjectName(QStringLiteral("btnGithubRollingRelease"));
    ghReleaseRow->setToolTip(tr("GitHub 自动构建的滚动最新发行版本下载：") + QStringLiteral("\nhttps://github.com/dependon/fantascene-dynamic-wallpaper/releases"));
    ui->linksLayout->addWidget(ghReleaseRow);
    QLabel *ghBuildHint = new QLabel(tr("GitHub 自动构建滚动最新发行版本（含 deb 与 AppImage）。"), this);
    ghBuildHint->setProperty("role", "hint");
    ghBuildHint->setWordWrap(true);
    ghBuildHint->setContentsMargins(10, 2, 10, 4);
    ui->linksLayout->addWidget(ghBuildHint);
    ui->linksLayout->addWidget(makeLinkRow(this, ":/icons/link.svg", tr("Gitee 项目"),
                                           QStringLiteral("https://gitee.com/liuminghang/fantascene-dynamic-wallpaper"), 250));
    ui->linksLayout->addWidget(makeLinkRow(this, ":/icons/link.svg", tr("GitHub 项目"),
                                            QStringLiteral("https://github.com/dependon/fantascene-dynamic-wallpaper"), 250));

    if (m_embedded) {
        // 嵌入右侧显示区：不再安装独立窗口标题栏，右上角关闭按钮改为返回
        ui->btnCloseX->hide();
    } else {
        FramelessWindowHelper::install(this, windowTitle());
    }
}

HelpDialog::~HelpDialog()
{
    delete ui;
}

/**
 * @brief 响应界面元素「closeBtn」点击的槽函数
 */
void HelpDialog::on_closeBtn_clicked()
{
    if (m_embedded) {
        Q_EMIT backRequested();
        return;
    }
    close();
}

/**
 * @brief 嵌入模式下按 Esc 返回主页而不是隐藏页面
 */
void HelpDialog::reject()
{
    if (m_embedded) {
        Q_EMIT backRequested();
        return;
    }
    QDialog::reject();
}
