/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * Author:     LiuMingHang <liuminghang0821@gmail.com>
 *
 * Maintainer: LiuMingHang <liuminghang0821@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#ifndef INPAGEFILEPICKER_H
#define INPAGEFILEPICKER_H

#include "inpageui.h"

#include <QStringList>
#include <QWidget>

#include <functional>

class QComboBox;
class QFileSystemModel;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTreeView;

/**
 * @brief 页内文件 / 目录 / 应用选择卡
 *
 * 自绘的紧凑选择卡，渲染在 InPageUi 浮层栈顶：
 *  - 标题栏（标题 + 关闭）
 *  - 路径栏（上一级 / 主目录 / 可编辑路径 / 刷新）
 *  - 主体（左侧常用位置 + 右侧 QFileSystemModel 文件列表）
 *  - 底栏（文件名输入或已选数量/当前选择提示 + 过滤分组下拉 + 取消 / 确认）
 *
 * 支持三种模式：单选文件、多选文件、选择目录；结果统一为本地绝对路径。
 * 不使用 Q_OBJECT（沿用回调风格），由 InPageUi::pickFile/pickFiles 创建与销毁。
 */
class InPageFileCard : public QWidget
{
public:
    /**
     * @param req 选择请求
     * @param availableSize 所在浮层尺寸（卡片按 qMin(720/500, 尺寸-32) 收缩）
     * @param singleResult 是否只返回单个路径（pickFile 调用）
     * @param done 结束回调（取消时传入空列表）
     */
    InPageFileCard(const InPageUi::FileRequest &req, const QSize &availableSize, bool singleResult,
                   std::function<void(const QStringList &)> done);

    /** @brief 本次选择结果（取消为空） */
    QStringList result() const { return m_result; }

    /** @brief 未绑定宿主时的原生回退：单文件 / 目录 */
    static QString nativePickFile(QWidget *parent, const InPageUi::FileRequest &req);

    /** @brief 未绑定宿主时的原生回退：多文件 / 目录 */
    static QStringList nativePickFiles(QWidget *parent, const InPageUi::FileRequest &req);

    /** @brief 预设的默认标题 */
    static QString presetTitle(InPageUi::FileRequest::Preset preset);

    /** @brief 预设的默认过滤分组 */
    static QList<InPageUi::FileRequest::FilterGroup> presetFilters(InPageUi::FileRequest::Preset preset);

    /** @brief 预设的默认选择模式 */
    static InPageUi::FileRequest::Mode presetMode(InPageUi::FileRequest::Preset preset);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void buildUi();
    void populatePlaces();
    void applyFilterGroup(int index);
    void navigateTo(const QString &rawDir, bool fromPathEdit = false);
    void navigateFromPathEdit();
    void goUp();
    void goHome();
    void refreshCurrent();
    void onSelectionChanged();
    void onItemDoubleClicked(const QModelIndex &index);
    void onPlaceClicked(int row);
    void onPathEditEdited(const QString &text);
    void onNameEditEdited(const QString &text);
    void onNameEditReturn();
    void onAcceptClicked();
    void cancel();
    void finish(bool accepted, const QStringList &paths);
    void updateAcceptState();
    void updateHint();
    void setHint(const QString &text, bool error = false);
    void setPathEditError(bool error);
    void rememberCurrentDir();
    QString resolveTypedFile(const QString &text) const;
    QStringList selectedFiles() const;
    QString selectedDirectory() const;
    bool passesFilters(const QString &filePath) const;
    QStringList currentPatterns() const;
    QString cleanUserPath(const QString &text) const;
    QString expandTilde(const QString &path) const;
    QString resolveInitialDir(const QString &startDir) const;

    InPageUi::FileRequest m_req;
    InPageUi::FileRequest::Mode m_mode{InPageUi::FileRequest::Mode::OpenFile};
    QList<InPageUi::FileRequest::FilterGroup> m_filterGroups;
    int m_filterIndex{0};
    QString m_currentDir;
    QString m_lastDirKey;
    bool m_singleResult{false};
    bool m_finished{false};
    bool m_ignoreSelection{false};
    QStringList m_result;
    std::function<void(const QStringList &)> m_done;

    QLabel *m_title{nullptr};
    QLineEdit *m_pathEdit{nullptr};
    QLineEdit *m_nameEdit{nullptr};
    QListWidget *m_places{nullptr};
    QTreeView *m_tree{nullptr};
    QFileSystemModel *m_model{nullptr};
    QComboBox *m_filterCombo{nullptr};
    QLabel *m_hint{nullptr};
    QPushButton *m_accept{nullptr};
    QPushButton *m_cancel{nullptr};
    QPushButton *m_upBtn{nullptr};
    QPushButton *m_homeBtn{nullptr};
    QPushButton *m_refreshBtn{nullptr};
};

#endif // INPAGEFILEPICKER_H
