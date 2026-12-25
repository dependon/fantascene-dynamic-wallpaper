/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#include "backuppanel.h"
#include "application.h"
#include "ini/inimanager.h"
#include "runtime/backupio.h"
#include "utils/inpageui.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

QLabel *makeLabel(QWidget *parent, const char *name, const char *role, bool wrap = false)
{
    auto *label = new QLabel(parent);
    label->setObjectName(QString::fromLatin1(name));
    if (role)
        label->setProperty("role", role);
    if (wrap)
        label->setWordWrap(true);
    return label;
}

QPushButton *makeButton(QWidget *parent, const char *name, const char *variant = nullptr)
{
    auto *btn = new QPushButton(parent);
    btn->setObjectName(QString::fromLatin1(name));
    if (variant)
        btn->setProperty("variant", variant);
    return btn;
}

QCheckBox *makeCheck(QWidget *parent, const char *name)
{
    auto *box = new QCheckBox(parent);
    box->setObjectName(QString::fromLatin1(name));
    return box;
}

QString formatBytes(qint64 bytes)
{
    if (bytes < 1024)
        return QStringLiteral("%1 B").arg(bytes);
    if (bytes < 1024 * 1024)
        return QStringLiteral("%1 KB").arg(QString::number(bytes / 1024.0, 'f', 1));
    return QStringLiteral("%1 MB").arg(QString::number(bytes / (1024.0 * 1024.0), 'f', 1));
}

QString elideMiddle(const QString &text, int maxChars = 44)
{
    if (text.size() <= maxChars)
        return text;
    const int half = (maxChars - 1) / 2;
    return text.left(half) + QStringLiteral("…") + text.right(half);
}

QString displayCreatedAt(const QString &iso)
{
    const QDateTime dt = QDateTime::fromString(iso, Qt::ISODate);
    if (dt.isValid())
        return dt.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
    return iso.isEmpty() ? QString() : iso;
}

void addStatBlock(QHBoxLayout *row, QWidget *parent, QLabel **captionOut,
                  QLabel **valueOut, const char *valueName)
{
    auto *col = new QVBoxLayout();
    col->setSpacing(2);
    auto *caption = new QLabel(parent);
    caption->setProperty("role", "sub");
    auto *value = new QLabel(parent);
    value->setObjectName(QString::fromLatin1(valueName));
    value->setProperty("role", "statValue");
    value->setText(QStringLiteral("0"));
    col->addWidget(value);
    col->addWidget(caption);
    row->addLayout(col, 1);
    if (captionOut)
        *captionOut = caption;
    if (valueOut)
        *valueOut = value;
}

} // namespace

BackupPanel::BackupPanel(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("backupPanel"));
    setProperty("card", true);
    buildUi();
    retranslate();
    showPage(Page::Idle);
}

void BackupPanel::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(8);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("backupStack"));
    m_stack->addWidget(buildIdlePage());
    m_stack->addWidget(buildExportPage());
    m_stack->addWidget(buildImportPage());
    m_stack->addWidget(buildDonePage());
    root->addWidget(m_stack);
}

QWidget *BackupPanel::buildIdlePage()
{
    auto *page = new QWidget(this);
    page->setObjectName(QStringLiteral("backupPageIdle"));
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);

    auto *head = new QHBoxLayout();
    head->setSpacing(10);
    auto *icon = new QLabel(page);
    icon->setObjectName(QStringLiteral("backupIcon"));
    icon->setPixmap(QIcon(QStringLiteral(":/icons/folder.svg")).pixmap(18, 18));
    icon->setFixedSize(20, 20);
    head->addWidget(icon, 0, Qt::AlignTop);

    auto *titleCol = new QVBoxLayout();
    titleCol->setSpacing(2);
    m_idleTitle = makeLabel(page, "backupTitle", "cardTitle");
    m_idleDesc = makeLabel(page, "backupDesc", "hint", true);
    titleCol->addWidget(m_idleTitle);
    titleCol->addWidget(m_idleDesc);
    head->addLayout(titleCol, 1);
    lay->addLayout(head);

    m_idleSensitiveHint = makeLabel(page, "backupSensitiveHint", "hint", true);
    lay->addWidget(m_idleSensitiveHint);

    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);
    m_btnExport = makeButton(page, "btnExportConfig", "primary");
    m_btnExport->setIcon(QIcon(QStringLiteral(":/icons/download.svg")));
    m_btnExport->setIconSize(QSize(15, 15));
    m_btnImport = makeButton(page, "btnImportConfig");
    m_btnImport->setIcon(QIcon(QStringLiteral(":/icons/upload.svg")));
    m_btnImport->setIconSize(QSize(15, 15));
    btnRow->addWidget(m_btnExport);
    btnRow->addWidget(m_btnImport);
    btnRow->addStretch(1);
    lay->addLayout(btnRow);

    m_idleError = makeLabel(page, "backupIdleError", "errorText", true);
    m_idleError->hide();
    lay->addWidget(m_idleError);

    connect(m_btnExport, &QPushButton::clicked, this, &BackupPanel::beginExport);
    connect(m_btnImport, &QPushButton::clicked, this, &BackupPanel::onImportPick);
    return page;
}

