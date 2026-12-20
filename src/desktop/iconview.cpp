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

//#include <gio/gdesktopappinfo.h>

#include <QMenu>
#include <QAction>

#include <QApplication>
#include <QClipboard>

#include <QMimeData>

#include <QThread>

#include <QDebug>
#include <QLineEdit>
#include <QKeyEvent>
#include <QProcess>
#include "application.h"
#include "inimanager.h"
#include "gioclass.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QFileSystemWatcher>
#include <QTimer>

#define ICONSIZE_SMALL 100
#define ICONSIZE_MEDIUM 140
#define ICONSIZE_BIG 180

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

    //QIcon::setThemeName("ukui-icon-theme");

    mId = id;

    fileModel = new FileModel;
    m_rootIndex = fileModel->setRootPath(rootPath);

    m_proxyModel = new CustomSortFilterProxyModel;
    m_proxyModel->setSourceModel(fileModel);
    m_proxyModel->sort(0,Qt::AscendingOrder);

//    setModel(fileModel);
//    setRootIndex(fileModel->index(rootPath));

//    DelegateIcon *deleget = new DelegateIcon;
//    deleget->setFileModel(fileModel);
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

    wallpaperAction = new QAction(this);
    wallpaperAction->setText(tr("Set Wallpaper") + "\tF3");
    wallpaperAction->setShortcut(QKeySequence("F3"));
    wallpaperAction->setIcon(themeIcon(QStringList() << "preferences-desktop-wallpaper" << "video-display" << "wallpaper"));
    connect(wallpaperAction, &QAction::triggered, this, &IconView::slotsWallpaperAction);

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

    // 视图子菜单：大小三档（勾选态）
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

    //TODO: add show propertries action
    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &IconView::customContextMenuRequested, this, &IconView::showContextMenu);

    connect(this, &IconView::doubleClicked, this, &IconView::openFile);
    connect(this, &QListView::indexesMoved, this, &IconView::onindexesMoved);

    m_rootPath = rootPath;

    // 图标三档：大 180 / 中 140 / 小 100，默认中档；兼容旧配置值
    int iconSize = ICONSIZE_MEDIUM;
    if (IniManager::instance()->contains("WallPaper/IconSize")) {
        int storedSize = IniManager::instance()->value("WallPaper/IconSize").toInt();
        if (storedSize > 10) {
            iconSize = storedSize;
        }
    }
    if (iconSize != ICONSIZE_SMALL && iconSize != ICONSIZE_MEDIUM && iconSize != ICONSIZE_BIG) {
        iconSize = iconSize > 160 ? ICONSIZE_BIG : (iconSize > 110 ? ICONSIZE_MEDIUM : ICONSIZE_SMALL);
        IniManager::instance()->setValue("WallPaper/IconSize", iconSize);
    }
    m_currentSize = iconSize;
    setGridSize(QSize(iconSize, iconSize));
    setIconSize(QSize(iconSize / 2, iconSize / 2));
    iconSmall->setChecked(iconSize == ICONSIZE_SMALL);
    iconMedium->setChecked(iconSize == ICONSIZE_MEDIUM);
    iconBig->setChecked(iconSize == ICONSIZE_BIG);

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

    loadDragPositions();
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

    // 新建：文件夹 / 文本文档 / 模板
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

    {
        QString path = QDir::homePath()+"/.Templates";
        QDir directory(path);
        QStringList files = directory.entryList(QDir::Files);
        if (!files.isEmpty()) {
            m_createNew->addSeparator();
            for(QString file : files)
            {
                QString usePath = path +"/"+file;

                QIcon icon = GioClass::getIcon(QFileInfo(usePath));
                QAction * action =new QAction(icon,file,nullptr);
                action->setData(usePath);
                m_createNew->addAction(action);
                connect(action, &QAction::triggered, this, &IconView::onNewActionTriggered);
            }
        }
    }

    pasteAction->setEnabled(QApplication::clipboard()->mimeData()->hasUrls());
    renameAction->setEnabled(false);
    propertiesAction->setEnabled(false);
    m_createNew->setEnabled(true);
    m_openSelect->setEnabled(true);

    if (!indexAt(mLastPos).isValid()) {
        clearSelection();

        // 空白处菜单：刷新 / 视图 / 排序方式 / 新建 / 粘贴 / 桌面设置
        m_menu->clear();
        m_menu->addAction(refreshAction);
        m_menu->addSeparator();
        m_menu->addAction(m_viewSizeMenu->menuAction());
        m_menu->addAction(m_sortMenu->menuAction());
        m_menu->addAction(m_createNew->menuAction());
        m_menu->addSeparator();
        m_menu->addAction(pasteAction);
        m_menu->addSeparator();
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
                        QAction * action =new QAction(icon,name,nullptr);
                        action->setData(useFile);
                        m_openSelect->addAction(action);
                        connect(action, &QAction::triggered, this, &IconView::onActionTriggered);
                    }

                    //other
                    QAction * action =new QAction(tr("Select Other Application"),nullptr);
                    m_openSelect->addAction(action);
                    connect(action, &QAction::triggered, this, &IconView::onSetOhterActionTriggered);
                }
            }
        }

        // 文件菜单：打开 / 打开方式 / 剪切 / 复制 / 粘贴 / 重命名 / 删除 / 设为壁纸 / 属性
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
        m_menu->addAction(propertiesAction);
    }
    m_menu->exec(QCursor::pos());
}

