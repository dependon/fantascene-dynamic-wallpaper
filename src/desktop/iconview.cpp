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
//#define protected public

#include "iconview.h"
#include "filemodel.h"
#include "iconprovider.h"
#include "fileoperationjob.h"
#include "delegateicon.h"
#include "customsortfilterproxymodel.h"

#include <QFileSystemModel>
#include <QPaintEvent>
#include <QPainter>
#include <QPolygonF>
#include <QPainterPath>
#include <QScrollBar>
#include <QDesktopServices>
#include <QUrl>
#include <QMimeDatabase>
#include <QSettings>
#include <QModelIndex>
#include <QFileInfo>
#include <QMutexLocker>
#include <QStandardPaths>

#include <QMenu>
#include <QAction>

#include <QApplication>
#include <QClipboard>

#include <QMimeData>

#include <QThread>

#include <QDebug>
#include <QLineEdit>
#include <QKeyEvent>
#include <QWheelEvent>
#include "qtcompat.h"
#include <QProcess>
#include "application.h"
#include "inimanager.h"
#include "gioclass.h"
#include "utils/inpageui.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QDateTime>
#include <QRegularExpression>
#include <gio/gio.h>

#define ICONSIZE_SMALL 100
#define ICONSIZE_MEDIUM 140
#define ICONSIZE_BIG 180
#define ICONSIZE_MIN 80
#define ICONSIZE_MAX 240

// 主题图标兜底查找（freedesktop 命名）
static QIcon themeIcon(const QStringList &names)
{
    for (const QString &name : names) {
        QIcon icon = QIcon::fromTheme(name);
        if (!icon.isNull()) {
            return icon;
        }
    }
    return QIcon();
}

// 删除项的警示红垃圾桶图标（设计稿 #E5484D）
static QIcon dangerTrashIcon()
{
    QPixmap pm(64, 64);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(229, 72, 77), 2.2, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(7, 11, 25, 11);
    p.drawRoundedRect(14, 5, 4, 5, 1, 1);
    p.drawRoundedRect(9, 11, 14, 14, 2, 2);
    p.drawLine(14, 15, 14, 21);
    p.drawLine(18, 15, 18, 21);
    return QIcon(pm);
}

/**
 * @brief 读取桌面图标视图设置
 * @param path 路径
 * @param group 分组
 * @param key 键名
 * @return 字符串结果，失败时返回空字符串
 */
QString IconView::readSettings(const QString &path, const QString &group, const QString &key)
{
    QSettings settings(path, QSettings::IniFormat);
    settings.beginGroup(group);
    QString value = settings.value(key).toString();
    return value;
}