QWidget *BackupPanel::buildExportPage()
{
    auto *page = new QWidget(this);
    page->setObjectName(QStringLiteral("backupPageExport"));
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);

    m_exportTitle = makeLabel(page, "exportTitle", "cardTitle");
    m_exportDesc = makeLabel(page, "exportDesc", "hint", true);
    lay->addWidget(m_exportTitle);
    lay->addWidget(m_exportDesc);

    auto *dirRow = new QHBoxLayout();
    dirRow->setSpacing(8);
    m_exportDirLabel = makeLabel(page, "exportDirLabel", "fieldLabel");
    m_exportDirEdit = new QLineEdit(page);
    m_exportDirEdit->setObjectName(QStringLiteral("exportDirEdit"));
    m_btnExportDir = makeButton(page, "btnExportDir", "ghost");
    dirRow->addWidget(m_exportDirLabel);
    dirRow->addWidget(m_exportDirEdit, 1);
    dirRow->addWidget(m_btnExportDir);
    lay->addLayout(dirRow);

    auto *nameRow = new QHBoxLayout();
    nameRow->setSpacing(8);
    m_exportNameLabel = makeLabel(page, "exportNameLabel", "fieldLabel");
    m_exportNameEdit = new QLineEdit(page);
    m_exportNameEdit->setObjectName(QStringLiteral("exportNameEdit"));
    nameRow->addWidget(m_exportNameLabel);
    nameRow->addWidget(m_exportNameEdit, 1);
    lay->addLayout(nameRow);

    m_exportGroupLabel = makeLabel(page, "exportGroupLabel", "fieldLabel");
    lay->addWidget(m_exportGroupLabel);

    m_exportGroupDisplay = makeCheck(page, "exportGroupDisplay");
    m_exportGroupPlayback = makeCheck(page, "exportGroupPlayback");
    m_exportGroupGeneral = makeCheck(page, "exportGroupGeneral");
    m_exportGroupPaths = makeCheck(page, "exportGroupPaths");
    lay->addWidget(m_exportGroupDisplay);
    lay->addWidget(m_exportGroupPlayback);
    lay->addWidget(m_exportGroupGeneral);
    lay->addWidget(m_exportGroupPaths);

    m_exportSensitiveHint = makeLabel(page, "exportSensitiveHint", "hint", true);
    lay->addWidget(m_exportSensitiveHint);

    m_exportError = makeLabel(page, "exportErrorLabel", "errorText", true);
    m_exportError->hide();
    lay->addWidget(m_exportError);

    m_exportResultBox = new QFrame(page);
    m_exportResultBox->setObjectName(QStringLiteral("exportResultBox"));
    auto *resLay = new QVBoxLayout(m_exportResultBox);
    resLay->setContentsMargins(10, 8, 10, 8);
    resLay->setSpacing(4);
    m_exportSuccess = makeLabel(m_exportResultBox, "exportSuccessLabel", "cardTitle", true);
    m_exportPath = makeLabel(m_exportResultBox, "exportPathLabel", "hint", true);
    m_exportPath->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_btnCopyPath = makeButton(m_exportResultBox, "btnExportCopyPath", "link");
    auto *copyRow = new QHBoxLayout();
    copyRow->addWidget(m_btnCopyPath);
    copyRow->addStretch(1);
    resLay->addWidget(m_exportSuccess);
    resLay->addWidget(m_exportPath);
    resLay->addLayout(copyRow);
    m_exportResultBox->hide();
    lay->addWidget(m_exportResultBox);

    auto *footer = new QHBoxLayout();
    footer->setSpacing(8);
    footer->addStretch(1);
    m_btnExportClose = makeButton(page, "btnExportClose");
    m_btnExportRun = makeButton(page, "btnExportRun", "primary");
    footer->addWidget(m_btnExportClose);
    footer->addWidget(m_btnExportRun);
    lay->addLayout(footer);

    connect(m_btnExportDir, &QPushButton::clicked, this, &BackupPanel::onPickExportDir);
    connect(m_btnExportRun, &QPushButton::clicked, this, &BackupPanel::onExportRun);
    connect(m_btnCopyPath, &QPushButton::clicked, this, &BackupPanel::onCopyExportPath);
    connect(m_btnExportClose, &QPushButton::clicked, this, &BackupPanel::showIdle);
    return page;
}