void IconView::slotsDesktopSettings()
{
    // 直达主设置窗口
    Q_EMIT dApp->sigActiveWindow();
}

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
    QMessageBox::information(this, tr("Properties"), body);
}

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

void IconView::onSetOhterActionTriggered()
{
    QString filePath = QFileDialog::getOpenFileName(nullptr,tr("Please Select App"),"/usr/share/applications/");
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
        QMessageBox::information(this,tr(""),tr(""));
    }
}

void IconView::onNewActionTriggered()
{
    QAction* action = qobject_cast<QAction*>(sender());
    if (action) {
        QString path = action->data().toString();
        QString apath = action->text();
        QFileInfo fileInfo (path);
        QString suffix = fileInfo.completeSuffix();
        QString baseName = fileInfo.baseName();
        QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        QFile a;
        int i = 1;
        while (i < 99) {
            QString copPath = desktopPath + "/" + baseName + QString::number(i) +"." +suffix;
            if (!a.exists(copPath))
            {
                QFile::copy(path,copPath);
                a.close();
                i = 100;
                break;
            }
            i++;
        }
    }
}

void IconView::startFileSystemWatcher()
{
    fileSystemWatcher = new QFileSystemWatcher(this);
    connect(fileSystemWatcher, &QFileSystemWatcher::directoryChanged, this, &IconView::handleDirectoryChanged);
    fileSystemWatcher->addPath(m_rootPath);
}

void IconView::handleDirectoryChanged(const QString &path)
{
    return ;
    QStringList filePaths = dragPositions.keys();
    for (const QString &filePath : filePaths) {
        if (filePath.startsWith(path)) {
            QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
            QModelIndex index = m_proxyModel->mapFromSource(model->index(filePath));
            qDebug() << "515" <<rectForIndex(index) ;
            if (index.isValid()) {
                QByteArray dragPositionData = dragPositions.value(filePath);
                QStringList dragPositionList = QString(dragPositionData).split(',');
                if (dragPositionList.size() == 2) {
                    int x = dragPositionList[0].toInt();
                    int y = dragPositionList[1].toInt();
//                    moveFileToPosition(this,m_proxyModel,m_rootPath,x,y);
                        qDebug()<< "::"<<QPoint(x,y) << flipX(QPoint(x,y));;
                        qDebug()<< this->gridSize();
                        m_isRefreash = true;
                        setPositionForIndex(QPoint(x,y),index);
                }
            }
        }
    }
}

void IconView::onindexesMoved(const QModelIndexList &indexes)
{
    QMutexLocker locker(&m_mutex);
    qDebug()<<indexes.size();
    QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
    for(QModelIndex index : indexes)
    {
        QModelIndex sourceIndex = m_proxyModel->mapToSource(index);
        QString filePath = model->filePath(sourceIndex);
        QRect rect= rectForIndex(index);
        qDebug()<<"move:" << rect;
        QByteArray dragPositionData = QByteArray::number(rect.x()) + "," + QByteArray::number(rect.y());
        dragPositions.insert(filePath, dragPositionData);
    }
    saveDragPositions();
}

void IconView::onIconRefreash()
{
    dragPositions.clear();
    saveDragPositions();
    QListView::doItemsLayout();
}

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