IconView::IconView(int id, QString rootPath, QWidget *parent)
    : QListView(parent)
{
//    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setFrameShape(QListView::NoFrame);
    setStyleSheet("background-color:transparent");
    //setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
    this->viewport()->setStyleSheet("background-color:transparent");

    setStyleSheet("color: white;"
                  "font-size:13px;"
                  "background-color: transparent;");

    QScrollBar *scrollbar = new QScrollBar;
    scrollbar->setStyleSheet("QScrollBar"
                             "{"
                             "background-color:rgba(0,0,0,0.4);"
                             "width:20px;"
                             "border-left:0px;border-right:0px;"
                             "padding-top:20px;"
                             "padding-bottom:20px;"
                             "}"
                             "QScrollBar::add-line:vertical"
                             "{"
                             "height:20px;width:20px;"
                             "subcontrol-position:bottom;"
                             "}"
                             "QScrollBar::sub-line:vertical"
                             "{"
                             "height:20px;width:20px;"
                             "subcontrol-position:top;"
                             "}"
                             "QScrollBar::handle:vertical"
                             "{"
                             "width:20px;"
                             "min-height:50px;"
                             "}");

    setVerticalScrollBar(scrollbar);

    setFlow(QListView::TopToBottom);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    mId = id;

    fileModel = new FileModel;
    m_rootIndex = fileModel->setRootPath(rootPath);

    m_proxyModel = new CustomSortFilterProxyModel;
    m_proxyModel->setSourceModel(fileModel);
    m_proxyModel->sort(0,Qt::AscendingOrder);

    setModel(m_proxyModel);
    setRootIndex(m_proxyModel->mapFromSource(fileModel->index(rootPath)));

    DelegateIcon *deleget = new DelegateIcon;
    deleget->setFileModel(fileModel);
    deleget->setPath(rootPath);
    deleget->setIconView(this);
    setItemDelegate(deleget);

    setSelectionMode(QAbstractItemView::ExtendedSelection);

    setDragEnabled(true);
    setDropIndicatorShown(true);
    setAcceptDrops(true);
    setDragDropMode(QAbstractItemView::InternalMove);

    setDefaultDropAction(Qt::MoveAction);

    setSelectionRectVisible(true);
    setMovement(QListView::Snap); //gird move
    setLayoutMode(QListView::Batched);
    setResizeMode(QListView::Adjust); //auto redo layout
    setGridSize(QSize(ICONSIZE_MEDIUM, ICONSIZE_MEDIUM));
    setIconSize(QSize(ICONSIZE_MEDIUM/2, ICONSIZE_MEDIUM/2));
    m_currentSize = ICONSIZE_MEDIUM;
    setUniformItemSizes(true); //same size for all items
    setSpacing(4);
    setViewMode(QListView::IconMode);
    selectionModel()->selectedIndexes();
    //setWordWrap(true);

    // 悬停态需要鼠标跟踪（委托绘制使用 State_MouseOver）
    setMouseTracking(true);

    setTextElideMode(Qt::ElideMiddle);
    setEditTriggers(QAbstractItemView::NoEditTriggers);

    // ---------- 右键菜单（动作只创建一次，弹出时按 空白/文件 两套结构组装） ----------
    openAction = new QAction(this);
    openAction->setText(tr("Open") + "\tEnter");
    openAction->setIcon(themeIcon(QStringList() << "document-open" << "document-open-recent"));
    connect(openAction, &QAction::triggered, this, &IconView::openFile);

    m_openSelect = new DesktopMenu(this);
    m_openSelect->setTitle(tr("Open With"));
    m_openSelect->setIcon(themeIcon(QStringList() << "document-open-recent" << "application-x-executable"));

    copyAction = new QAction(this);
    copyAction->setText(tr("Copy") + "\tCtrl+C");
    copyAction->setShortcut(QKeySequence("Ctrl+C"));
    copyAction->setIcon(themeIcon(QStringList() << "edit-copy"));
    connect(copyAction, &QAction::triggered, this, &IconView::copyFile);

    cutAction = new QAction(this);
    cutAction->setText(tr("Cut") + "\tCtrl+X");
    cutAction->setShortcut(QKeySequence("Ctrl+X"));
    cutAction->setIcon(themeIcon(QStringList() << "edit-cut"));
    connect(cutAction, &QAction::triggered, this, &IconView::cutFile);

    pasteAction = new QAction(this);
    pasteAction->setText(tr("Paste") + "\tCtrl+V");
    pasteAction->setShortcut(QKeySequence("Ctrl+V"));
    pasteAction->setIcon(themeIcon(QStringList() << "edit-paste"));
    connect(pasteAction, &QAction::triggered, this, &IconView::pauseFile);

    renameAction = new QAction(this);
    renameAction->setText(tr("Rename") + "\tF2");
    renameAction->setShortcut(QKeySequence("F2"));
    renameAction->setIcon(themeIcon(QStringList() << "edit-rename" << "document-edit-sign" << "accessories-text-editor"));
    connect(renameAction, &QAction::triggered, this, &IconView::renameFile);

    trashAction = new QAction(this);
    trashAction->setText(tr("Delete") + "\tDel");
    trashAction->setShortcut(QKeySequence("Delete"));
    trashAction->setIcon(dangerTrashIcon());
    connect(trashAction, &QAction::triggered, this, &IconView::deleteFile);

    // 撤销删除（还原最近一次进回收站的整批文件）
    undoDeleteAction = new QAction(this);
    undoDeleteAction->setText(tr("Undo Delete") + "\tCtrl+Z");
    undoDeleteAction->setShortcut(QKeySequence("Ctrl+Z"));
    undoDeleteAction->setIcon(themeIcon(QStringList() << "edit-undo" << "undo"));
    connect(undoDeleteAction, &QAction::triggered, this, &IconView::undoDelete);
    undoDeleteAction->setEnabled(false);

    wallpaperAction = new QAction(this);
    wallpaperAction->setText(tr("Set Wallpaper") + "\tF3");
    wallpaperAction->setShortcut(QKeySequence("F3"));
    wallpaperAction->setIcon(themeIcon(QStringList() << "preferences-desktop-wallpaper" << "video-display" << "wallpaper"));
    connect(wallpaperAction, &QAction::triggered, this, &IconView::slotsWallpaperAction);

    // 空白处「更改壁纸」快捷入口（直达主窗口壁纸页）
    changeWallpaperAction = new QAction(this);
    changeWallpaperAction->setText(tr("Change Wallpaper"));
    changeWallpaperAction->setIcon(themeIcon(QStringList() << "preferences-desktop-wallpaper" << "wallpaper" << "video-display"));
    connect(changeWallpaperAction, &QAction::triggered, this, &IconView::slotsChangeWallpaper);

    propertiesAction = new QAction(this);
    propertiesAction->setText(tr("Properties"));
    propertiesAction->setIcon(themeIcon(QStringList() << "document-properties" << "dialog-information"));
    connect(propertiesAction, &QAction::triggered, this, &IconView::showProperties);

    desktopSettingsAction = new QAction(this);
    desktopSettingsAction->setText(tr("Desktop Settings..."));
    desktopSettingsAction->setIcon(themeIcon(QStringList() << "preferences-desktop" << "preferences-system" << "applications-system"));
    connect(desktopSettingsAction, &QAction::triggered, this, &IconView::slotsDesktopSettings);

    refreshAction = new QAction(this);
    refreshAction->setText(tr("Refresh") + "\tF5");
    refreshAction->setShortcut(QKeySequence("F5"));
    refreshAction->setIcon(themeIcon(QStringList() << "view-refresh" << "refresh"));
    connect(refreshAction, &QAction::triggered, this, &IconView::onIconRefreash);

    // 视图子菜单：大小三档（勾选态）+ 图标文字颜色
    m_viewSizeMenu = new DesktopMenu(this);
    m_viewSizeMenu->setTitle(tr("View"));
    m_viewSizeMenu->setIcon(themeIcon(QStringList() << "view-list-icons" << "preferences-desktop-display" << "video-display"));

    iconBig = new QAction(m_viewSizeMenu);
    iconBig->setText(tr("Large Icons"));
    m_viewSizeMenu->addAction(iconBig);

    iconMedium = new QAction(m_viewSizeMenu);
    iconMedium->setText(tr("Medium Icons"));
    m_viewSizeMenu->addAction(iconMedium);

    iconSmall = new QAction(m_viewSizeMenu);
    iconSmall->setText(tr("Small Icons"));
    m_viewSizeMenu->addAction(iconSmall);

    iconSmall->setCheckable(true);
    iconMedium->setCheckable(true);
    iconBig->setCheckable(true);

    connect(iconSmall, &QAction::triggered, this, &IconView::slotsIconSizeSmall);
    connect(iconMedium, &QAction::triggered, this, &IconView::slotsIconSizeMedium);
    connect(iconBig, &QAction::triggered, this, &IconView::slotsIconSizeBig);

    // 图标文字颜色（自动按壁纸亮度 / 常亮浅色 / 常亮深色）
    m_textColorMenu = new DesktopMenu(this);
    m_textColorMenu->setTitle(tr("Icon Text Color"));
    m_textColorMenu->setIcon(themeIcon(QStringList() << "font-select" << "preferences-desktop-font" << "applications-graphics"));

    textAuto = new QAction(tr("Auto"), m_textColorMenu);
    textLight = new QAction(tr("Light"), m_textColorMenu);
    textDark = new QAction(tr("Dark"), m_textColorMenu);
    textAuto->setCheckable(true);
    textLight->setCheckable(true);
    textDark->setCheckable(true);
    m_textColorMenu->addAction(textAuto);
    m_textColorMenu->addAction(textLight);
    m_textColorMenu->addAction(textDark);
    connect(textAuto, &QAction::triggered, this, &IconView::slotsTextColorChanged);
    connect(textLight, &QAction::triggered, this, &IconView::slotsTextColorChanged);
    connect(textDark, &QAction::triggered, this, &IconView::slotsTextColorChanged);

    m_viewSizeMenu->addSeparator();
    m_viewSizeMenu->addAction(m_textColorMenu->menuAction());

    // 排序子菜单（勾选态）
    m_sortMenu = new DesktopMenu(this);
    m_sortMenu->setTitle(tr("Sort Order"));
    m_sortMenu->setIcon(themeIcon(QStringList() << "view-sort-ascending" << "view-sort" << "view-list-sort"));

    sortName = new QAction(m_sortMenu);
    sortName->setText(tr("Name"));
    m_sortMenu->addAction(sortName);

    sortTime = new QAction(m_sortMenu);
    sortTime->setText(tr("Change Date"));
    m_sortMenu->addAction(sortTime);

    sortFileSize = new QAction(m_sortMenu);
    sortFileSize->setText(tr("File Size"));
    m_sortMenu->addAction(sortFileSize);

    sortFileType = new QAction(m_sortMenu);
    sortFileType->setText(tr("File Type"));
    m_sortMenu->addAction(sortFileType);

    sortName->setData(Qt::DisplayRole);
    sortTime->setData(Qt::UserRole + 1);
    sortFileSize->setData(Qt::UserRole + 2);
    sortFileType->setData(Qt::UserRole + 3);

    sortName->setCheckable(true);
    sortTime->setCheckable(true);
    sortFileSize->setCheckable(true);
    sortFileType->setCheckable(true);

    connect(sortName, &QAction::triggered, this, &IconView::slotsSort);
    connect(sortTime, &QAction::triggered, this, &IconView::slotsSort);
    connect(sortFileSize, &QAction::triggered, this, &IconView::slotsSort);
    connect(sortFileType, &QAction::triggered, this, &IconView::slotsSort);

    // 新建子菜单（弹出时按模板动态填充）
    m_createNew = new DesktopMenu(this);
    m_createNew->setTitle(tr("New Built"));
    m_createNew->setIcon(themeIcon(QStringList() << "folder-new" << "document-new"));

    m_menu = new DesktopMenu(this);
    m_menu->markDanger(trashAction);

    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &IconView::customContextMenuRequested, this, &IconView::showContextMenu);

    connect(this, &IconView::doubleClicked, this, &IconView::openFile);
    connect(this, &QListView::indexesMoved, this, &IconView::onindexesMoved);

    m_rootPath = rootPath;

    // 图标档位：大 180 / 中 140 / 小 100，默认中档；支持 Ctrl+滚轮 [80,240] 任意值
    int iconSize = ICONSIZE_MEDIUM;
    if (IniManager::instance()->contains("WallPaper/IconSize")) {
        int storedSize = IniManager::instance()->value("WallPaper/IconSize").toInt();
        if (storedSize >= ICONSIZE_MIN && storedSize <= ICONSIZE_MAX) {
            iconSize = storedSize;
        }
    }
    m_currentSize = iconSize;
    setGridSize(QSize(iconSize, iconSize));
    setIconSize(QSize(iconSize / 2, iconSize / 2));
    iconSmall->setChecked(iconSize <= 110);
    iconMedium->setChecked(iconSize > 110 && iconSize <= 160);
    iconBig->setChecked(iconSize > 160);

    // 图标文字颜色模式（0 自动 / 1 浅色 / 2 深色）
    m_textMode = 0;
    if (IniManager::instance()->contains("WallPaper/IconTextMode")) {
        int mode = IniManager::instance()->value("WallPaper/IconTextMode").toInt();
        if (mode >= 0 && mode <= 2) {
            m_textMode = mode;
        }
    }
    textAuto->setChecked(m_textMode == 0);
    textLight->setChecked(m_textMode == 1);
    textDark->setChecked(m_textMode == 2);

    // 排序角色（默认按修改日期）
    int iSortFilter = Qt::UserRole + 1;
    if (IniManager::instance()->contains("WallPaper/SortFilter")) {
        int storedFilter = IniManager::instance()->value("WallPaper/SortFilter").toInt();
        if (storedFilter >= 0) {
            m_proxyModel->setSortRole(storedFilter);
            iSortFilter = storedFilter;
        }
    }
    else
    {
        m_proxyModel->setSortRole(iSortFilter);
    }
    sortName->setChecked(iSortFilter == (int)Qt::DisplayRole);
    sortTime->setChecked(iSortFilter == Qt::UserRole + 1);
    sortFileSize->setChecked(iSortFilter == Qt::UserRole + 2);
    sortFileType->setChecked(iSortFilter == Qt::UserRole + 3);

    startFileSystemWatcher();

    // 键入即搜索：0.9s 无输入后清空缓冲
    m_typeAheadTimer = new QTimer(this);
    m_typeAheadTimer->setSingleShot(true);
    connect(m_typeAheadTimer, &QTimer::timeout, this, [this] { m_typeAhead.clear(); });

    // 自定义右键动作注册表
    m_customActions = DesktopUtils::parseActionFiles(
        QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
        + "/.config/fantascene-dynamic-wallpaper/desktop-actions");

    // 壁纸变化时重估背景亮度（自动文字颜色用）
    // 测试环境下 instance() 不是 Application（dApp 强转无效），跳过真实信号
    m_bgLuminance = -1.0;
    if (qobject_cast<Application*>(dApp)) {
        connect(dApp, &Application::pathChanged, this, &IconView::refreshBgLuminance);
        refreshBgLuminance(dApp->m_currentPath);
    }

    loadDragPositions();


    // QFileSystemModel 异步加载：根目录加载完成后重摆已保存的图标位置
    connect(fileModel, &QFileSystemModel::directoryLoaded, this, [this](const QString &path) {
        if (path == m_rootPath && !dragPositions.isEmpty()) {
            applyPositionsToLayout();
        }
    });
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

}

