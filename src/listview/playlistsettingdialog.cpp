#include "playlistsettingdialog.h"
#include "ui_playlistsettingdialog.h"

#include "application.h"
#include "utils/clientutils.h"
#include "utils/customtitlebar.h"
#include <QIcon>

PlaylistSettingDialog::PlaylistSettingDialog(QWidget *parent, bool embedded) :
    QDialog(parent),
    ui(new Ui::PlaylistSettingDialog),
    m_embedded(embedded)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedSize(460, 270);
    setWindowTitle(tr("循环播放设置"));

    ui->label_headerIcon->setPixmap(QIcon(":/icons/refresh.svg").pixmap(16, 16));
    ui->okBtn->setIcon(QIcon(":/icons/check-white.svg"));
    ui->okBtn->setIconSize(QSize(15, 15));

    const int chips[] = {60, 300, 600, 1800, 3600};
    for (int v : chips) {
        QPushButton *btn = findChild<QPushButton *>(QStringLiteral("btn%1").arg(v));
        if (btn) {
            connect(btn, &QPushButton::clicked, this, [this, v]() { ui->timeEdit->setText(QString::number(v)); });
        }
    }
    connect(ui->timeEdit, &QLineEdit::textChanged, this, [this](const QString &) { refreshState(); });
    connect(ui->timeEdit, &QLineEdit::returnPressed, this, [this]() { on_okBtn_clicked(); });

    int timer = dApp->m_PlaylistTimer > 0 ? dApp->m_PlaylistTimer : 600;
    ui->timeEdit->setText(QString::number(timer));
    refreshState();
    if (!m_embedded) {
        FramelessWindowHelper::install(this, windowTitle());
    }
}

PlaylistSettingDialog::~PlaylistSettingDialog()
{
    delete ui;
}

/**
 * @brief 刷新State：
 */
void PlaylistSettingDialog::refreshState()
{
    const int value = ui->timeEdit->text().toInt();
    const int chips[] = {60, 300, 600, 1800, 3600};
    for (int v : chips) {
        QPushButton *btn = findChild<QPushButton *>(QStringLiteral("btn%1").arg(v));
        if (btn) {
            const bool on = (value == v);
            if (btn->isChecked() != on) {
                btn->setChecked(on);
            }
        }
    }
    ui->label_current->setText(tr("当前：%1").arg(ClientUtils::formatPlaylistInterval(value > 0 ? value : dApp->m_PlaylistTimer)));
}

/**
 * @brief 处理 Qt 事件（主要是语言/主题变更事件）
 * @param event 事件
 */
void PlaylistSettingDialog::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        ui->retranslateUi(this);
    }
    QDialog::changeEvent(event);
}

/**
 * @brief 响应界面元素「okBtn」点击的槽函数
 */
void PlaylistSettingDialog::on_okBtn_clicked()
{
    bool ok = false;
    const int value = ui->timeEdit->text().trimmed().toInt(&ok);
    if (!ok || value <= 0) {
        ui->timeEdit->setText(QString::number(dApp->m_PlaylistTimer > 0 ? dApp->m_PlaylistTimer : 600));
        return;
    }
    dApp->setPlayListTimer(value);
    dApp->saveSetting();
    close();
}

/**
 * @brief 响应界面元素「cancelBtn」点击的槽函数
 */
void PlaylistSettingDialog::on_cancelBtn_clicked()
{
    close();
}