QWidget *BackupPanel::buildImportPage()
{
    auto *page = new QWidget(this);
    page->setObjectName(QStringLiteral("backupPageImport"));
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);

    m_importTitle = makeLabel(page, "importTitle", "cardTitle");
    m_importFileName = makeLabel(page, "importFileName", "fieldLabel");
    m_importMeta = makeLabel(page, "importMetaLabel", "hint", true);
    lay->addWidget(m_importTitle);
    lay->addWidget(m_importFileName);
    lay->addWidget(m_importMeta);

    auto *statsRow = new QHBoxLayout();
    statsRow->setSpacing(10);
    addStatBlock(statsRow, page, &m_statModifiedCaption, &m_statModified, "importStatModified");
    addStatBlock(statsRow, page, &m_statAddedCaption, &m_statAdded, "importStatAdded");
    addStatBlock(statsRow, page, &m_statUnchangedCaption, &m_statUnchanged, "importStatUnchanged");
    addStatBlock(statsRow, page, &m_statIgnoredCaption, &m_statIgnored, "importStatIgnored");
    lay->addLayout(statsRow);

    m_importFixedHint = makeLabel(page, "importFixedHint", "hint", true);
    m_importFixedHint->hide();
    lay->addWidget(m_importFixedHint);

    m_importModeLabel = makeLabel(page, "importModeLabel", "fieldLabel");
    lay->addWidget(m_importModeLabel);
    auto *modeCol = new QVBoxLayout();
    modeCol->setContentsMargins(2, 0, 0, 0);
    modeCol->setSpacing(4);
    m_importModeMerge = new QRadioButton(page);
    m_importModeMerge->setObjectName(QStringLiteral("importModeMerge"));
    m_importModeReplace = new QRadioButton(page);
    m_importModeReplace->setObjectName(QStringLiteral("importModeReplace"));
    auto *modeGroup = new QButtonGroup(this);
    modeGroup->setExclusive(true);
    modeGroup->addButton(m_importModeMerge, 0);
    modeGroup->addButton(m_importModeReplace, 1);
    modeCol->addWidget(m_importModeMerge);
    modeCol->addWidget(m_importModeReplace);
    lay->addLayout(modeCol);

    m_importAutoBackup = makeCheck(page, "importAutoBackupCheck");
    m_importAutoBackup->setChecked(true);
    m_importAutoBackup->setEnabled(false);
    lay->addWidget(m_importAutoBackup);

    m_importDiffLabel = makeLabel(page, "importDiffLabel", "fieldLabel");
    lay->addWidget(m_importDiffLabel);

    m_importDiffList = new QListWidget(page);
    m_importDiffList->setObjectName(QStringLiteral("importDiffList"));
    m_importDiffList->setSelectionMode(QAbstractItemView::NoSelection);
    m_importDiffList->setFocusPolicy(Qt::NoFocus);
    m_importDiffList->setMinimumHeight(96);
    m_importDiffList->setMaximumHeight(170);
    lay->addWidget(m_importDiffList);

    m_importNoChanges = makeLabel(page, "importNoChangesLabel", "hint", true);
    m_importNoChanges->hide();
    lay->addWidget(m_importNoChanges);

    m_importReplaceWarn = makeLabel(page, "importReplaceWarn", "errorText", true);
    m_importReplaceWarn->hide();
    lay->addWidget(m_importReplaceWarn);

    m_importError = makeLabel(page, "importErrorLabel", "errorText", true);
    m_importError->hide();
    lay->addWidget(m_importError);

    auto *footer = new QHBoxLayout();
    footer->setSpacing(8);
    footer->addStretch(1);
    m_btnImportCancel = makeButton(page, "btnImportCancel");
    m_btnImportConfirm = makeButton(page, "btnImportConfirm", "primary");
    footer->addWidget(m_btnImportCancel);
    footer->addWidget(m_btnImportConfirm);
    lay->addLayout(footer);

    connect(m_importModeMerge, &QRadioButton::toggled, this, [this](bool on) {
        if (on)
            onImportModeChanged();
    });
    connect(m_importModeReplace, &QRadioButton::toggled, this, [this](bool on) {
        if (on)
            onImportModeChanged();
    });
    connect(m_btnImportCancel, &QPushButton::clicked, this, &BackupPanel::showIdle);
    connect(m_btnImportConfirm, &QPushButton::clicked, this, &BackupPanel::onImportConfirm);
    return page;
}