IconView::~IconView()
{

}

// ================= 右键菜单组装：空白处 / 文件两套结构 =================
void IconView::showContextMenu()
{
    m_createNew->clear();
    m_openSelect->clear();

    // 新建：文件夹 / 文本文档 / 模板（~/Templates 与 ~/.Templates 合并）
    QAction *newFolderAction = new QAction(m_createNew);
    newFolderAction->setText(tr("New Folder"));
    newFolderAction->setIcon(themeIcon(QStringList() << "folder-new"));
    connect(newFolderAction, &QAction::triggered, this, &IconView::slotsnewFolder);
    m_createNew->addAction(newFolderAction);

    QAction *newTXTction = new QAction(m_createNew);
    newTXTction->setText(tr("New Text Document"));
    newTXTction->setIcon(themeIcon(QStringList() << "text-x-generic" << "document-new"));
    connect(newTXTction, &QAction::triggered, this, &IconView::slotsnewTxt);
    m_createNew->addAction(newTXTction);

    const QStringList templates = DesktopUtils::templateFiles(QDir::homePath());
    if (!templates.isEmpty()) {
        m_createNew->addSeparator();
        for (const QString &usePath : templates) {
            QIcon icon = GioClass::getIcon(QFileInfo(usePath));
            QAction *action = new QAction(icon, QFileInfo(usePath).fileName(), m_createNew);
            action->setData(usePath);
            m_createNew->addAction(action);
            connect(action, &QAction::triggered, this, &IconView::onNewActionTriggered);
        }
    }

    const QMimeData *clipData = QApplication::clipboard()->mimeData();
    pasteAction->setEnabled(clipData && (clipData->hasUrls() || clipData->hasImage()));
    renameAction->setEnabled(false);
    propertiesAction->setEnabled(false);
    m_createNew->setEnabled(true);
    m_openSelect->setEnabled(true);
    undoDeleteAction->setEnabled(!m_undoTrash.isEmpty());

    if (!indexAt(mLastPos).isValid()) {
        clearSelection();

        // 空白处菜单：刷新 / 视图 / 排序方式 / 新建 / 粘贴 / 撤销删除 / 自定义动作 / 更改壁纸 / 桌面设置
        m_menu->clear();
        m_menu->addAction(refreshAction);
        m_menu->addSeparator();
        m_menu->addAction(m_viewSizeMenu->menuAction());
        m_menu->addAction(m_sortMenu->menuAction());
        m_menu->addAction(m_createNew->menuAction());
        m_menu->addSeparator();
        m_menu->addAction(pasteAction);
        m_menu->addAction(undoDeleteAction);
        m_menu->addSeparator();
        for (const DesktopUtils::DesktopAction &action : m_customActions) {
            if (action.fileScope) {
                continue;
            }
            QAction *menuAction = new QAction(action.name, m_menu);
            menuAction->setIcon(themeIcon(QStringList() << action.icon));
            menuAction->setData(action.exec);
            connect(menuAction, &QAction::triggered, this, &IconView::slotsCustomActionTriggered);
            m_menu->addAction(menuAction);
        }
        m_menu->addSeparator();
        m_menu->addAction(changeWallpaperAction);
        m_menu->addAction(desktopSettingsAction);
    } else {
        openAction->setEnabled(true);
        trashAction->setEnabled(true);
        m_openSelect->setEnabled(true);
        copyAction->setEnabled(true);
        cutAction->setEnabled(true);
        m_createNew->setEnabled(false);
        if (selectedIndexes().count() == 1) {
            QString fileName = selectedIndexes().first().data().toString();
            if (!fileName.endsWith(".desktop")) {
                renameAction->setEnabled(true);
            }
            propertiesAction->setEnabled(true);

            QModelIndexList indexes = selectedIndexes();
            QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
            for (int i = 0, imax = indexes.count(); i < imax; ++i) {
                if (model) {
                    QModelIndex sourceIndex = m_proxyModel->mapToSource(indexes[i]);
                    QString fileName2 = model->filePath(sourceIndex);
                    QString MIME = QMimeDatabase().mimeTypeForFile(fileName2).name();

                    QStringList canUse = GioClass::getCanUseApps(MIME);
                    for(QString useFile : canUse)
                    {
                        QIcon icon = GioClass::getIcon(QFileInfo(useFile));
                        QString name = GioClass::getDesktop2Name(useFile);
                        QAction * action =new QAction(icon,name,m_openSelect);
                        action->setData(useFile);
                        m_openSelect->addAction(action);
                        connect(action, &QAction::triggered, this, &IconView::onActionTriggered);
                    }

                    //other
                    QAction * action =new QAction(tr("Select Other Application"),m_openSelect);
                    m_openSelect->addAction(action);
                    connect(action, &QAction::triggered, this, &IconView::onSetOhterActionTriggered);
                }
            }
        }

        // 文件菜单：打开 / 打开方式 / 剪切 / 复制 / 粘贴 / 重命名 / 删除 / 设为壁纸 / 自定义动作 / 属性
        m_menu->clear();
        m_menu->addAction(openAction);
        m_menu->addAction(m_openSelect->menuAction());
        m_menu->addSeparator();
        m_menu->addAction(cutAction);
        m_menu->addAction(copyAction);
        m_menu->addAction(pasteAction);
        m_menu->addSeparator();
        m_menu->addAction(renameAction);
        m_menu->addAction(trashAction);
        m_menu->addSeparator();
        m_menu->addAction(wallpaperAction);
        for (const DesktopUtils::DesktopAction &action : m_customActions) {
            if (!action.fileScope) {
                continue;
            }
            QAction *menuAction = new QAction(action.name, m_menu);
            menuAction->setIcon(themeIcon(QStringList() << action.icon));
            menuAction->setData(action.exec);
            connect(menuAction, &QAction::triggered, this, &IconView::slotsCustomActionTriggered);
            m_menu->addAction(menuAction);
        }
        m_menu->addSeparator();
        m_menu->addAction(propertiesAction);
    }
    m_menu->exec(QCursor::pos());
}

/**
 * @brief 打开桌面设置对话框
 */
void IconView::slotsDesktopSettings()
{
    // 直达主设置窗口
    Q_EMIT dApp->sigActiveWindow();
}

/**
 * @brief 将选中图片设为壁纸
 */
void IconView::slotsChangeWallpaper()
{
    // 空白处「更改壁纸」：复用 F3 的主窗口唤起通路
    Q_EMIT dApp->sigWallpaperAction();
}

/**
 * @brief 响应图标文字颜色模式变化
 */
