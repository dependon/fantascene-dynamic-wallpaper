/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#ifndef BACKUPPANEL_H
#define BACKUPPANEL_H

#include <QFrame>
#include "runtime/backupcodec.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QRadioButton;
class QStackedWidget;

/**
 * 高级设置 →「配置备份」卡片：页内完成导出、导入预览（差异/合并或替换）、
 * 导入前自动备份与撤销，写入后广播热应用信号。
 */
class BackupPanel : public QFrame
{
    Q_OBJECT
public:
    enum class Page {
        Idle = 0,
        Export = 1,
        Import = 2,
        Done = 3
    };

    explicit BackupPanel(QWidget *parent = nullptr);

    Page currentPage() const;
    QString undoBackupPath() const { return m_undoBackupPath; }
    QString lastExportPath() const { return m_lastExportPath; }

    /** 当前正在预览的导入文件路径（无则空）。 */
    QString pendingImportPath() const { return m_importPath; }

public Q_SLOTS:
    void showIdle();
    void beginExport();
    /** 直接从给定文件进入导入预览；校验失败时回到首页并显示原因，返回 false。 */
    bool beginImportFromFile(const QString &path);
    /** 撤销最近一次导入（恢复导入前自动备份）。 */
    bool undoImport();

Q_SIGNALS:
    /** 导入或撤销已落盘并广播热应用后发出，宿主可据此刷新其他面板。 */
    void settingsApplied();

protected:
    void changeEvent(QEvent *event) override;

private Q_SLOTS:
    void onPickExportDir();
    void onExportRun();
    void onCopyExportPath();
    void onImportPick();
    void onImportConfirm();
    void onImportModeChanged();
    void onUndoClicked();

private:
    void buildUi();
    QWidget *buildIdlePage();
    QWidget *buildExportPage();
    QWidget *buildImportPage();
    QWidget *buildDonePage();
    void retranslate();
    void showPage(Page page);
    void setPageError(QLabel *label, const QString &text);
    void clearError(QLabel *label);
    void refreshExportResult();
    void refreshImportPreviewTexts();
    void refreshImportDiffList();
    void refreshDoneTexts();
    void applyHotSettings();
    static BackupCodec::Groups inferGroups(const QMap<QString, QString> &settings);

    QStackedWidget *m_stack = nullptr;

    // 首页
    QLabel *m_idleTitle = nullptr;
    QLabel *m_idleDesc = nullptr;
    QLabel *m_idleSensitiveHint = nullptr;
    QLabel *m_idleError = nullptr;
    QPushButton *m_btnExport = nullptr;
    QPushButton *m_btnImport = nullptr;

    // 导出页
    QLabel *m_exportTitle = nullptr;
    QLabel *m_exportDesc = nullptr;
    QLabel *m_exportDirLabel = nullptr;
    QLineEdit *m_exportDirEdit = nullptr;
    QPushButton *m_btnExportDir = nullptr;
    QLabel *m_exportNameLabel = nullptr;
    QLineEdit *m_exportNameEdit = nullptr;
    QLabel *m_exportGroupLabel = nullptr;
    QCheckBox *m_exportGroupDisplay = nullptr;
    QCheckBox *m_exportGroupPlayback = nullptr;
    QCheckBox *m_exportGroupGeneral = nullptr;
    QCheckBox *m_exportGroupPaths = nullptr;
    QLabel *m_exportSensitiveHint = nullptr;
    QLabel *m_exportError = nullptr;
    QFrame *m_exportResultBox = nullptr;
    QLabel *m_exportSuccess = nullptr;
    QLabel *m_exportPath = nullptr;
    QPushButton *m_btnCopyPath = nullptr;
    QPushButton *m_btnExportClose = nullptr;
    QPushButton *m_btnExportRun = nullptr;

    // 导入预览页
    QLabel *m_importTitle = nullptr;
    QLabel *m_importFileName = nullptr;
    QLabel *m_importMeta = nullptr;
    QLabel *m_statModifiedCaption = nullptr;
    QLabel *m_statAddedCaption = nullptr;
    QLabel *m_statUnchangedCaption = nullptr;
    QLabel *m_statIgnoredCaption = nullptr;
    QLabel *m_statModified = nullptr;
    QLabel *m_statAdded = nullptr;
    QLabel *m_statUnchanged = nullptr;
    QLabel *m_statIgnored = nullptr;
    QLabel *m_importFixedHint = nullptr;
    QLabel *m_importModeLabel = nullptr;
    QRadioButton *m_importModeMerge = nullptr;
    QRadioButton *m_importModeReplace = nullptr;
    QCheckBox *m_importAutoBackup = nullptr;
    QLabel *m_importDiffLabel = nullptr;
    QListWidget *m_importDiffList = nullptr;
    QLabel *m_importNoChanges = nullptr;
    QLabel *m_importReplaceWarn = nullptr;
    QLabel *m_importError = nullptr;
    QPushButton *m_btnImportCancel = nullptr;
    QPushButton *m_btnImportConfirm = nullptr;

    // 完成页
    QLabel *m_doneTitle = nullptr;
    QLabel *m_doneLabel = nullptr;
    QLabel *m_undoResultLabel = nullptr;
    QPushButton *m_btnDoneClose = nullptr;
    QPushButton *m_btnUndoImport = nullptr;

    // 状态
    QString m_lastExportPath;
    int m_exportedCount = 0;
    qint64 m_exportedBytes = 0;

    QString m_importPath;
    BackupCodec::ParsedBackup m_parsed;
    BackupCodec::Groups m_importGroups = 0;
    BackupCodec::DiffResult m_diff;
    bool m_replaceArmed = false;

    QString m_undoBackupPath;
    bool m_undoAvailable = false;
    int m_appliedCount = 0;
    QString m_doneBackupName;
    bool m_undoApplied = false;
    bool m_undoFailed = false;
};

#endif // BACKUPPANEL_H
