/*
 * desktop-file-memos: A desktop classification app on Linux.
 *
 * Copyright (C) 2019, Tianjin KYLIN Information Technology Co., Ltd.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Author: Yue Lan<lanyue@kylinos.cn>
 *
 */

#ifndef ICONVIEW_H
#define ICONVIEW_H

#include "filemodel.h"
#include "utils/desktoputils.h"
#include <QListView>
#include <QMutex>
#include <QMenu>
#include <QProxyStyle>
#include <QStyleOptionMenuItem>
#include <QSet>
#include <QVector>
#include <QPair>

class CustomSortFilterProxyModel;
class QFileSystemWatcher;
class QSortFilterProxyModel;
class QTimer;
enum CopyOrCut
{
    CopyOrCut_COPY,
    CopyOrCut_CUT
};

// 统一菜单度量：项高 34px、最小宽 232px、无面板边距（与桌面菜单设计稿一致）
class DesktopMenuStyle : public QProxyStyle
{
public:
    using QProxyStyle::QProxyStyle;
    int pixelMetric(PixelMetric metric, const QStyleOption *option = nullptr,
                    const QWidget *widget = nullptr) const override
    {
        switch (metric) {
        case QStyle::PM_MenuPanelWidth:
        case QStyle::PM_MenuHMargin:
        case QStyle::PM_MenuVMargin:
            return 0;
        default:
            return QProxyStyle::pixelMetric(metric, option, widget);
        }
    }
    QSize sizeFromContents(ContentsType type, const QStyleOption *option,
                           const QSize &contentsSize, const QWidget *widget) const override
    {
        QSize size = QProxyStyle::sizeFromContents(type, option, contentsSize, widget);
        if (type == QStyle::CT_MenuItem) {
            const QStyleOptionMenuItem *menuItem = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
            if (menuItem) {
                if (menuItem->menuItemType == QStyleOptionMenuItem::Separator) {
                    size.setHeight(11);
                } else {
                    size.setHeight(34);
                }
                size.setWidth(qMax(size.width(), 232));
            }
        }
        return size;
    }
};

// 自绘菜单：圆角 12、悬停染品牌蓝、危险项警示红、勾选态、快捷键右对齐、浅/深双主题
class DesktopMenu : public QMenu
{
public:
    explicit DesktopMenu(QWidget *parent = nullptr);
    void markDanger(QAction *action);
protected:
    void paintEvent(QPaintEvent *event) override;
private:
    QSet<QAction *> m_dangerActions;
};

class IconView : public QListView
{
    Q_OBJECT

public:
    QString readSettings(const QString &path, const QString &group, const QString &key);
    IconView(int id, QString rootPath, QWidget *parent = nullptr);
    ~IconView() override;
    void copyImageToClipboard(const QStringList &paths , CopyOrCut type = CopyOrCut_COPY);
    QString terminalPath();

    void setIconTextSize(int size);
    //默认判断exe
    void openExeFile(bool isExe = true);

    void saveDragPositions();

    // 调用方已持有 m_mutex 时使用，不重复加锁（供 onindexesMoved 走此路径避免死锁）
    void saveDragPositionsUnlocked();

    void loadDragPositions();

    void moveFileToPosition(QListView *listView, QSortFilterProxyModel *proxyModel, const QString &filePath, int x, int y);
    void doItemsLayout();

    // 图标文字颜色模式（0=自动按壁纸亮度, 1=浅色文字, 2=深色文字）与壁纸亮度缓存
    int iconTextMode() const { return m_textMode; }
    double bgLuminance() const { return m_bgLuminance; }

    inline int flipX(int x) const;
    inline QPoint flipX(const QPoint &p) const;
private:
    int mId = -1;
    FileModel *fileModel = nullptr;
    CustomSortFilterProxyModel * m_proxyModel = nullptr;

    QPoint mLastPos = QPoint(0, 0);
    QString m_rootPath;

Q_SIGNALS :
    void sigMouseMove();
    void sigMouseClick(const int &index);
    void sigMouseDclick();

public Q_SLOTS:
    void copyFile();
    void cutFile();
    void pauseFile();
    void openFile();
    void deleteFile();
    void undoDelete();
    void renameFile();
    void slotsnewFolder();
    void slotsnewTxt();
    void slotsopenTerminal();
    void slotsIconSizeSmall();
    void slotsIconSizeMedium();
    void slotsIconSizeBig();
    void slotsWallpaperAction();
    void slotsSort();
    void slotsDesktopSettings();
    void slotsChangeWallpaper();
    void showProperties();
    void showContextMenu();
    void slotsCustomActionTriggered();
    void slotsTextColorChanged();
    void refreshBgLuminance(const QString &wallpaperPath);

    void onActionTriggered();
    void onSetOhterActionTriggered();
    void onNewActionTriggered();
    void startFileSystemWatcher();
    void handleDirectoryChanged(const QString &path);

    void onindexesMoved(const QModelIndexList &indexes);
    void onIconRefreash();
protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void keyPressEvent(QKeyEvent *event) override;


private :
    // 菜单与动作（只创建一次，弹出时按 空白/文件 两套结构组装）
    DesktopMenu *m_menu{nullptr};
    DesktopMenu *m_viewSizeMenu{nullptr};
    DesktopMenu *m_sortMenu{nullptr};
    DesktopMenu *m_openSelect{nullptr};
    DesktopMenu *m_createNew{nullptr};
    DesktopMenu *m_textColorMenu{nullptr};
    QAction *openAction{nullptr};
    QAction *copyAction{nullptr};
    QAction *cutAction{nullptr};
    QAction *pasteAction{nullptr};
    QAction *renameAction{nullptr};
    QAction *trashAction{nullptr};
    QAction *wallpaperAction{nullptr};
    QAction *propertiesAction{nullptr};
    QAction *desktopSettingsAction{nullptr};
    QAction *refreshAction{nullptr};
    QAction *changeWallpaperAction{nullptr};
    QAction *undoDeleteAction{nullptr};
    QAction *sortName{nullptr};
    QAction *sortTime{nullptr};
    QAction *sortFileSize{nullptr};
    QAction *sortFileType{nullptr};
    QAction *textAuto{nullptr};
    QAction *textLight{nullptr};
    QAction *textDark{nullptr};
    QFileSystemWatcher *fileSystemWatcher;
    bool m_isRefreash =false;
    QMutex m_mutex;
    QTimer* m_sinTimer{nullptr};
    QMap<QString, QPoint> dragPositions;
    QModelIndex m_rootIndex;
    QAction *iconSmall;
    QAction *iconMedium;
    QAction *iconBig;
    int m_currentSize = 1;

    // 撤销删除：最近一次进回收站的 {回收站内文件名 → 原路径} 映射
    QVector<QPair<QString, QString>> m_undoTrash;

    // 键入即搜索
    QString m_typeAhead;
    QTimer *m_typeAheadTimer{nullptr};

    // 图标文字颜色模式与壁纸亮度
    int m_textMode = 0;
    double m_bgLuminance = -1.0;

    // 自定义右键动作（desktop-actions 注册表）
    QVector<DesktopUtils::DesktopAction> m_customActions;
    void applyPositionsToLayout();
    void scaleDragPositions(double factor);
};

#endif // ICONVIEW_H