void IconView::slotsTextColorChanged()
{
    QAction *action = qobject_cast<QAction*>(sender());
    if (!action) {
        return;
    }
    m_textMode = (action == textAuto) ? 0 : (action == textLight) ? 1 : 2;
    textAuto->setChecked(m_textMode == 0);
    textLight->setChecked(m_textMode == 1);
    textDark->setChecked(m_textMode == 2);
    IniManager::instance()->setValue("WallPaper/IconTextMode", m_textMode);
    viewport()->update();
}

/**
 * @brief 刷新背景亮度采样值（用于自动文字颜色）
 * @param wallpaperPath 壁纸文件路径
 */
void IconView::refreshBgLuminance(const QString &wallpaperPath)
{
    // 图片壁纸：估算平均亮度；视频/无效路径：交由委托回退到默认阴影方案
    const QImage img(wallpaperPath);
    m_bgLuminance = img.isNull() ? -1.0 : DesktopUtils::luminance(img);
    viewport()->update();
}

/**
 * @brief 执行用户注册的桌面动作
 */
void IconView::slotsCustomActionTriggered()
{
    QAction *action = qobject_cast<QAction*>(sender());
    if (!action) {
        return;
    }
    const QString exec = action->data().toString();
    const QStringList tokens = FS_SPLIT_COMMAND(exec);
    if (tokens.isEmpty()) {
        return;
    }
    const QStringList args = tokens.mid(1);
    if (exec.contains("%f")) {
        // 文件动作：对每个选中文件各执行一次（%f 替换为文件路径）
        QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
        const QModelIndexList indexes = selectedIndexes();
        for (const QModelIndex &index : indexes) {
            if (!model) {
                break;
            }
            const QString filePath = model->filePath(m_proxyModel->mapToSource(index));
            QStringList callArgs = args;
            callArgs.replaceInStrings(QStringLiteral("%f"), filePath);
            QProcess::startDetached(tokens.first(), callArgs, m_rootPath);
        }
    } else {
        QProcess::startDetached(tokens.first(), args, m_rootPath);
    }
}

/**
 * @brief 显示选中文件的属性窗口
 */
void IconView::showProperties()
{
    QModelIndexList indexes = selectedIndexes();
    if (indexes.isEmpty()) {
        return;
    }
    QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
    if (!model) {
        return;
    }

    if (indexes.count() > 1) {
        // 多选聚合属性：项目数 + 累计大小（文件夹计项数，不计内容大小）
        qint64 totalBytes = 0;
        int fileCount = 0;
        int dirCount = 0;
        for (const QModelIndex &index : indexes) {
            QFileInfo info(model->filePath(m_proxyModel->mapToSource(index)));
            if (info.isDir()) {
                ++dirCount;
            } else {
                ++fileCount;
                totalBytes += info.size();
            }
        }
        double kb = totalBytes / 1024.0;
        const QString sizeStr = totalBytes >= 1024 * 1024
                                ? QString::number(kb / 1024.0, 'f', 2) + " MB"
                                : QString::number(kb, 'f', 1) + " KB";
        const QString typeStr = dirCount > 0 && fileCount > 0
                                ? tr("Folders") + " " + QString::number(dirCount) + " + " + tr("Files") + " " + QString::number(fileCount)
                                : (dirCount > 0 ? tr("Folder") : tr("Files"));
        const QString body = tr("Name") + ": " + tr("%1 items").arg(QString::number(indexes.count())) + "\n"
                           + tr("Type") + ": " + typeStr + "\n"
                           + tr("Total Size") + ": " + sizeStr;
        InPageUi::alert(this, InPageUi::Kind::Info, tr("Properties"), body);
        return;
    }

    QModelIndex sourceIndex = m_proxyModel->mapToSource(indexes.first());
    QFileInfo info(model->filePath(sourceIndex));

    QString sizeStr;
    QString typeStr;
    if (info.isDir()) {
        typeStr = tr("Folder");
        int count = QDir(info.filePath()).entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot).count();
        sizeStr = tr("%1 items").arg(QString::number(count));
    } else {
        typeStr = QMimeDatabase().mimeTypeForFile(info.filePath()).comment();
        if (typeStr.isEmpty()) {
            typeStr = info.suffix().toUpper();
        }
        double kb = info.size() / 1024.0;
        sizeStr = kb >= 1024 ? QString::number(kb / 1024.0, 'f', 2) + " MB"
                             : QString::number(kb, 'f', 1) + " KB";
    }

    QString body = tr("Name") + ": " + info.fileName() + "\n"
                 + tr("Type") + ": " + typeStr + "\n"
                 + tr("Size") + ": " + sizeStr + "\n"
                 + tr("Location") + ": " + info.absolutePath() + "\n"
                 + tr("Modified") + ": " + info.lastModified().toString("yyyy-MM-dd HH:mm");
    InPageUi::alert(this, InPageUi::Kind::Info, tr("Properties"), body);
}

/**
 * @brief 响应系统文件动作触发
 */
void IconView::onActionTriggered()
{
    QAction* action = qobject_cast<QAction*>(sender());
    if (action) {
        QString path = action->data().toString();
        QModelIndexList indexes = selectedIndexes();
        QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
        //set Defualt
        for (int i = 0, imax = indexes.count(); i < imax; ++i) {
            if(model)
            {
                QModelIndex sourceIndex = m_proxyModel->mapToSource(indexes[i]);
                QString fileName = model->filePath(sourceIndex);
                QString MIME = QMimeDatabase().mimeTypeForFile(fileName).name();
                GioClass::setDefautlApp(MIME,path);
            }
        }
        //open
        openExeFile(false);
    }
}

/**
 * @brief 响应“设为壁纸”之外的自定义动作
 */
void IconView::onSetOhterActionTriggered()
{
    InPageUi::FileRequest req;
    req.preset = InPageUi::FileRequest::Preset::ApplicationFile;
    QString filePath = InPageUi::pickFile(this, req);
    if (filePath.isEmpty()) {
        return;
    }
    qDebug()<<"set:" <<filePath;
    QString path = filePath;
    QModelIndexList indexes = selectedIndexes();

    bool bsok = false;
    //set Defualt
    QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
    for (int i = 0, imax = indexes.count(); i < imax; ++i) {
        if (model) {
            QModelIndex sourceIndex = m_proxyModel->mapToSource(indexes[i]);
            QString fileName = model->filePath(sourceIndex);
            QString MIME = QMimeDatabase().mimeTypeForFile(fileName).name();
            bsok = GioClass::setDefautlApp(MIME,path);
        }
    }
    //open
    if(bsok)
    {
        openExeFile(false);
    }
    else
    {
        InPageUi::alert(this, InPageUi::Kind::Error, tr("Error"), tr("Unable to open this file"));
    }
}

/**
 * @brief 响应新建动作（新建文件夹/文本等）
 */
void IconView::onNewActionTriggered()
{
    QAction* action = qobject_cast<QAction*>(sender());
    if (action) {
        QString path = action->data().toString();
        QFileInfo fileInfo (path);
        const QString suffix = fileInfo.suffix();
        const QString baseName = fileInfo.completeBaseName();
        QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        const QString copPath = DesktopUtils::uniqueFilePath(desktopPath, baseName, suffix);
        QFile::copy(path, copPath);
    }
}

/**
 * @brief 启动目录变化监听
 */
void IconView::startFileSystemWatcher()
{
    fileSystemWatcher = new QFileSystemWatcher(this);
    connect(fileSystemWatcher, &QFileSystemWatcher::directoryChanged, this, &IconView::handleDirectoryChanged);
    fileSystemWatcher->addPath(m_rootPath);
}

/**
 * @brief 目录内容变化时的刷新处理
 * @param path 路径
 */
void IconView::handleDirectoryChanged(const QString &path)
{
    // QFileSystemModel 自带目录监视会自动刷新条目；已保存的图标位置在
    // doItemsLayout / directoryLoaded 时统一重摆，这里无需处理。
    Q_UNUSED(path)
}

/**
 * @brief 图标项位置变化后的处理
 * @param indexes 索引集合
 */
void IconView::onindexesMoved(const QModelIndexList &indexes)
{
    QMutexLocker locker(&m_mutex);
    QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
    for(QModelIndex index : indexes)
    {
        QModelIndex sourceIndex = m_proxyModel->mapToSource(index);
        QString filePath = model->filePath(sourceIndex);
        dragPositions.insert(filePath, rectForIndex(index).topLeft());
    }
    // 本函数开头已持有 m_mutex，调用无锁版本，避免重复加锁死锁
    saveDragPositionsUnlocked();
}

