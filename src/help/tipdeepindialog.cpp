#include "tipdeepindialog.h"
#include "ui_tipdeepindialog.h"

#include <QIcon>
#include "utils/customtitlebar.h"

TipDeepinDialog::TipDeepinDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::TipDeepinDialog)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    setWindowTitle(tr("提示"));
    setFixedSize(520, 300);

    ui->tipIcon->setPixmap(QIcon(":/icons/info.svg").pixmap(22, 22));
    ui->btnCloseX->setIcon(QIcon(":/icons/close.svg"));
    ui->btnCloseX->setIconSize(QSize(14, 14));
    connect(ui->btnCloseX, &QPushButton::clicked, this, &QDialog::close);
    connect(ui->okBtn, &QPushButton::clicked, this, &QDialog::close);
    FramelessWindowHelper::install(this, windowTitle());
}

TipDeepinDialog::~TipDeepinDialog()
{
    delete ui;
}
