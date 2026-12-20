#include "uploaddialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QButtonGroup>
#include <QLineEdit>
#include <QTextEdit>
#include <QPushButton>
#include <QLabel>
#include <QFrame>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QIcon>
#include <QMimeData>
#include <QUrl>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QStyle>
#include "utils/customtitlebar.h"
#include "utils/inpageui.h"

UploadDialog::UploadDialog(const QString &host, quint16 port, QWidget *parent, bool embedded)
    : QDialog(parent), m_client(new UploadClient(host, port, this))
{
    setObjectName("UploadDialog");
    setAttribute(Qt::WA_StyledBackground, true);
    setWindowTitle(tr("上传壁纸"));
    resize(540, 590);
    setMinimumWidth(540);
    setAcceptDrops(true);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 18, 22, 18);
    root->setSpacing(12);

    // ---- 顶部：图标 + 标题/副标题 + 关闭 ----
    QHBoxLayout *header = new QHBoxLayout;
    header->setSpacing(10);
    QLabel *icon = new QLabel;
    icon->setObjectName("upIcon");
    icon->setFixedSize(38, 38);
    icon->setAlignment(Qt::AlignCenter);
    icon->setPixmap(QIcon(":/icons/upload.svg").pixmap(20, 20));
    header->addWidget(icon);

    QVBoxLayout *titleCol = new QVBoxLayout;
    titleCol->setSpacing(2);
    QLabel *title = new QLabel(tr("上传壁纸"));
    title->setObjectName("upTitle");
    QLabel *sub = new QLabel(tr("审核通过后上架星火仓库，可被所有用户下载"));
    sub->setObjectName("upSub");
    titleCol->addWidget(title);
    titleCol->addWidget(sub);
    header->addLayout(titleCol, 1);

    QPushButton *btnClose = new QPushButton;
    btnClose->setObjectName("upClose");
    btnClose->setFixedSize(32, 32);
    btnClose->setProperty("variant", "ghost");
    btnClose->setIcon(QIcon(":/icons/close.svg"));
    btnClose->setIconSize(QSize(14, 14));
    header->addWidget(btnClose, 0, Qt::AlignTop);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::reject);
    root->addLayout(header);

    // ---- 分段切换 ----
    QWidget *seg = new QWidget;
    seg->setObjectName("upSeg");
    seg->setFixedHeight(42);
    QHBoxLayout *segLayout = new QHBoxLayout(seg);
    segLayout->setContentsMargins(4, 4, 4, 4);
    segLayout->setSpacing(4);
    m_btnFile = new QPushButton(tr("上传视频文件"));
    m_btnUrl = new QPushButton(tr("提交视频链接"));
    m_btnFile->setCheckable(true);
    m_btnUrl->setCheckable(true);
    m_btnFile->setChecked(true);
    m_btnFile->setProperty("mode", "seg");
    m_btnUrl->setProperty("mode", "seg");
    m_btnFile->setIcon(QIcon(":/icons/film.svg"));
    m_btnUrl->setIcon(QIcon(":/icons/link.svg"));
    m_btnFile->setIconSize(QSize(15, 15));
    m_btnUrl->setIconSize(QSize(15, 15));
    QButtonGroup *grp = new QButtonGroup(this);
    grp->setExclusive(true);
    grp->addButton(m_btnFile);
    grp->addButton(m_btnUrl);
    segLayout->addWidget(m_btnFile);
    segLayout->addWidget(m_btnUrl);
    root->addWidget(seg);

    // ---- 拖拽区（文件模式）----
    m_drop = new QFrame;
    m_drop->setObjectName("upDrop");
    m_drop->setMinimumHeight(76);
    QHBoxLayout *dropLayout = new QHBoxLayout(m_drop);
    dropLayout->setContentsMargins(14, 12, 14, 12);
    dropLayout->setSpacing(12);
    QLabel *dropIcon = new QLabel;
    dropIcon->setObjectName("upDropIcon");
    dropIcon->setFixedSize(38, 38);
    dropIcon->setAlignment(Qt::AlignCenter);
    dropIcon->setPixmap(QIcon(":/icons/upload.svg").pixmap(20, 20));
    dropLayout->addWidget(dropIcon);
    QVBoxLayout *dropTextCol = new QVBoxLayout;
    dropTextCol->setSpacing(2);
    m_dropTitle = new QLabel(tr("点击选择本地视频文件，或拖拽到此处"));
    m_dropTitle->setObjectName("upDropTitle");
    m_dropSub = new QLabel(tr("MP4 / MKV / MOV · 最大 300MB · 超 32MB 自动分片"));
    m_dropSub->setObjectName("upDropSub");
    dropTextCol->addWidget(m_dropTitle);
    dropTextCol->addWidget(m_dropSub);
    dropLayout->addLayout(dropTextCol, 1);
    m_btnChoose = new QPushButton(tr("选择文件"));
    m_btnChoose->setObjectName("upPick");
    m_btnChoose->setFixedHeight(32);
    dropLayout->addWidget(m_btnChoose);
    root->addWidget(m_drop);

    // URL 模式输入框（文件模式下隐藏）
    m_pathOrUrl = new QLineEdit;
    m_pathOrUrl->setPlaceholderText(tr("填写视频直链 URL"));
    m_pathOrUrl->setClearButtonEnabled(true);
    m_pathOrUrl->hide();
    root->addWidget(m_pathOrUrl);

    // ---- 表单 ----
    QLabel *lblName = new QLabel(tr("标题") + QStringLiteral(" <span style='color:#E5484D'>*</span>"));
    lblName->setTextFormat(Qt::RichText);
    lblName->setProperty("role", "fieldLabel");
    root->addWidget(lblName);
    m_name = new QLineEdit;
    m_name->setPlaceholderText(tr("请填写壁纸标题"));
    root->addWidget(m_name);

    QLabel *lblDesc = new QLabel(tr("描述"));
    lblDesc->setProperty("role", "fieldLabel");
    root->addWidget(lblDesc);
    m_desc = new QTextEdit;
    m_desc->setFixedHeight(68);
    m_desc->setPlaceholderText(tr("简要描述内容、风格与适用场景"));
    root->addWidget(m_desc);

    QHBoxLayout *twoCols = new QHBoxLayout;
    twoCols->setSpacing(12);
    QVBoxLayout *catCol = new QVBoxLayout;
    catCol->setSpacing(5);
    QLabel *lblCategory = new QLabel(tr("分类"));
    lblCategory->setProperty("role", "fieldLabel");
    m_category = new QLineEdit;
    m_category->setPlaceholderText(tr("如：风景 / 城市 / 自然"));
    catCol->addWidget(lblCategory);
    catCol->addWidget(m_category);
    QVBoxLayout *authorCol = new QVBoxLayout;
    authorCol->setSpacing(5);
    QLabel *lblAuthor = new QLabel(tr("作者"));
    lblAuthor->setProperty("role", "fieldLabel");
    m_author = new QLineEdit;
    m_author->setPlaceholderText(tr("作者名"));
    authorCol->addWidget(lblAuthor);
    authorCol->addWidget(m_author);
    twoCols->addLayout(catCol, 1);
    twoCols->addLayout(authorCol, 1);
    root->addLayout(twoCols);

    // ---- 底部：提示 + 按钮 ----
    QHBoxLayout *footer = new QHBoxLayout;
    footer->setSpacing(10);
    m_result = new QLabel;
    m_result->setObjectName("upResult");
    m_result->setWordWrap(true);
    m_result->setText(tr("提交后进入审核队列，审核通过后自动上架"));
    footer->addWidget(m_result, 1);

    QPushButton *btnCancel = new QPushButton(tr("取消"));
    btnCancel->setFixedHeight(38);
    btnCancel->setMinimumWidth(72);
    footer->addWidget(btnCancel);

    m_btnUpload = new QPushButton(tr("提交审核"));
    m_btnUpload->setObjectName("upSubmit");
    m_btnUpload->setFixedHeight(38);
    m_btnUpload->setMinimumWidth(112);
    m_btnUpload->setProperty("variant", "primary");
    m_btnUpload->setIcon(QIcon(":/icons/upload-white.svg"));
    m_btnUpload->setIconSize(QSize(15, 15));
    footer->addWidget(m_btnUpload);
    root->addLayout(footer);

    connect(m_btnFile, &QPushButton::toggled, this, &UploadDialog::onModeChanged);
    connect(m_btnChoose, &QPushButton::clicked, this, &UploadDialog::onChooseFile);
    connect(m_btnUpload, &QPushButton::clicked, this, &UploadDialog::onUpload);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_client, &UploadClient::sigUploadResult, this, &UploadDialog::onResult);

    onModeChanged();
    // 嵌入右侧显示区时不再额外安装自绘标题栏
    if (!embedded) {
        FramelessWindowHelper::install(this, windowTitle());
    }
}