/**
 * @brief 刷新图标视图
 */
void IconView::onIconRefreash()
{
    // F5：清空手动位置，恢复自动排列
    dragPositions.clear();
    saveDragPositions();
    QListView::doItemsLayout();
}

/**
 * @brief 把图片复制到系统剪贴板
 * @param paths 路径列表
 * @param type 类型
 */
void IconView::copyImageToClipboard(const QStringList &paths ,CopyOrCut type )
{
    //  Get clipboard
    QClipboard *cb = qApp->clipboard();

    // Ownership of the new data is transferred to the clipboard.
    QMimeData *newMimeData = new QMimeData();

    // Copy file (gnome)
    QByteArray gnomeFormat;
    if(type == CopyOrCut_COPY)
        gnomeFormat = QByteArray("copy\n");
    else if(type == CopyOrCut_CUT){
        gnomeFormat = QByteArray("cut\n");
    }
    QString text;
    QList<QUrl> dataUrls;
    for (QString path : paths) {
        if (!path.isEmpty())
            text += path + '\n';
        dataUrls << QUrl::fromLocalFile(path);
        gnomeFormat.append(QUrl::fromLocalFile(path).toEncoded()).append("\n");
    }

    newMimeData->setText(text.endsWith('\n') ? text.left(text.length() - 1) : text);
    newMimeData->setUrls(dataUrls);
    gnomeFormat.remove(gnomeFormat.length() - 1, 1);
    newMimeData->setData("x-special/gnome-copied-files", gnomeFormat);

    // Copy Image Date
    cb->setMimeData(newMimeData, QClipboard::Clipboard);
}

/**
 * @brief 在选中目录打开终端
 * @return 字符串结果，失败时返回空字符串
 */
QString IconView::terminalPath()
{
    const static QString deepin_default_term = QStringLiteral("/usr/lib/deepin-daemon/default-terminal");
    const static QString debian_x_term_emu = QStringLiteral("/usr/bin/x-terminal-emulator");
    const static QString kde_term_emu = QStringLiteral("/usr/bin/konsole");
    const static QString gnome_term_emu = QStringLiteral("/usr/bin/gnome-terminal");
    const static QString xfce_term_emu = QStringLiteral("/usr/bin/xfce-terminal");
    const static QString xfce3_term_emu = QStringLiteral("/usr/bin/xfce3-terminal");
    const static QString xfce4_term_emu = QStringLiteral("/usr/bin/xfce4-terminal");
    const static QString cutefish_term_emu = QStringLiteral("/usr/bin/cutefish-terminal");
    const static QString yoyo_term_emu = QStringLiteral("/usr/bin/yoyo-terminal");

    if (QFileInfo::exists(deepin_default_term)) {
        return deepin_default_term;
    } else if (QFileInfo::exists(debian_x_term_emu)) {
        return debian_x_term_emu;
    } else if (QFileInfo::exists(kde_term_emu)) {
        return kde_term_emu;
    } else if (QFileInfo::exists(gnome_term_emu)) {
        return gnome_term_emu;
    } else if (QFileInfo::exists(xfce_term_emu)) {
        return xfce_term_emu;
    } else if (QFileInfo::exists(xfce3_term_emu)) {
        return xfce3_term_emu;
    } else if (QFileInfo::exists(xfce4_term_emu)) {
        return xfce4_term_emu;
    } else if (QFileInfo::exists(cutefish_term_emu)) {
        return cutefish_term_emu;
    } else if (QFileInfo::exists(yoyo_term_emu)) {
        return yoyo_term_emu;
    }

    return QStandardPaths::findExecutable("xterm");
}

/**
 * @brief 设置图标文字字号
 * @param size 尺寸
 */
void IconView::setIconTextSize(int size)
{
    setGridSize(QSize(size, size));
    setIconSize(QSize(size/2, size/2));
}

/**
 * @brief 以默认程序打开可执行文件
 * @param isExe 是否为可执行文件
 */
void IconView::openExeFile(bool isExe)
{
    QModelIndexList indexes = selectedIndexes();
    QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
    if (!model) {
        return;
    }
    // 去掉 .desktop Exec 中的字段码（%f/%F/%u/%U 等）
    static const QRegularExpression fieldCodeRe(QStringLiteral("%[fFuUdDnNickvm%]"));
    const auto launchWithAlert = [this](const QString &program, const QStringList &args, const QString &workDir) {
        const bool ok = QProcess::startDetached(program, args, workDir);
        if (!ok) {
            qWarning() << "Failed to launch" << program << args;
            InPageUi::alert(this, InPageUi::Kind::Error, tr("Error"), tr("Unable to open this file"));
        }
    };
    for (int i = 0, imax = indexes.count(); i < imax; ++i) {
        QModelIndex sourceIndex = m_proxyModel->mapToSource(indexes[i]);
        QString fileName = model->filePath(sourceIndex);
        QString MIME = QMimeDatabase().mimeTypeForFile(fileName).name();

        qDebug() << "Execution file now: " + fileName + ", Mime type is: " + MIME;
        if (MIME == "application/x-desktop" && isExe) {
            const QString sexec = readSettings(fileName, "Desktop Entry", "Exec");
            if (sexec.trimmed().isEmpty()) {
                continue;
            }
            QStringList tokens = FS_SPLIT_COMMAND(sexec);
            QStringList args;
            for (QString token : tokens) {
                token.remove(fieldCodeRe);
                if (!token.isEmpty()) {
                    args << token;
                }
            }
            if (args.isEmpty()) {
                continue;
            }
            const QString program = args.takeFirst();
            const QString workDir = readSettings(fileName, "Desktop Entry", "Path");
            launchWithAlert(program, args, workDir);
        } else if (MIME == "application/vnd.appimage") {
            launchWithAlert(fileName, QStringList(), QFileInfo(fileName).absolutePath());
        } else {
            QDesktopServices::openUrl(QUrl::fromLocalFile(fileName));
        }
    }
}

// ================= 图标位置持久化（desktop_positions.ini） =================
void IconView::saveDragPositions()
{
    QMutexLocker locker(&m_mutex);
    saveDragPositionsUnlocked();
}

// 调用方已持有 m_mutex 时使用，避免对非递归锁重复加锁导致死锁
void IconView::saveDragPositionsUnlocked()
{
    DesktopUtils::saveIconPositions(dragPositions);
}

/**
 * @brief 加载持久化的图标位置
 */
void IconView::loadDragPositions()
{
    QMutexLocker locker(&m_mutex);
    dragPositions = DesktopUtils::loadIconPositions();
    applyPositionsToLayout();
}

/**
 * @brief 把保存的位置应用到图标布局
 */
void IconView::applyPositionsToLayout()
{
    // 基类构造期间的 polish 事件会虚调用 doItemsLayout()，此时 setModel()
    // 还未执行（model() 为空、成员指针未初始化），必须先守卫再解引用。
    if (model() == nullptr) {
        return;
    }
    QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
    if (!model) {
        return;
    }
    // QFileSystemModel::index(path) 在部分场景（如回收站还原后的文件）会返回
    // 无效索引，这里改用视图当前行数据按显示名匹配，保证已保存位置总能恢复。
    const QModelIndex proxyRoot = m_proxyModel->mapFromSource(m_rootIndex);
    const int rows = m_proxyModel->rowCount(proxyRoot);
    QHash<QString, QModelIndex> byName;
    byName.reserve(rows);
    for (int r = 0; r < rows; ++r) {
        const QModelIndex pi = m_proxyModel->index(r, 0, proxyRoot);
        byName.insert(pi.data(Qt::DisplayRole).toString(), pi);
    }
    for (auto it = dragPositions.constBegin(); it != dragPositions.constEnd(); ++it) {
        if (!it.key().startsWith(m_rootPath)) {
            continue;
        }
        const QModelIndex index = byName.value(QFileInfo(it.key()).fileName());
        if (index.isValid()) {
            m_isRefreash = true;
            setPositionForIndex(it.value(), index);
        }
    }
}

/**
 * @brief 按屏幕分辨率缩放已保存的位置
 * @param factor 缩放系数
 */