QWidget *BackupPanel::buildDonePage()
{
    auto *page = new QWidget(this);
    page->setObjectName(QStringLiteral("backupPageDone"));
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);

    m_doneTitle = makeLabel(page, "backupDoneTitle", "cardTitle");
    m_doneLabel = makeLabel(page, "backupDoneLabel", "detailDesc", true);
    lay->addWidget(m_doneTitle);
    lay->addWidget(m_doneLabel);

    m_undoResultLabel = makeLabel(page, "backupUndoResultLabel", "hint", true);
    m_undoResultLabel->hide();
    lay->addWidget(m_undoResultLabel);

    auto *footer = new QHBoxLayout();
    footer->setSpacing(8);
    m_btnUndoImport = makeButton(page, "btnUndoImport");
    footer->addWidget(m_btnUndoImport);
    footer->addStretch(1);
    m_btnDoneClose = makeButton(page, "btnDoneClose", "primary");
    footer->addWidget(m_btnDoneClose);
    lay->addLayout(footer);

    connect(m_btnUndoImport, &QPushButton::clicked, this, &BackupPanel::onUndoClicked);
    connect(m_btnDoneClose, &QPushButton::clicked, this, &BackupPanel::showIdle);
    return page;
}

void BackupPanel::retranslate()
{
    // 首页
    m_idleTitle->setText(tr("配置备份"));
    m_idleDesc->setText(tr("把显示控件、布局、播放策略与通用设置导出为一个 .fanta.json 文件；"
                           "导入前会自动备份当前配置，可一键撤销。"));
    m_idleSensitiveHint->setText(tr("账号、密码、令牌、服务器地址等敏感项永不导出；未勾选的分组不会写入文件。"));
    m_btnExport->setText(tr("导出配置"));
    m_btnImport->setText(tr("导入配置"));

    // 导出页
    m_exportTitle->setText(tr("导出配置"));
    m_exportDesc->setText(tr("文件为明文 JSON，可自行检查内容；导出后会立即回读校验。"));
    m_exportDirLabel->setText(tr("保存目录"));
    m_exportDirEdit->setPlaceholderText(tr("选择保存目录"));
    m_btnExportDir->setText(tr("更改…"));
    m_exportNameLabel->setText(tr("文件名"));
    m_exportNameEdit->setPlaceholderText(tr("fantascene-YYYYMMDD-HHMM.fanta.json"));
    m_exportGroupLabel->setText(tr("导出内容"));
    m_exportGroupDisplay->setText(tr("显示控件与布局（时间 / CPU / 内存 / 网速 / 锚点布局）"));
    m_exportGroupPlayback->setText(tr("播放策略与省电（全屏暂停 / 电池 / 锁屏休眠）"));
    m_exportGroupGeneral->setText(tr("通用与外观（主题 / 语言 / 默认路径等）"));
    m_exportGroupPaths->setText(tr("本机壁纸路径（换机后路径可能不存在）"));
    m_exportSensitiveHint->setText(tr("账号、密码、令牌等敏感项永不导出；未勾选的分组不会写入文件。"));
    m_btnCopyPath->setText(tr("复制路径"));
    m_btnExportClose->setText(tr("关闭"));
    m_btnExportRun->setText(tr("导出"));
    refreshExportResult();

    // 导入预览页
    m_importTitle->setText(tr("导入预览"));
    m_statModifiedCaption->setText(tr("将修改"));
    m_statAddedCaption->setText(tr("将新增"));
    m_statUnchangedCaption->setText(tr("保持不变"));
    m_statIgnoredCaption->setText(tr("已忽略"));
    m_importModeLabel->setText(tr("导入方式"));
    m_importModeMerge->setText(tr("合并（推荐）：只覆盖文件中出现且属于白名单的项"));
    m_importModeReplace->setText(tr("替换：先把所选分组恢复默认，再应用文件内容"));
    m_importAutoBackup->setText(tr("导入前自动备份当前配置（config.ini.bak-时间）"));
    m_importDiffLabel->setText(tr("将要变更"));
    m_importNoChanges->setText(tr("没有需要改动的项，确认导入不会改变当前配置。"));
    m_btnImportCancel->setText(tr("取消"));
    m_btnImportConfirm->setText(tr("确认导入"));
    if (m_stack && m_stack->currentIndex() == static_cast<int>(Page::Import)) {
        refreshImportPreviewTexts();
        refreshImportDiffList();
    } else {
        m_importAutoBackup->setText(tr("导入前自动备份当前配置（config.ini.bak-时间）"));
    }

    // 完成页
    m_doneTitle->setText(tr("导入完成"));
    m_doneLabel->setText(tr("配置已写入并热应用。"));
    m_btnDoneClose->setText(tr("关闭"));
    m_btnUndoImport->setText(tr("撤销本次导入"));
    refreshDoneTexts();
}

void BackupPanel::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslate();
    QFrame::changeEvent(event);
}

BackupPanel::Page BackupPanel::currentPage() const
{
    return static_cast<Page>(m_stack->currentIndex());
}

void BackupPanel::showPage(Page page)
{
    m_stack->setCurrentIndex(static_cast<int>(page));
}

void BackupPanel::setPageError(QLabel *label, const QString &text)
{
    if (!label)
        return;
    label->setText(text);
    label->setVisible(!text.isEmpty());
}

void BackupPanel::clearError(QLabel *label)
{
    if (!label)
        return;
    label->clear();
    label->hide();
}