UploadDialog::~UploadDialog() {}

/**
 * @brief 设置结果文本标签
 * @param text 文本
 * @param state 状态
 */
void UploadDialog::setResultText(const QString &text, const QString &state)
{
    m_result->setText(text);
    m_result->setProperty("state", state);
    m_result->style()->unpolish(m_result);
    m_result->style()->polish(m_result);
}

/**
 * @brief 应用用户选择的文件到界面
 * @param path 路径
 */
void UploadDialog::applyChosenFile(const QString &path)
{
    if (path.isEmpty())
        return;
    m_filePath = path;
    m_dropTitle->setText(QFileInfo(path).fileName());
    m_dropSub->setText(QFileInfo(path).absoluteFilePath());
    m_dropSub->setToolTip(QFileInfo(path).absoluteFilePath());
    if (m_name->text().isEmpty()) {
        m_name->setText(QFileInfo(path).completeBaseName());
    }
}

/**
 * @brief 上传模式切换处理
 */
void UploadDialog::onModeChanged()
{
    const bool fileMode = m_btnFile->isChecked();
    m_drop->setVisible(fileMode);
    m_btnChoose->setVisible(fileMode);
    m_pathOrUrl->setVisible(!fileMode);
    m_pathOrUrl->setPlaceholderText(fileMode ? tr("选择本地视频文件")
                                             : tr("填写视频直链 URL"));
    m_pathOrUrl->clear();
    m_filePath.clear();
    m_dropTitle->setText(tr("点击选择本地视频文件，或拖拽到此处"));
    m_dropSub->setText(tr("MP4 / MKV / MOV · 最大 300MB · 超 32MB 自动分片"));
    m_dropSub->setToolTip(QString());
    setResultText(tr("提交后进入审核队列，审核通过后自动上架"));
}