void IconView::scaleDragPositions(double factor)
{
    if (qFuzzyCompare(factor, 1.0)) {
        return;
    }
    const QStringList keys = dragPositions.keys();
    for (const QString &filePath : keys) {
        const QPoint pos = dragPositions.value(filePath);
        const int nx = qRound(pos.x() * factor);
        const int ny = qRound(pos.y() * factor);
        if (nx > viewport()->width() - m_currentSize || ny > viewport()->height() - m_currentSize) {
            dragPositions.remove(filePath);
        } else {
            dragPositions.insert(filePath, QPoint(nx, ny));
        }
    }
    saveDragPositions();
}

/**
 * @brief 把文件移动到指定图标位置（实际移动文件）
 * @param listView 列表视图控件
 * @param proxyModel 代理模型
 * @param filePath 文件路径
 * @param x X 坐标
 * @param y Y 坐标
 */
void IconView::moveFileToPosition(QListView *listView, QSortFilterProxyModel *proxyModel, const QString &filePath, int x, int y)
{
    QTimer::singleShot(1000, this, [=]
    {
        // 获取源模型
        QFileSystemModel *sourceModel = qobject_cast<QFileSystemModel *>(proxyModel->sourceModel());
        if (!sourceModel)
        {
            return;
        }

        // 获取文件的源模型索引
        QModelIndex sourceFileIndex = sourceModel->index(filePath);
        if (!sourceFileIndex.isValid())
        {
            return;
        }
        setPositionForIndex(QPoint(x,y),sourceFileIndex);

        // 将文件移动到新位置
        QModelIndex targetIndex = listView->indexAt(QPoint(x, y));
        if (!targetIndex.isValid())
        {
            targetIndex = proxyModel->index(0, 0);
        }
        // 将源模型索引转换为代理模型索引
        QModelIndex proxySourceFileIndex = proxyModel->mapFromSource(sourceFileIndex);

        setPositionForIndex(QPoint(x,y),proxySourceFileIndex);

        // 将文件移动到目标索引位置
        proxyModel->moveRow(proxySourceFileIndex.parent(), proxySourceFileIndex.row(), targetIndex.parent(), targetIndex.row());

        // 设置当前索引并滚动到指定位置
        QModelIndex newIndex = proxyModel->mapFromSource(sourceModel->index(targetIndex.row(), targetIndex.column()));
        listView->setCurrentIndex(newIndex);
        listView->scrollTo(newIndex);
    });
}

/**
 * @brief 执行图标项布局（重排并应用位置）
 */
void IconView::doItemsLayout()
{
    if (model() == nullptr) {
        // 构造早期（虚调用到达时模型未设置）
        QListView::doItemsLayout();
        return;
    }
    QListView::doItemsLayout();
    applyPositionsToLayout();
}

/**
 * @brief 水平翻转图标布局
 * @param x X 坐标
 * @return 整数结果
 */
int IconView::flipX(int x) const
{
    return qMax(viewport()->width(), contentsSize().width()) - x;
}

/**
 * @brief 水平翻转图标布局
 * @param p 指针参数
 * @return 整数结果
 */
QPoint IconView::flipX(const QPoint &p) const
{
    return QPoint(flipX(p.x()), p.y());
}

/**
 * @brief 复制选中文件
 */
void IconView::copyFile()
{
    QModelIndexList list = this->selectedIndexes();
    QStringList addlist;
    for (QModelIndex index : list) {
        QString path = index.data().toString();
        QString addPath = m_rootPath + "/" + path;
        addlist << addPath;
    }
    copyImageToClipboard(addlist,CopyOrCut_COPY);
}

/**
 * @brief 剪切选中文件
 */
void IconView::cutFile()
{
    QModelIndexList list = this->selectedIndexes();
    QStringList addlist;
    for (QModelIndex index : list) {
        QString path = index.data().toString();
        QString addPath = m_rootPath + "/" + path;
        addlist << addPath;
    }
    copyImageToClipboard(addlist,CopyOrCut_CUT);
}

/**
 * @brief 暂停或恢复文件操作
 */
void IconView::pauseFile()
{
    const QMimeData *mime = QApplication::clipboard()->mimeData();
    QList<QUrl> urls = mime ? mime->urls() : QList<QUrl>();

    // 剪贴板是图片（无文件 URL）时：落盘为 PNG 文件（Windows 11 式「粘贴成文件」）
    if (urls.isEmpty() && mime && mime->hasImage()) {
        const QImage img = qApp->clipboard()->image();
        if (!img.isNull()) {
            const QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
            const QString baseName = tr("Screenshot") + "_"
                                     + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
            const QString path = DesktopUtils::uniqueFilePath(desktopPath, baseName, "png");
            img.save(path, "PNG");
        }
        return;
    }

    FileOperationJob *fileOpJob = new FileOperationJob;
    QByteArray ba = QApplication::clipboard()->mimeData()->data("x-special/gnome-copied-files");
    QString tStr(ba);
    if (tStr.startsWith("cut")) {
         fileOpJob->setOperationFlag(FILE_OPERATION_MOVE);
    }
    if (tStr.startsWith("copy")) {
        fileOpJob->setOperationFlag(FILE_OPERATION_COPY);
    }

    fileOpJob->setOrigList(urls);

    fileOpJob->setDestDir(m_rootPath);
    QThread *fileOpThread = new QThread;
    fileOpJob->moveToThread(fileOpThread);
    connect(fileOpThread, &QThread::started, fileOpJob, &FileOperationJob::jobStart);
    connect(fileOpThread, &QThread::finished, fileOpJob, &FileOperationJob::deleteLater);
    connect(fileOpThread, &QThread::finished, fileOpThread, &QThread::deleteLater);
    fileOpThread->start();
}

/**
 * @brief 打开选中文件或目录
 */
void IconView::openFile()
{
    openExeFile(true);
}


namespace {
// .trashinfo 逐行解析 Path= 值（防止误吞后续 DeletionDate 等字段）
QString parseTrashInfoPath(const QString &content)
{
    const QStringList lines = content.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString t = line.trimmed();
        if (t.startsWith(QLatin1String("Path="))) {
            return QUrl::fromPercentEncoding(t.mid(5).toUtf8());
        }
    }
    return QString();
}
}

/**
 * @brief 删除文件到回收站并弹确认框
 */
void IconView::deleteFile()
{
    QModelIndexList list = this->selectedIndexes();
    if (list.isEmpty()) {
        return;
    }
    QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
    if (!model) {
        return;
    }
    QStringList paths;
    for (const QModelIndex &index : list) {
        paths << model->filePath(m_proxyModel->mapToSource(index));
    }

    // 删除二次确认（Windows / GNOME / KDE 通行做法）
    const int n = paths.count();
    const QString question = n > 1 ? tr("Move %1 items to Trash?").arg(n)
                                   : tr("Move 1 item to Trash?");
    if (!InPageUi::confirm(this, tr("Delete"), question)) {
        return;
    }

    // gio trash（同步，桌面文件量小）；记录新出现的回收站条目用于撤销
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const QString trashFilesDir = home + "/.local/share/Trash/files";
    QDir().mkpath(trashFilesDir);
    QDir trashDir(trashFilesDir);
    const QStringList beforeEntries =
        trashDir.entryList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot);
    QSet<QString> before;
    for (const QString &entry : beforeEntries) {
        before.insert(entry);
    }

    for (const QString &path : paths) {
        GFile *gfile = g_file_new_for_path(path.toUtf8().constData());
        g_file_trash(gfile, nullptr, nullptr);
        g_object_unref(gfile);
    }

    // diff 出本次进回收站的名字，并从 .trashinfo 解析原路径（撤销用）
    QVector<QPair<QString, QString>> mapping;
    const QStringList after = trashDir.entryList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &name : after) {
        if (before.contains(name)) {
            continue;
        }
        QFile infoFile(home + "/.local/share/Trash/info/" + name + ".trashinfo");
        QString origPath;
        if (infoFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            origPath = parseTrashInfoPath(QString::fromUtf8(infoFile.readAll()));
        }
        mapping << qMakePair(name, origPath);
    }
    if (!mapping.isEmpty()) {
        m_undoTrash = mapping;
        undoDeleteAction->setEnabled(true);
    }
}

/**
 * @brief 撤销删除（从回收站恢复）
 */