void BackupPanel::showIdle()
{
    clearError(m_idleError);
    showPage(Page::Idle);
}

void BackupPanel::beginExport()
{
    clearError(m_idleError);
    clearError(m_exportError);
    m_lastExportPath.clear();
    m_exportedCount = 0;
    m_exportedBytes = 0;
    m_exportResultBox->hide();
    m_exportSuccess->clear();
    m_exportPath->clear();

    const QDateTime now = QDateTime::currentDateTime();
    m_exportDirEdit->setText(BackupIo::defaultExportDir());
    m_exportNameEdit->setText(BackupCodec::suggestedExportFileName(now));
    m_exportGroupDisplay->setChecked(true);
    m_exportGroupPlayback->setChecked(true);
    m_exportGroupGeneral->setChecked(false);
    m_exportGroupPaths->setChecked(false);
    showPage(Page::Export);
}

void BackupPanel::onPickExportDir()
{
    InPageUi::FileRequest req;
    req.preset = InPageUi::FileRequest::Preset::Custom;
    req.mode = InPageUi::FileRequest::Mode::ExistingDirectory;
    req.title = tr("选择导出目录");
    req.startDir = m_exportDirEdit->text().trimmed();
    const QString dir = InPageUi::pickFile(this, req);
    if (!dir.isEmpty())
        m_exportDirEdit->setText(dir);
}

void BackupPanel::onExportRun()
{
    clearError(m_exportError);
    const QString dir = m_exportDirEdit->text().trimmed();
    QString name = m_exportNameEdit->text().trimmed();
    if (dir.isEmpty()) {
        setPageError(m_exportError, tr("请选择保存目录。"));
        return;
    }
    if (name.isEmpty()) {
        setPageError(m_exportError, tr("请填写文件名。"));
        return;
    }
    if (name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\'))) {
        setPageError(m_exportError, tr("文件名不能包含路径分隔符。"));
        return;
    }
    if (!name.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive))
        name += QStringLiteral(".fanta.json");
    m_exportNameEdit->setText(name);

    const QDir dirObj(dir);
    if (!dirObj.exists()) {
        setPageError(m_exportError, tr("保存目录不存在：%1").arg(dir));
        return;
    }

    BackupCodec::Groups groups = 0;
    if (m_exportGroupDisplay->isChecked())
        groups |= BackupCodec::GroupDisplay;
    if (m_exportGroupPlayback->isChecked())
        groups |= BackupCodec::GroupPlayback;
    if (m_exportGroupGeneral->isChecked())
        groups |= BackupCodec::GroupGeneral;
    if (m_exportGroupPaths->isChecked())
        groups |= BackupCodec::GroupPaths;
    if (groups == 0) {
        setPageError(m_exportError, tr("请至少勾选一个导出分组。"));
        return;
    }

    QString profile = QStringLiteral("custom");
    if (groups == BackupCodec::GroupAll)
        profile = QStringLiteral("full");
    else if (groups == BackupCodec::GroupDisplay)
        profile = QStringLiteral("layout-only");
    else if (groups == BackupCodec::GroupPlayback)
        profile = QStringLiteral("playback");

    const QMap<QString, QString> all = IniManager::instance()->allValues();
    const QByteArray bytes = BackupCodec::buildBackup(
                all, groups, QDateTime::currentDateTime().toString(Qt::ISODate),
                QString::fromLatin1(APP_VERSION), profile);
    const QString path = dirObj.filePath(name);
    QString error;
    if (!BackupIo::writeBytes(path, bytes, &error)) {
        setPageError(m_exportError, tr("导出失败：%1").arg(error));
        return;
    }

    // 回读校验，确保磁盘上的文件可被导入
    QString readError;
    const QByteArray readBack = BackupIo::readBytes(path, BackupCodec::MaxBytes, &readError);
    const BackupCodec::ParsedBackup verified = BackupCodec::parseBackup(readBack);
    if (readBack.isEmpty() || !verified.ok) {
        QFile::remove(path);
        const QString reason = !readError.isEmpty()
                ? readError
                : BackupCodec::parseErrorText(verified.error);
        setPageError(m_exportError, tr("导出校验失败：%1，已删除临时文件。").arg(reason));
        return;
    }

    BackupIo::pruneBackups(IniManager::instance()->filePath());

    m_lastExportPath = path;
    m_exportedCount = verified.settings.size();
    m_exportedBytes = readBack.size();
    refreshExportResult();
    m_exportResultBox->show();
}

void BackupPanel::refreshExportResult()
{
    if (!m_exportSuccess || !m_exportPath)
        return;
    if (m_lastExportPath.isEmpty()) {
        m_exportSuccess->clear();
        m_exportPath->clear();
        return;
    }
    m_exportSuccess->setText(tr("已导出 %1 项 · %2").arg(m_exportedCount)
                             .arg(formatBytes(m_exportedBytes)));
    m_exportPath->setText(m_lastExportPath);
}

