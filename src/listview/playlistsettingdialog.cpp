#include "playlistsettingdialog.h"
#include "ui_playlistsettingdialog.h"

#include "application.h"
#include <QIcon>

PlaylistSettingDialog::PlaylistSettingDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::PlaylistSettingDialog)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedSize(460, 270);
    setWindowTitle(tr("Playlist Settings"));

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
}

PlaylistSettingDialog::~PlaylistSettingDialog()
{
    delete ui;
}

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
    ui->label_current->setText(tr("当前：%1").arg(formatInterval(value > 0 ? value : dApp->m_PlaylistTimer)));
}

QString PlaylistSettingDialog::formatInterval(int sec) const
{
    if (sec <= 0) {
        return tr("未设置");
    }
    if (sec % 3600 == 0) {
        return tr("每 %1 小时切换").arg(sec / 3600);
    }
    if (sec % 60 == 0) {
        return tr("每 %1 分钟切换").arg(sec / 60);
    }
    if (sec > 60) {
        return tr("每 %1 分 %2 秒切换").arg(sec / 60).arg(sec % 60);
    }
    return tr("每 %1 秒切换").arg(sec);
}

void PlaylistSettingDialog::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        ui->retranslateUi(this);
    }
    QDialog::changeEvent(event);
}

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

void PlaylistSettingDialog::on_cancelBtn_clicked()
{
    close();
}