void IconView::undoDelete()
{
    if (m_undoTrash.isEmpty()) {
        return;
    }
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    int restored = 0;
    for (const auto &pair : m_undoTrash) {
        const QString filesPath = home + "/.local/share/Trash/files/" + pair.first;
        const QString infoPath = home + "/.local/share/Trash/info/" + pair.first + ".trashinfo";
        QString origPath = pair.second;
        if (origPath.isEmpty()) {
            QFile infoFile(infoPath);
            if (infoFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
                origPath = parseTrashInfoPath(QString::fromUtf8(infoFile.readAll()));
            }
        }
        if (origPath.isEmpty() || !QFileInfo::exists(filesPath)) {
            continue;
        }
        if (QFileInfo::exists(origPath)) {
            continue; // 原位置已被占用，跳过该项
        }
        QDir parentDir = QFileInfo(origPath).dir();
        if (!parentDir.exists()) {
            parentDir.mkpath(".");
        }
        if (QFile::rename(filesPath, origPath)) {
            QFile::remove(infoPath);
            ++restored;
        }
    }
    m_undoTrash.clear();
    undoDeleteAction->setEnabled(false);
    Q_UNUSED(restored)
}

/**
 * @brief 重命名选中文件
 */
void IconView::renameFile()
{
    edit(selectedIndexes().first());
}

/**
 * @brief 新建文件夹
 */
void IconView::slotsnewFolder()
{
    QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    QDir a;
    int i = 1;
    while (i < 99) {
        if (a.mkdir(desktopPath + "/" + tr("New Folder") + QString::number(i))) {
            i = 100;
            break;
        }
        i++;
    }
}

/**
 * @brief 新建文本文件
 */
void IconView::slotsnewTxt()
{
    QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    QFile a;
    int i = 1;
    while (i < 99) {
        QString name = desktopPath + "/" + tr("New Txt Files") + QString::number(i) + ".txt";
        if (!a.exists(name)) {
            a.setFileName(name);
            if (!a.open(QIODevice::WriteOnly | QIODevice::Text)) {
                qDebug() << "打开失败";
            }
            a.close();
            i = 100;
            break;
        }
        i++;
    }
}

/**
 * @brief 在桌面打开终端
 */
void IconView::slotsopenTerminal()
{
    QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    QDir::setCurrent(desktopPath);
    QProcess::startDetached(terminalPath());
}

/**
 * @brief 切换为小图标
 */
void IconView::slotsIconSizeSmall()
{
    scaleDragPositions(double(ICONSIZE_SMALL) / double(m_currentSize));
    m_currentSize = ICONSIZE_SMALL;
    setIconTextSize(ICONSIZE_SMALL);
    iconSmall->setChecked(true);
    iconMedium->setChecked(false);
    iconBig->setChecked(false);
    IniManager::instance()->setValue("WallPaper/IconSize",ICONSIZE_SMALL);
}

/**
 * @brief 切换为中图标
 */
void IconView::slotsIconSizeMedium()
{
    scaleDragPositions(double(ICONSIZE_MEDIUM) / double(m_currentSize));
    m_currentSize = ICONSIZE_MEDIUM;
    setIconTextSize(ICONSIZE_MEDIUM);
    iconSmall->setChecked(false);
    iconMedium->setChecked(true);
    iconBig->setChecked(false);
    IniManager::instance()->setValue("WallPaper/IconSize",ICONSIZE_MEDIUM);
}

/**
 * @brief 切换为大图标
 */
void IconView::slotsIconSizeBig()
{
    scaleDragPositions(double(ICONSIZE_BIG) / double(m_currentSize));
    m_currentSize = ICONSIZE_BIG;
    setIconTextSize(ICONSIZE_BIG);
    iconSmall->setChecked(false);
    iconMedium->setChecked(false);
    iconBig->setChecked(true);
    IniManager::instance()->setValue("WallPaper/IconSize",ICONSIZE_BIG);
}

/**
 * @brief 显示壁纸相关右键菜单动作
 */
void IconView::slotsWallpaperAction()
{
    //设置壁纸
    Q_EMIT dApp->sigWallpaperAction();
}

/**
 * @brief 按指定方式排序图标
 */
void IconView::slotsSort()
{
    dragPositions.clear();
    saveDragPositions();
    QAction* action = qobject_cast<QAction*>(sender());
    if (action) {
        m_proxyModel->setSortRole(action->data().toInt());
        IniManager::instance()->setValue("WallPaper/SortFilter",action->data().toInt());
        sortName->setChecked(action == sortName);
        sortTime->setChecked(action == sortTime);
        sortFileSize->setChecked(action == sortFileSize);
        sortFileType->setChecked(action == sortFileType);
    }

}

/**
 * @brief 重绘事件：绘制控件内容
 * @param e 事件对象
 */
void IconView::paintEvent(QPaintEvent *e)
{
    return QListView::paintEvent(e);
}

/**
 * @brief 鼠标按下事件：处理选中与拖拽起始
 * @param e 事件对象
 */
void IconView::mousePressEvent(QMouseEvent *e)
{
    mLastPos = e->pos();
    Q_EMIT sigMouseClick(0);
    QListView::mousePressEvent(e);
}

/**
 * @brief 鼠标移动事件：处理拖拽与多选
 * @param e 事件对象
 */
void IconView::mouseMoveEvent(QMouseEvent *e)
{
    return QListView::mouseMoveEvent(e);
}

/**
 * @brief 鼠标释放事件：完成拖拽或点击选择
 * @param e 事件对象
 */
void IconView::mouseReleaseEvent(QMouseEvent *e)
{
    Q_EMIT sigMouseClick(1);
    return QListView::mouseReleaseEvent(e);
}

/**
 * @brief 焦点离开事件：清理键入搜索缓冲
 * @param e 事件对象
 */
void IconView::focusOutEvent(QFocusEvent *e)
{
    return QListView::focusOutEvent(e);
}

/**
 * @brief 关闭事件：保存状态并清理资源
 * @param e 事件对象
 */
void IconView::closeEvent(QCloseEvent *e)
{
    return QListView::closeEvent(e);
}

// Ctrl+滚轮：[80,240] 连续缩放（Windows 桌面行为），按网格吸附并持久化
void IconView::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        const int step = e->angleDelta().y() > 0 ? 10 : -10;
        const int newSize = DesktopUtils::clampIconSize(m_currentSize + step);
        if (newSize != m_currentSize) {
            scaleDragPositions(double(newSize) / double(m_currentSize));
            m_currentSize = newSize;
            setIconTextSize(newSize);
            iconSmall->setChecked(newSize <= 110);
            iconMedium->setChecked(newSize > 110 && newSize <= 160);
            iconBig->setChecked(newSize > 160);
            IniManager::instance()->setValue("WallPaper/IconSize", newSize);
        }
        e->accept();
        return;
    }
    return QListView::wheelEvent(e);
}

/**
 * @brief 拖拽进入事件：判断是否接受拖入的数据
 * @param e 事件对象
 */
void IconView::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls()) {
        if (e->source() == this) {
            e->setDropAction(Qt::MoveAction);
            e->accept();
        } else {
            e->acceptProposedAction();
        }
    } else {
        e->ignore();
    }
}

/**
 * @brief 拖拽移动事件：更新拖拽目标反馈
 * @param e 事件对象
 */
void IconView::dragMoveEvent(QDragMoveEvent *e)
{
    if (this == e->source()) {
        return QListView::dragMoveEvent(e);
    }
    e->accept();
}

/**
 * @brief 拖放事件：处理文件或图标位置落下
 * @param e 事件对象
 */
void IconView::dropEvent(QDropEvent *e)
{
    if (this != e->source()) {
        if (e->mimeData()->hasUrls() && !indexAt(e->pos()).isValid()) {
            QList<QUrl> urls = e->mimeData()->urls();
            if (!this->indexAt(e->pos()).isValid()) {
                //do the file move job
                FileOperationJob *fileOpJob = new FileOperationJob;
                fileOpJob->setOperationFlag(FILE_OPERATION_MOVE);
                fileOpJob->setOrigList(urls);
                QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
                if(model)
                {
                    QModelIndex sourceIndex = m_proxyModel->mapToSource(this->rootIndex());
                    fileOpJob->setDestDir(model->filePath(sourceIndex));
                }

                QThread *fileOpThread = new QThread;
                fileOpJob->moveToThread(fileOpThread);
                connect(fileOpThread, &QThread::started, fileOpJob, &FileOperationJob::jobStart);
                connect(fileOpThread, &QThread::finished, fileOpJob, &FileOperationJob::deleteLater);
                connect(fileOpThread, &QThread::finished, fileOpThread, &QThread::deleteLater);
                fileOpThread->start();
            }
        }
    }
    QListView::dropEvent(e);
}