void BackupPanel::onCopyExportPath()
{
    if (m_lastExportPath.isEmpty())
        return;
    if (QClipboard *clip = QGuiApplication::clipboard())
        clip->setText(m_lastExportPath);
}

void BackupPanel::onImportPick()
{
    InPageUi::FileRequest req;
    req.preset = InPageUi::FileRequest::Preset::Custom;
    req.mode = InPageUi::FileRequest::Mode::OpenFile;
    req.title = tr("选择要导入的配置备份");
    req.startDir = BackupIo::defaultExportDir();
    InPageUi::FileRequest::FilterGroup group(
                tr("星火配置备份 (*.fanta.json *.json)"), QStringList() << QStringLiteral("*.fanta.json") << QStringLiteral("*.json"));
    req.filters.append(group);
    const QString path = InPageUi::pickFile(this, req);
    if (!path.isEmpty())
        beginImportFromFile(path);
}

BackupCodec::Groups BackupPanel::inferGroups(const QMap<QString, QString> &settings)
{
    BackupCodec::Groups groups = 0;
    for (auto it = settings.constBegin(); it != settings.constEnd(); ++it) {
        if (BackupCodec::isSensitiveKey(it.key()))
            continue;
        const int g = BackupCodec::groupForKey(it.key());
        if (g != 0)
            groups |= g;
    }
    return groups;
}

bool BackupPanel::beginImportFromFile(const QString &path)
{
    clearError(m_idleError);
    clearError(m_importError);
    m_importPath.clear();
    m_parsed = BackupCodec::ParsedBackup();
    m_diff = BackupCodec::DiffResult();
    m_replaceArmed = false;

    if (path.trimmed().isEmpty()) {
        showIdle();
        setPageError(m_idleError, tr("无法导入：未选择文件。"));
        return false;
    }

    QString readError;
    const QByteArray data = BackupIo::readBytes(path, BackupCodec::MaxBytes, &readError);
    if (data.isNull() && !readError.isEmpty()) {
        showIdle();
        setPageError(m_idleError, tr("无法导入：%1").arg(readError));
        return false;
    }

    const BackupCodec::ParsedBackup parsed = BackupCodec::parseBackup(data);
    if (!parsed.ok) {
        showIdle();
        setPageError(m_idleError, tr("无法导入：%1").arg(BackupCodec::parseErrorText(parsed.error)));
        return false;
    }

    m_importPath = path;
    m_parsed = parsed;
    m_importGroups = inferGroups(parsed.settings);
    if (m_importGroups == 0)
        m_importGroups = BackupCodec::GroupAll;
    m_diff = BackupCodec::diffSettings(IniManager::instance()->allValues(),
                                       m_parsed.settings, m_importGroups);

    m_importModeMerge->setChecked(true);
    m_importModeReplace->setChecked(false);
    m_importAutoBackup->setChecked(true);
    m_importAutoBackup->setEnabled(false);
    m_importReplaceWarn->hide();
    m_btnImportConfirm->setText(tr("确认导入"));

    refreshImportPreviewTexts();
    refreshImportDiffList();
    showPage(Page::Import);
    return true;
}

void BackupPanel::refreshImportPreviewTexts()
{
    if (!m_importFileName)
        return;
    m_importFileName->setText(QFileInfo(m_importPath).fileName());

    QString created = displayCreatedAt(m_parsed.createdAt);
    if (created.isEmpty())
        created = tr("未知时间");
    const QString version = m_parsed.appVersion.isEmpty() ? tr("未知版本") : m_parsed.appVersion;
    m_importMeta->setText(tr("导出于 %1 · 版本 %2 · 校验和已通过").arg(created, version));

    m_statModified->setText(QString::number(m_diff.modified));
    m_statAdded->setText(QString::number(m_diff.added));
    m_statUnchanged->setText(QString::number(m_diff.unchanged));
    m_statIgnored->setText(QString::number(m_diff.ignored));

    m_importFixedHint->setVisible(m_diff.fixed > 0);
    if (m_diff.fixed > 0) {
        m_importFixedHint->setText(
                    tr("其中 %1 项越界值已自动修正为合法范围，已在下表标注「已修正」。")
                    .arg(m_diff.fixed));
    }

    m_importDiffLabel->setText(tr("将要变更（改 %1 · 增 %2）")
                               .arg(m_diff.modified).arg(m_diff.added));
    m_importNoChanges->setVisible(m_diff.modified == 0 && m_diff.added == 0);
}

