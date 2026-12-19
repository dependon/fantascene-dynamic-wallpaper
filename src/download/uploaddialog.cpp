#include "uploaddialog.h"

#include <QVBoxLayout>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QRadioButton>
#include <QButtonGroup>
#include <QLineEdit>
#include <QTextEdit>
#include <QPushButton>
#include <QLabel>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>

UploadDialog::UploadDialog(const QString &host, quint16 port, QWidget *parent)
    : QDialog(parent), m_client(new UploadClient(host, port, this))
{
    setWindowTitle(tr("上传壁纸"));
    resize(520, 460);

    QVBoxLayout *root = new QVBoxLayout(this);

    QHBoxLayout *modeRow = new QHBoxLayout;
    m_rbFile = new QRadioButton(tr("上传视频文件"));
    m_rbUrl = new QRadioButton(tr("提交视频链接"));
    m_rbFile->setChecked(true);
    QButtonGroup *grp = new QButtonGroup(this);
    grp->addButton(m_rbFile);
    grp->addButton(m_rbUrl);
    modeRow->addWidget(m_rbFile);
    modeRow->addWidget(m_rbUrl);
    modeRow->addStretch();
    root->addLayout(modeRow);

    QHBoxLayout *pathRow = new QHBoxLayout;
    m_pathOrUrl = new QLineEdit;
    m_pathOrUrl->setPlaceholderText(tr("选择本地视频文件，或填写视频直链 URL"));
    m_btnChoose = new QPushButton(tr("选择文件"));
    pathRow->addWidget(m_pathOrUrl, 1);
    pathRow->addWidget(m_btnChoose);
    root->addLayout(pathRow);

    QFormLayout *form = new QFormLayout;
    m_name = new QLineEdit;
    m_name->setPlaceholderText(tr("标题"));
    m_desc = new QTextEdit;
    m_desc->setMaximumHeight(80);
    m_category = new QLineEdit;
    m_category->setPlaceholderText(tr("分类，如 mp4 / scenery"));
    m_author = new QLineEdit;
    m_author->setPlaceholderText(tr("作者"));
    form->addRow(tr("标题"), m_name);
    form->addRow(tr("描述"), m_desc);
    form->addRow(tr("分类"), m_category);
    form->addRow(tr("作者"), m_author);
    root->addLayout(form);

    m_result = new QLabel;
    m_result->setWordWrap(true);
    root->addWidget(m_result);

    QHBoxLayout *btnRow = new QHBoxLayout;
    btnRow->addStretch();
    m_btnUpload = new QPushButton(tr("提交审核"));
    QPushButton *btnCancel = new QPushButton(tr("取消"));
    btnRow->addWidget(btnCancel);
    btnRow->addWidget(m_btnUpload);
    root->addLayout(btnRow);

    connect(m_rbFile, &QRadioButton::toggled, this, &UploadDialog::onModeChanged);
    connect(m_btnChoose, &QPushButton::clicked, this, &UploadDialog::onChooseFile);
    connect(m_btnUpload, &QPushButton::clicked, this, &UploadDialog::onUpload);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_client, &UploadClient::sigUploadResult, this, &UploadDialog::onResult);

    onModeChanged();
}

UploadDialog::~UploadDialog() {}

void UploadDialog::onModeChanged()
{
    bool fileMode = m_rbFile->isChecked();
    m_btnChoose->setVisible(fileMode);
    m_pathOrUrl->setPlaceholderText(fileMode ? tr("选择本地视频文件")
                                             : tr("填写视频直链 URL"));
    m_filePath.clear();
    m_pathOrUrl->clear();
}

void UploadDialog::onChooseFile()
{
    QString path = QFileDialog::getOpenFileName(this, tr("选择视频文件"), QString(),
                                                tr("视频 (*.mp4 *.mkv *.avi *.mov *.webm);;所有文件 (*)"));
    if (!path.isEmpty()) {
        m_filePath = path;
        m_pathOrUrl->setText(path);
        if (m_name->text().isEmpty()) {
            m_name->setText(QFileInfo(path).completeBaseName());
        }
    }
}

void UploadDialog::onUpload()
{
    UploadClient::Meta meta;
    meta.name = m_name->text().trimmed();
    meta.description = m_desc->toPlainText().trimmed();
    meta.category = m_category->text().trimmed();
    meta.author = m_author->text().trimmed();
    meta.submitter = QStringLiteral("client");

    if (meta.name.isEmpty()) {
        m_result->setText(tr("请填写标题"));
        return;
    }
    m_btnUpload->setEnabled(false);
    m_result->setText(tr("正在提交..."));

    if (m_rbFile->isChecked()) {
        if (m_filePath.isEmpty() || !QFileInfo::exists(m_filePath)) {
            m_result->setText(tr("请先选择有效的视频文件"));
            m_btnUpload->setEnabled(true);
            return;
        }
        // Cloudflare 免费版单请求上传上限约 100MB，超限会失败，提前提示。
        const qint64 kCfLimit = 95LL * 1024 * 1024;
        if (QFileInfo(m_filePath).size() > kCfLimit) {
            m_result->setText(tr("文件超过 95MB，Cloudflare 免费通道可能拒绝上传；建议压缩后再试，或联系管理员用大文件通道。"));
            m_btnUpload->setEnabled(true);
            return;
        }
        m_client->uploadFile(m_filePath, meta);
    } else {
        QString url = m_pathOrUrl->text().trimmed();
        if (url.isEmpty()) {
            m_result->setText(tr("请填写视频链接"));
            m_btnUpload->setEnabled(true);
            return;
        }
        m_client->uploadUrl(url, meta);
    }
}

void UploadDialog::onResult(bool success, const QString &msg, const QString &md5, int id)
{
    m_btnUpload->setEnabled(true);
    m_result->setText(msg);
    if (success) {
        QMessageBox::information(this, tr("提交成功"),
                                 tr("%1\n编号: %2\nmd5: %3\n\n内容已进入审核队列，审核通过后才会上架。")
                                     .arg(msg).arg(id).arg(md5));
        accept();
    } else {
        QMessageBox::warning(this, tr("提交失败"), msg);
    }
}