/**
 * @brief 键盘按下事件：处理快捷键与键入搜索
 * @param event 事件
 */
void IconView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_F2) {
        renameFile();
    } else if (event->key() == Qt::Key_Space) {
        openFile();
    } else if (event->key() == Qt::Key_Delete) {
        deleteFile();
    } else if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_C) {
        copyFile();
    } else if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_X) {
        cutFile();
    } else if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_V) {
        pauseFile();
    } else if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_Z) {
        undoDelete();
    } else if ((event->modifiers() & Qt::ControlModifier) && (event->modifiers() & Qt::ShiftModifier) && event->key() == Qt::Key_A) {
        slotsnewFolder();
    } else if ((event->modifiers() & Qt::ControlModifier) && (event->modifiers() & Qt::ShiftModifier) && event->key() == Qt::Key_B) {
        slotsnewTxt();
    } else if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_A) {
        selectAll();
    } else if ((event->modifiers() & Qt::ControlModifier) && (event->modifiers() & Qt::AltModifier) && event->key() == Qt::Key_T) {
        slotsopenTerminal();
    } else if (event->key() == Qt::Key_F5) {
        onIconRefreash();
    } else if (event->key() == Qt::Key_Enter ||  event->key() == Qt::Key_Return ) {
        openFile();
    } else if (event->key() == Qt::Key_Escape) {
        m_typeAhead.clear();
        QListView::keyPressEvent(event);
    } else {
        // 键入即搜索：无修饰符的可打印字符 → 按显示名前缀匹配并选中定位
        const bool plainTyping =
            (event->modifiers() == Qt::NoModifier || event->modifiers() == Qt::ShiftModifier)
            && !event->text().trimmed().isEmpty()
            && event->key() != Qt::Key_Backspace
            && event->key() != Qt::Key_Tab
            && event->key() < Qt::Key_F1;
        if (plainTyping) {
            m_typeAhead += event->text();
            m_typeAheadTimer->start(900);
            // m_rootIndex 是源模型索引，代理模型需用映射后的根索引取行
            const QModelIndex proxyRoot = m_proxyModel->mapFromSource(m_rootIndex);
            QStringList names;
            const int count = m_proxyModel->rowCount(proxyRoot);
            for (int i = 0; i < count; ++i) {
                names << m_proxyModel->index(i, 0, proxyRoot).data(Qt::DisplayRole).toString();
            }
            const QString hit = DesktopUtils::findTypeAheadMatch(names, m_typeAhead);
            if (!hit.isEmpty()) {
                for (int i = 0; i < count; ++i) {
                    const QModelIndex index = m_proxyModel->index(i, 0, proxyRoot);
                    if (index.data(Qt::DisplayRole).toString() == hit) {
                        setCurrentIndex(index);
                        scrollTo(index, QAbstractItemView::EnsureVisible);
                        break;
                    }
                }
            }
            event->accept();
            return;
        }
        return QListView::keyPressEvent(event);
    }
}

// ================= 自绘右键菜单实现（与 Spark-Hub v2 设计语言对齐） =================
DesktopMenu::DesktopMenu(QWidget *parent)
    : QMenu(parent)
{
    setWindowFlags(windowFlags() | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setStyle(new DesktopMenuStyle);
}

/**
 * @brief 标记危险操作（如删除确认）
 * @param action 动作对象
 */
void DesktopMenu::markDanger(QAction *action)
{
    if (action) {
        m_dangerActions.insert(action);
    }
}

/**
 * @brief 重绘事件：绘制控件内容
 * @param event 事件
 */
void DesktopMenu::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    // 浅/深主题（跟随 qApp->sparkDark，由 MainQss-DarkTheme 联动）
    const bool dark = qApp->property("sparkDark").toBool();
    const QColor bgColor       = dark ? QColor(23, 29, 44, 247)    : QColor(255, 255, 255, 247);
    const QColor borderColor   = dark ? QColor(255, 255, 255, 20)  : QColor(15, 23, 42, 18);
    const QColor textColor     = dark ? QColor(230, 234, 242)      : QColor(15, 23, 42);
    const QColor dimColor      = dark ? QColor(94, 106, 130)       : QColor(148, 163, 184);
    const QColor shortcutColor = dark ? QColor(94, 106, 130)       : QColor(148, 163, 184);
    const QColor sepColor      = dark ? QColor(255, 255, 255, 23)  : QColor(15, 23, 42, 20);
    const QColor hoverBg       = QColor(79, 107, 255, 26);
    const QColor hoverText     = QColor(79, 107, 255);
    const QColor dangerColor   = QColor(229, 72, 77);

    // 背景：圆角 12 + 细描边
    QPainterPath bgPath;
    bgPath.addRoundedRect(rect().adjusted(0, 0, -1, -1), 12, 12);
    p.fillPath(bgPath, bgColor);
    p.setPen(QPen(borderColor, 1));
    p.drawPath(bgPath);

    QFont itemFont = font();
    itemFont.setPixelSize(13);
    p.setFont(itemFont);

    for (QAction *action : actions()) {
        if (!action->isVisible()) {
            continue;
        }
        const QRect r = actionGeometry(action);
        if (r.height() <= 0) {
            continue;
        }
        if (action->isSeparator()) {
            p.fillRect(r.x() + 8, r.y() + r.height() / 2, r.width() - 16, 1, sepColor);
            continue;
        }

        const bool active = (action == activeAction()) && action->isEnabled();
        const bool danger = m_dangerActions.contains(action);
        const bool disabled = !action->isEnabled();

        const QColor color2 = disabled ? dimColor
                            : danger   ? dangerColor
                            : active   ? hoverText : textColor;
        const QColor shortcutColor2 = disabled ? dimColor : shortcutColor;

        // 悬停底板：品牌蓝 10%，危险项红 10%
        if (active) {
            QPainterPath pillPath;
            pillPath.addRoundedRect(r.adjusted(4, 1, -4, -1), 8, 8);
            p.fillPath(pillPath, danger ? QColor(229, 72, 77, 26) : hoverBg);
        }

        // 勾选态（视图 / 排序）
        if (action->isCheckable()) {
            p.save();
            QFont checkFont = itemFont;
            checkFont.setPixelSize(12);
            checkFont.setBold(action->isChecked());
            p.setFont(checkFont);
            p.setPen(action->isChecked() ? hoverText : color2);
            p.drawText(QRect(r.x() + 6, r.y(), 18, r.height()), Qt::AlignCenter,
                       action->isChecked() ? QStringLiteral("✓") : QString());
            p.restore();
        }

        // 图标
        if (!action->icon().isNull()) {
            QRect iconRect(r.x() + 8, r.y(), 16, r.height());
            if (action->isCheckable()) {
                iconRect.moveLeft(r.x() + 26);
            }
            action->icon().paint(&p, iconRect, Qt::AlignCenter, QIcon::Normal);
        }

        // 文字 / 快捷键
        QString text = action->text();
        QString shortcut;
        const int tabPos = text.indexOf('\t');
        if (tabPos >= 0) {
            shortcut = text.mid(tabPos + 1);
            text = text.left(tabPos);
        }

        const int textLeft = r.x() + 34;
        p.setPen(color2);
        p.setFont(itemFont);
        p.drawText(QRect(textLeft, r.y(), r.width() - textLeft - (action->menu() ? 24 : 12), r.height()),
                   Qt::AlignVCenter | Qt::AlignLeft, text);

        if (!shortcut.isEmpty()) {
            p.setPen(shortcutColor2);
            p.drawText(r.adjusted(0, 0, -10, 0), Qt::AlignVCenter | Qt::AlignRight, shortcut);
        }

        // 子菜单箭头
        if (action->menu()) {
            const qreal cx = r.right() - 11;
            const qreal cy = r.center().y();
            QPolygonF arrow;
            arrow << QPointF(cx - 2.5, cy - 4) << QPointF(cx + 2.5, cy) << QPointF(cx - 2.5, cy + 4);
            p.setPen(Qt::NoPen);
            p.setBrush(color2);
            p.drawPolygon(arrow);
        }
    }
}