void BackupPanel::refreshImportDiffList()
{
    if (!m_importDiffList)
        return;
    m_importDiffList->clear();
    for (const BackupCodec::DiffEntry &entry : m_diff.entries) {
        if (entry.kind != BackupCodec::DiffEntry::Modified
                && entry.kind != BackupCodec::DiffEntry::Added)
            continue;
        const QString oldText = entry.oldValue.isEmpty()
                ? tr("（未设置）") : elideMiddle(entry.oldValue);
        const QString newText = elideMiddle(entry.newValue);
        QString text = QStringLiteral("%1：%2 → %3")
                .arg(entry.key, oldText, newText);
        if (entry.clamped) {
            text += tr("（原值 %1，已修正）")
                    .arg(elideMiddle(m_parsed.settings.value(entry.key), 20));
        }
        auto *item = new QListWidgetItem(text, m_importDiffList);
        item->setToolTip(QStringLiteral("%1\n%2 → %3")
                         .arg(entry.key, entry.oldValue, entry.newValue));
    }
}

void BackupPanel::onImportModeChanged()
{
    m_replaceArmed = false;
    m_importReplaceWarn->hide();
    clearError(m_importError);
    m_btnImportConfirm->setText(tr("确认导入"));
}

void BackupPanel::onImportConfirm()
{
    if (m_importPath.isEmpty() || !m_parsed.ok)
        return;
    clearError(m_importError);

    const bool replace = m_importModeReplace->isChecked();
    if (replace && !m_replaceArmed) {
        m_replaceArmed = true;
        m_btnImportConfirm->setText(tr("再次点击确认替换"));
        m_importReplaceWarn->setText(
                    tr("替换会先把文件涉及的分组恢复为默认值，再应用文件内容；"
                       "敏感项与其他分组不受影响。再次点击按钮继续。"));
        m_importReplaceWarn->show();
        return;
    }

    IniManager *ini = IniManager::instance();
    const QMap<QString, QString> current = ini->allValues();
    const QDateTime now = QDateTime::currentDateTime();

    QString backupPath;
    QString error;
    if (!BackupIo::writeBackup(ini->filePath(), now, &backupPath, &error)) {
        setPageError(m_importError, tr("无法创建自动备份（%1），已中止导入，未修改任何配置。").arg(error));
        m_replaceArmed = false;
        m_btnImportConfirm->setText(tr("确认导入"));
        return;
    }

    const BackupCodec::ApplyResult result =
            BackupCodec::applyIncoming(current, m_parsed.settings, m_importGroups, replace);

    for (auto it = current.constBegin(); it != current.constEnd(); ++it) {
        if (!result.settings.contains(it.key()))
            ini->remove(it.key());
    }
    for (auto it = result.settings.constBegin(); it != result.settings.constEnd(); ++it) {
        if (!current.contains(it.key()) || current.value(it.key()) != it.value())
            ini->setValue(it.key(), it.value());
    }
    ini->sync();
    BackupIo::pruneBackups(ini->filePath());

    m_undoBackupPath = backupPath;
    m_undoAvailable = true;
    m_appliedCount = result.writtenKeys.size();
    m_doneBackupName = QFileInfo(backupPath).fileName();
    m_undoApplied = false;
    m_undoFailed = false;
    m_replaceArmed = false;
    m_btnImportConfirm->setText(tr("确认导入"));

    applyHotSettings();
    refreshDoneTexts();
    showPage(Page::Done);
    Q_EMIT settingsApplied();
}

void BackupPanel::onUndoClicked()
{
    undoImport();
}

bool BackupPanel::undoImport()
{
    if (!m_undoAvailable || m_undoBackupPath.isEmpty()) {
        m_undoFailed = true;
        m_undoApplied = false;
        refreshDoneTexts();
        return false;
    }

    QMap<QString, QString> snapshot;
    QString error;
    if (!BackupIo::readSettingsFile(m_undoBackupPath, &snapshot, &error)) {
        m_undoFailed = true;
        m_undoApplied = false;
        refreshDoneTexts();
        return false;
    }

    IniManager *ini = IniManager::instance();
    const QMap<QString, QString> current = ini->allValues();
    for (auto it = current.constBegin(); it != current.constEnd(); ++it) {
        if (!snapshot.contains(it.key()))
            ini->remove(it.key());
    }
    for (auto it = snapshot.constBegin(); it != snapshot.constEnd(); ++it) {
        if (!current.contains(it.key()) || current.value(it.key()) != it.value())
            ini->setValue(it.key(), it.value());
    }
    ini->sync();

    m_undoAvailable = false;
    m_undoFailed = false;
    m_undoApplied = true;
    applyHotSettings();
    refreshDoneTexts();
    Q_EMIT settingsApplied();
    return true;
}