/**
 * @brief 拖拽进入事件：判断是否接受拖入的数据
 * @param event 事件
 */
void UploadDialog::dragEnterEvent(QDragEnterEvent *event)
{
    if (m_btnFile->isChecked() && event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    } else {
        QDialog::dragEnterEvent(event);
    }
}

/**
 * @brief 拖放事件：处理文件或图标位置落下
 * @param event 事件
 */
void UploadDialog::dropEvent(QDropEvent *event)
{
    if (!m_btnFile->isChecked()) {
        QDialog::dropEvent(event);
        return;
    }
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty() && urls.first().isLocalFile()) {
        const QString path = urls.first().toLocalFile();
        if (QFileInfo(path).isFile()) {
            applyChosenFile(path);
            event->acceptProposedAction();
            return;
        }
    }
    QDialog::dropEvent(event);
}

/**
 * @brief 打开文件选择对话框
 */
void UploadDialog::onChooseFile()
{
    QString path = QFileDialog::getOpenFileName(this, tr("选择视频文件"), QString(),
                                                tr("视频 (*.mp4 *.mkv *.avi *.mov *.webm);;所有文件 (*)"));
    applyChosenFile(path);
}

/**
 * @brief 开始上传操作
 */
void UploadDialog::onUpload()
{
    UploadClient::Meta meta;
    meta.name = m_name->text().trimmed();
    meta.description = m_desc->toPlainText().trimmed();
    meta.category = m_category->text().trimmed();
    meta.author = m_author->text().trimmed();
    meta.submitter = QStringLiteral("client");

    if (meta.name.isEmpty()) {
        setResultText(tr("请填写标题"), QStringLiteral("error"));
        return;
    }
    m_btnUpload->setEnabled(false);
    setResultText(tr("正在提交..."));

    if (m_btnFile->isChecked()) {
        if (m_filePath.isEmpty() || !QFileInfo::exists(m_filePath)) {
            setResultText(tr("请先选择有效的视频文件"), QStringLiteral("error"));
            m_btnUpload->setEnabled(true);
            return;
        }
        // 上传最大 300MB，超限提前拦截提示。
        const qint64 kMaxUpload = 300LL * 1024 * 1024;
        if (QFileInfo(m_filePath).size() > kMaxUpload) {
            setResultText(tr("文件超过 300MB 上限，请压缩后再上传。"), QStringLiteral("error"));
            m_btnUpload->setEnabled(true);
            return;
        }
        m_client->uploadFile(m_filePath, meta);
    } else {
        QString url = m_pathOrUrl->text().trimmed();
        if (url.isEmpty()) {
            setResultText(tr("请填写视频链接"), QStringLiteral("error"));
            m_btnUpload->setEnabled(true);
            return;
        }
        m_client->uploadUrl(url, meta);
    }
}

/**
 * @brief 显示上传结果
 * @param success 是否成功
 * @param msg 消息
 * @param md5 MD5 校验值
 * @param id 标识符
 */
void UploadDialog::onResult(bool success, const QString &msg, const QString &md5, int id)
{
    m_btnUpload->setEnabled(true);
    setResultText(msg, success ? QStringLiteral("ok") : QStringLiteral("error"));
    if (success) {
        InPageUi::success(tr("提交成功"),
                          tr("%1\n编号: %2\nmd5: %3\n\n内容已进入审核队列，审核通过后才会上架。")
                              .arg(msg).arg(id).arg(md5));
        accept();
    } else {
        InPageUi::warning(tr("提交失败"), msg);
    }
}