void IconView::setIconTextSize(int size)
{
    setGridSize(QSize(size, size));
    setIconSize(QSize(size/2, size/2));
}

void IconView::openExeFile(bool isExe)
{
    QProcess *proc = new QProcess;
    QModelIndexList indexes = selectedIndexes();
    QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
    for (int i = 0, imax = indexes.count(); i < imax; ++i) {
        if(model)
        {
            QModelIndex sourceIndex = m_proxyModel->mapToSource(indexes[i]);
            QString fileName = model->filePath(sourceIndex);
            QString MIME = QMimeDatabase().mimeTypeForFile(fileName).name();

            qDebug() << "Execution file now: " + fileName + ", Mime type is: " + MIME;
            if (MIME == "application/x-desktop" && isExe) {
                QString sexec = readSettings(fileName, "Desktop Entry", "Exec");
                if (!sexec.isNull())
                    proc->setWorkingDirectory(readSettings(fileName, "Desktop Entry", "Path"));
                    proc->start(sexec);
            } else if (MIME == "application/vnd.appimage") {
                proc->start(fileName);
            } else {
                QString Url = QString("file:///") + fileName;
                QDesktopServices::openUrl(QUrl(Url));
            }
        }
    }
}

void IconView::saveDragPositions()
{
    QSettings settings("MyApp", "FileExplorer");
    settings.clear();
    for (const QString &filePath : dragPositions.keys()) {
        settings.setValue(filePath, dragPositions.value(filePath));
    }
}

void IconView::loadDragPositions()
{
    QSettings settings("MyApp", "FileExplorer");
    QStringList filePaths = settings.allKeys();
    for (QString &filePath : filePaths) {
        QByteArray dragPositionData = settings.value(filePath).toByteArray();
        if (!dragPositionData.isEmpty()) {
            QStringList dragPositionList = QString(dragPositionData).split(',');
            if (dragPositionList.size() == 2) {
                int x = dragPositionList[0].toInt();
                int y = dragPositionList[1].toInt();
                if (!filePath.startsWith("/"))
                {
                    filePath ="/"+filePath;
                }
                dragPositions.insert(filePath, QByteArray::number(x) + "," + QByteArray::number(y));
            }
        }
    }
    doItemsLayout();
}

void IconView::moveFileToPosition(QListView *listView, QSortFilterProxyModel *proxyModel, const QString &filePath, int x, int y)
{
    QTimer::singleShot(1000,[=]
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
        qDebug() <<  rectForIndex(sourceFileIndex) ;
        setPositionForIndex(QPoint(x,y),sourceFileIndex);

        // 将文件移动到新位置
        QModelIndex targetIndex = listView->indexAt(QPoint(x, y));
        if (!targetIndex.isValid())
        {
            targetIndex = proxyModel->index(0, 0);
        }
        // 将源模型索引转换为代理模型索引
        QModelIndex proxySourceFileIndex = proxyModel->mapFromSource(sourceFileIndex);

        qDebug() <<  rectForIndex(proxySourceFileIndex) ;
        setPositionForIndex(QPoint(x,y),proxySourceFileIndex);

        // 将文件移动到目标索引位置
        proxyModel->moveRow(proxySourceFileIndex.parent(), proxySourceFileIndex.row(), targetIndex.parent(), targetIndex.row());

        // 设置当前索引并滚动到指定位置
        QModelIndex newIndex = proxyModel->mapFromSource(sourceModel->index(targetIndex.row(), targetIndex.column()));
        listView->setCurrentIndex(newIndex);
        listView->scrollTo(newIndex);
    });
}

void IconView::doItemsLayout()
{
    qDebug()<< "refreash";
    QStringList filePaths = dragPositions.keys();

    QListView::doItemsLayout();


    for (const QString &filePath : filePaths) {
        if (filePath.startsWith(m_rootPath))
        {
            QFileSystemModel *model = qobject_cast<QFileSystemModel*>(m_proxyModel->sourceModel());
            QModelIndex index = m_proxyModel->mapFromSource(model->index(filePath));
            qDebug() << "515" <<rectForIndex(index) ;
            if (index.isValid()) {
                QByteArray dragPositionData = dragPositions.value(filePath);
                QStringList dragPositionList = QString(dragPositionData).split(',');
                if (dragPositionList.size() == 2) {
                    int x = dragPositionList[0].toInt();
                    int y = dragPositionList[1].toInt();
                        m_isRefreash = true;
                        int maxCount = model->rowCount(m_rootIndex);
                        // 将文件移动到新位置
                        QModelIndex targetIndex = this->indexAt(QPoint(x, y));
                        if (targetIndex.isValid())
                        {
                            QRect rect = visualRect(index);
                            setPositionForIndex(QPoint(rect.x(),rect.y()),targetIndex);
                        }
                        qDebug()<<"753:"<< model->rowCount(m_rootIndex);

                        setPositionForIndex(QPoint(x,y),index);
                }
            }
        }
    }
    return ;
}