void BackupPanel::refreshDoneTexts()
{
    if (!m_doneLabel)
        return;
    if (m_doneBackupName.isEmpty()) {
        m_doneLabel->setText(tr("配置已写入并热应用。"));
    } else {
        m_doneLabel->setText(tr("已导入 %1 项，已自动备份上一份配置（%2）")
                             .arg(m_appliedCount).arg(m_doneBackupName));
    }
    if (m_undoApplied) {
        m_undoResultLabel->setText(tr("已撤销本次导入，配置已恢复并热应用。"));
        m_undoResultLabel->show();
    } else if (m_undoFailed) {
        m_undoResultLabel->setText(tr("撤销失败：未能读取导入前的备份文件。"));
        m_undoResultLabel->show();
    } else {
        m_undoResultLabel->hide();
    }
    m_btnUndoImport->setEnabled(m_undoAvailable);
}

void BackupPanel::applyHotSettings()
{
    if (!qobject_cast<Application *>(QCoreApplication::instance()))
        return;
    IniManager *ini = IniManager::instance();
    Q_EMIT dApp->layoutChanged();
    Q_EMIT dApp->playbackSettingsChanged();
    Q_EMIT dApp->setTimeCardEnabled(ini->value("TimeDisplay/CardEnabled", false).toBool());
    Q_EMIT dApp->setCpuCardEnabled(ini->value("CpuDisplay/CardEnabled", false).toBool());
    Q_EMIT dApp->setMemoryCardEnabled(ini->value("MemoryDisplay/CardEnabled", false).toBool());
    Q_EMIT dApp->setNetworkCardEnabled(ini->value("NetworkDisplay/CardEnabled", false).toBool());
    Q_EMIT dApp->setAudioCardEnabled(ini->value("AudioDisplay/CardEnabled", false).toBool());
    Q_EMIT dApp->setTimeBackgroundColor(ini->value("TimeDisplay/Color_Background", QColor(15, 22, 36, 170)).value<QColor>());
    Q_EMIT dApp->setCpuBackgroundColor(ini->value("CpuDisplay/Color_Background", QColor(15, 22, 36, 170)).value<QColor>());
    Q_EMIT dApp->setMemoryBackgroundColor(ini->value("MemoryDisplay/Color_Background", QColor(15, 22, 36, 170)).value<QColor>());
    Q_EMIT dApp->setNetworkBackgroundColor(ini->value("NetworkDisplay/Color_Background", QColor(15, 22, 36, 170)).value<QColor>());
    Q_EMIT dApp->setAudioBackgroundColor(ini->value("AudioDisplay/Color_Background", QColor(15, 22, 36, 170)).value<QColor>());
    Q_EMIT dApp->setTimeVisible(ini->value("TimeDisplay/Visible", false).toBool());
    Q_EMIT dApp->setCpuVisible(ini->value("CpuDisplay/Visible", false).toBool());
    Q_EMIT dApp->setMemoryVisible(ini->value("MemoryDisplay/Visible", false).toBool());
    Q_EMIT dApp->setNetworkVisible(ini->value("NetworkDisplay/Visible", false).toBool());
    Q_EMIT dApp->setAudioVisible(ini->value("AudioDisplay/Visible", false).toBool());
    const QString audioStyle = ini->value("AudioDisplay/Style", "bars").toString();
    Q_EMIT dApp->setAudioStyle(audioStyle == QLatin1String("mirror") ? 1
                               : audioStyle == QLatin1String("wave") ? 2
                               : audioStyle == QLatin1String("ring") ? 3 : 0);
    const QString audioPalette = ini->value("AudioDisplay/Palette", "neon").toString();
    Q_EMIT dApp->setAudioPalette(audioPalette == QLatin1String("rainbow") ? 1
                                 : audioPalette == QLatin1String("ice") ? 2
                                 : audioPalette == QLatin1String("sunset") ? 3
                                 : audioPalette == QLatin1String("custom") ? 4 : 0);
    Q_EMIT dApp->setAudioCustomColors(
            ini->value("AudioDisplay/Color_A", QColor(0x22, 0xd3, 0xee)).value<QColor>(),
            ini->value("AudioDisplay/Color_B", QColor(0xf4, 0x72, 0xb6)).value<QColor>());
    Q_EMIT dApp->setAudioColumns(qBound(16, ini->value("AudioDisplay/Columns", 48).toInt(), 96));
    Q_EMIT dApp->setAudioSensitivity(qBound(50.0, ini->value("AudioDisplay/Sensitivity", 150).toDouble(), 300.0));
    const QString audioSmooth = ini->value("AudioDisplay/Smooth", "standard").toString();
    Q_EMIT dApp->setAudioSmooth(audioSmooth == QLatin1String("soft") ? 0
                                : audioSmooth == QLatin1String("sharp") ? 2 : 1);
    Q_EMIT dApp->setAudioOpacity(qBound(0, ini->value("AudioDisplay/Opacity", 100).toInt(), 100));
    Q_EMIT dApp->setAudioSize(qBound(200, ini->value("AudioDisplay/Width", 560).toInt(), 1600),
                              qBound(60, ini->value("AudioDisplay/Height", 160).toInt(), 600));
}
