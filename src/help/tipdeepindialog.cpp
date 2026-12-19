#include "tipdeepindialog.h"
#include "ui_tipdeepindialog.h"

#include <QIcon>

TipDeepinDialog::TipDeepinDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::TipDeepinDialog)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedSize(520, 300);

    ui->tipIcon->setPixmap(QIcon(":/icons/info.svg").pixmap(22, 22));
    ui->btnCloseX->setIcon(QIcon(":/icons/close.svg"));
    ui->btnCloseX->setIconSize(QSize(14, 14));
    connect(ui->btnCloseX, &QPushButton::clicked, this, &QDialog::close);
    connect(ui->okBtn, &QPushButton::clicked, this, &QDialog::close);
}

TipDeepinDialog::~TipDeepinDialog()
{
    delete ui;
}