int IconView::flipX(int x) const
{
    return qMax(viewport()->width(), contentsSize().width()) - x;
}

QPoint IconView::flipX(const QPoint &p) const
{
    return QPoint(flipX(p.x()), p.y());
}

void IconView::copyFile()
{
    QModelIndexList list = this->selectedIndexes();
    QStringList addlist;
    for (QModelIndex index : list) {
        QString path = index.data().toString();
        QString addPath = m_rootPath + "/" + path;
        addlist << addPath;
    }
//    QMimeData *selectionMimeData = fileModel->mimeData(list);
//    QApplication::clipboard()->setMimeData(selectionMimeData);
    copyImageToClipboard(addlist,CopyOrCut_COPY);
}

void IconView::cutFile()
{
    QModelIndexList list = this->selectedIndexes();
    QStringList addlist;
    for (QModelIndex index : list) {
        QString path = index.data().toString();
        QString addPath = m_rootPath + "/" + path;
        addlist << addPath;
    }
//    QMimeData *selectionMimeData = fileModel->mimeData(list);
//    QApplication::clipboard()->setMimeData(selectionMimeData);
    copyImageToClipboard(addlist,CopyOrCut_CUT);
}

void IconView::pauseFile()
{
    QList<QUrl> urls = QApplication::clipboard()->mimeData()->urls();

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

void IconView::openFile()
{
    openExeFile(true);
}

void IconView::deleteFile()
{
    QModelIndexList list = this->selectedIndexes();
    FileOperationJob *fileOpJob = new FileOperationJob;
    fileOpJob->setOperationFlag(FILE_OPERATION_TRASH);
    fileOpJob->setOrigList(m_proxyModel->mimeData(list)->urls());

    QThread *fileOpThread = new QThread;
    fileOpJob->moveToThread(fileOpThread);
    connect(fileOpThread, &QThread::started, fileOpJob, &FileOperationJob::jobStart);
    connect(fileOpThread, &QThread::finished, fileOpJob, &FileOperationJob::deleteLater);
    connect(fileOpThread, &QThread::finished, fileOpThread, &QThread::deleteLater);
    fileOpThread->start();
}

void IconView::renameFile()
{
    edit(selectedIndexes().first());
}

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

void IconView::slotsopenTerminal()
{
    QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    QDir::setCurrent(desktopPath);
    QProcess::startDetached(terminalPath());
}

void IconView::slotsIconSizeSmall()
{
    double b = double(ICONSIZE_SMALL)/double(m_currentSize);
    m_currentSize = ICONSIZE_SMALL;
    QStringList filePaths = dragPositions.keys();
    for (const QString &filePath : filePaths)
    {
        QByteArray dragPositionData = dragPositions.value(filePath);
        QStringList dragPositionList = QString(dragPositionData).split(',');
        if (dragPositionList.size() == 2) {
            int x = dragPositionList[0].toInt();
            int y = dragPositionList[1].toInt();
            int nX = (double)x * b;
            int nY = (double)y * b;
            if(nX>(width()-m_currentSize) || nY>(height()-m_currentSize) )
            {
                dragPositions.remove(filePath);
            }
            else {
                dragPositions.insert(filePath, QByteArray::number(nX) + "," + QByteArray::number(nY));
            }

        }
    }
    saveDragPositions();

    iconSmall->setChecked(true);
    iconMedium->setChecked(false);
    iconBig->setChecked(false);
    setIconTextSize(ICONSIZE_SMALL);
    IniManager::instance()->setValue("WallPaper/IconSize",ICONSIZE_SMALL);
}

void IconView::slotsIconSizeMedium()
{
    double b = double(ICONSIZE_MEDIUM)/double(m_currentSize);
    m_currentSize = ICONSIZE_MEDIUM;
    QStringList filePaths = dragPositions.keys();
    for (const QString &filePath : filePaths)
    {
        QByteArray dragPositionData = dragPositions.value(filePath);
        QStringList dragPositionList = QString(dragPositionData).split(',');
        if (dragPositionList.size() == 2) {
            int x = dragPositionList[0].toInt();
            int y = dragPositionList[1].toInt();
            int nX = (double)x * b;
            int nY = (double)y * b;
            if(nX>(width()-m_currentSize) || nY>(height()-m_currentSize) )
            {
                dragPositions.remove(filePath);
            }
            else {
                dragPositions.insert(filePath, QByteArray::number(nX) + "," + QByteArray::number(nY));
            }
        }
    }
    saveDragPositions();
    iconSmall->setChecked(false);
    iconMedium->setChecked(true);
    iconBig->setChecked(false);
    setIconTextSize(ICONSIZE_MEDIUM);
    IniManager::instance()->setValue("WallPaper/IconSize",ICONSIZE_MEDIUM);
}

void IconView::slotsIconSizeBig()
{
    double b = double(ICONSIZE_BIG)/double(m_currentSize);
    m_currentSize = ICONSIZE_BIG;
    QStringList filePaths = dragPositions.keys();
    for (const QString &filePath : filePaths)
    {
        QByteArray dragPositionData = dragPositions.value(filePath);
        QStringList dragPositionList = QString(dragPositionData).split(',');
        if (dragPositionList.size() == 2) {
            int x = dragPositionList[0].toInt();
            int y = dragPositionList[1].toInt();
            int nX = (double)x * b;
            int nY = (double)y * b;
            if(nX>(width()-m_currentSize) || nY>(height()-m_currentSize) )
            {
                dragPositions.remove(filePath);
            }
            else {
                dragPositions.insert(filePath, QByteArray::number(nX) + "," + QByteArray::number(nY));
            }
        }
    }
    saveDragPositions();

    iconSmall->setChecked(false);
    iconMedium->setChecked(false);
    iconBig->setChecked(true);
    setIconTextSize(ICONSIZE_BIG);
    IniManager::instance()->setValue("WallPaper/IconSize",ICONSIZE_BIG);
}

void IconView::slotsWallpaperAction()
{
    //设置壁纸
    Q_EMIT dApp->sigWallpaperAction();
}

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

void IconView::paintEvent(QPaintEvent *e)
{
    return QListView::paintEvent(e);
}

void IconView::mousePressEvent(QMouseEvent *e)
{
    mLastPos = e->pos();
    Q_EMIT sigMouseClick(0);
    QListView::mousePressEvent(e);
}

void IconView::mouseMoveEvent(QMouseEvent *e)
{
    return QListView::mouseMoveEvent(e);
}

void IconView::mouseReleaseEvent(QMouseEvent *e)
{
    Q_EMIT sigMouseClick(1);
    return QListView::mouseReleaseEvent(e);
}

void IconView::focusOutEvent(QFocusEvent *e)
{
    return QListView::focusOutEvent(e);
}

void IconView::closeEvent(QCloseEvent *e)
{
    return QListView::closeEvent(e);
}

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

void IconView::dragMoveEvent(QDragMoveEvent *e)
{
    if (this == e->source()) {
        return QListView::dragMoveEvent(e);
    }
    e->accept();
}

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
    } else {
//        e->ignore();
        const QMimeData *mimeData = e->mimeData();
        if (mimeData->hasUrls()) {
            QPoint dragPosition = e->pos();
            QByteArray dragPositionData = QByteArray::number(dragPosition.x()) + "," + QByteArray::number(dragPosition.y());
            QList<QUrl> urlList = mimeData->urls();
            for (const QUrl &url : urlList) {
                QString filePath = url.toLocalFile();
                qDebug() << "Dropped file: " << filePath << " at position: " << dragPosition;
//                dragPositions.insert(filePath, dragPositionData);
            }
        }
        e->acceptProposedAction();

        QListView::dropEvent(e);
    }
    //return QListView::dropEvent(e);
}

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
    }
    else {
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

void DesktopMenu::markDanger(QAction *action)
{
    if (action) {
        m_dangerActions.insert(action);
    }
}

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
