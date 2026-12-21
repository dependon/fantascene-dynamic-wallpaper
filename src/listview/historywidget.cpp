#include "historywidget.h"
#include "ui_historywidget.h"
#include "view.h"
#include "application.h"
#include "utils/customtitlebar.h"
#include "utils/inpageui.h"
#include "playlistsettingdialog.h"
#include "db/dbmanager.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QSet>
#include <QDebug>
#include <QIcon>
#include <QResizeEvent>

historyWidget::historyWidget(QWidget *parent, bool embedded) :
    QWidget(parent),
    ui(new Ui::historyWidget),
    m_embedded(embedded)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    resize(HISTORYWINDOWWIDTH, HISTORYWINDOWHEIGHT);

    // ---- QSS v2：图标与变体 ----
    ui->label_headerIcon->setPixmap(QIcon(":/icons/nav-history.svg").pixmap(24, 24));
    ui->label_headerIcon->setProperty("role", "bigIcon");
    ui->btnClose->setProperty("variant", "ghost");
    ui->btnClose->setIcon(QIcon(":/icons/close.svg"));
    ui->btnClose->setIconSize(QSize(15, 15));
    ui->importBtn->setProperty("variant", "primary");
    ui->importBtn->setIcon(QIcon(":/icons/upload-white.svg"));
    ui->importBtn->setIconSize(QSize(15, 15));
    ui->setWallPaper->setProperty("variant", "primary");
    ui->setWallPaper->setIcon(QIcon(":/icons/check-white.svg"));
    ui->setWallPaper2->setIcon(QIcon(":/icons/check.svg"));
    ui->delWallPaper->setProperty("variant", "danger");
    ui->delWallPaper->setIcon(QIcon(":/icons/trash-red.svg"));
    ui->label_playIcon->setPixmap(QIcon(":/icons/nav-history.svg").pixmap(16, 16));
    ui->moreSetting->setIcon(QIcon(":/icons/sliders.svg"));
    ui->addPlaylistBtn->setIcon(QIcon(":/icons/plus.svg"));
    ui->deletePlaylist->setProperty("variant", "danger");
    ui->deletePlaylist->setIcon(QIcon(":/icons/trash-red.svg"));
    ui->btn_reload->setIcon(QIcon(":/icons/refresh.svg"));
    ui->btn_select->setIcon(QIcon(":/icons/image.svg"));
    for (QPushButton *b : { ui->importBtn, ui->setWallPaper, ui->setWallPaper2, ui->delWallPaper,
                            ui->moreSetting, ui->addPlaylistBtn, ui->deletePlaylist,
                            ui->btn_reload, ui->btn_select }) {
        b->setIconSize(QSize(15, 15));
    }

    m_viewHistory = new view(this);
    ui->verticalLayout->addWidget(m_viewHistory);
    setWindowTitle(tr("历史壁纸"));

    connect(dApp, &Application::addPaperView, m_viewHistory, &view::addPath);
    //文件
    m_viewHistory->setFiles(dApp->m_allPath);


    m_viewPlayList = new view(this);
    m_viewPlayList->setCompactMode(true);
    ui->layoutPlaylist->addWidget(m_viewPlayList);
    connect(dApp, &Application::addplaylist, m_viewPlayList, &view::addPath);
    //文件
    m_viewPlayList->setFiles(dApp->m_playlistPath);
    ui->loopBox->setChecked(dApp->m_isPlayList);

    if(dApp->m_currentScreenNum > 1)
    {
        ui->setWallPaper2->setVisible(true);
    }
    else
    {
        ui->setWallPaper2->setVisible(false);
    }

    connect(m_viewHistory,&view::sigClickedChange,this,&historyWidget::on_clickedChange,Qt::QueuedConnection);

    ui->lbl_Name->setWordWrap(false);
    ui->lbl_Path->setWordWrap(false);
    ui->lbl_thumbPath->setWordWrap(false);

    connect(ui->btnClose, &QPushButton::clicked, this, [this]() {
        if (m_embedded) {
            Q_EMIT backRequested();
        } else {
            hide();
        }
    });
    updateCounts();

    if (m_embedded) {
        // 嵌入右侧显示区：不再安装独立窗口标题栏，关闭按钮改为返回
        ui->btnClose->hide();
    } else {
        FramelessWindowHelper::install(this, windowTitle());
    }
}

historyWidget::~historyWidget()
{
    delete ui;
}

/**
 * @brief 窗口显示事件：同步界面状态
 * @param event 事件
 */
void historyWidget::showEvent(QShowEvent *event)
{
    return QWidget::showEvent(event);
}

/**
 * @brief 处理 Qt 事件（主要是语言/主题变更事件）
 * @param event 事件
 */
void historyWidget::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        ui->retranslateUi(this);
    }
    QWidget::changeEvent(event);
}

/**
 * @brief 响应界面元素「setWallPaper」点击的槽函数
 */
void historyWidget::on_setWallPaper_clicked()
{
    if (m_viewHistory->m_allItemInfo.size() > m_viewHistory->currentIndex().row() && m_viewHistory->currentIndex().row() >= 0) {
        QString path = m_viewHistory->m_allItemInfo[m_viewHistory->currentIndex().row()].path;
        dApp->setWallPaper(path);
    }
    updateCounts();
    Q_EMIT dApp->saveSetting();

}

/**
 * @brief 响应界面元素「delWallPaper」点击的槽函数：弹窗提示
 */
void historyWidget::on_delWallPaper_clicked()
{
    if (m_viewHistory->m_allItemInfo.size() > m_viewHistory->currentIndex().row() && m_viewHistory->currentIndex().row() >= 0) {
        QString path = m_viewHistory->m_allItemInfo[m_viewHistory->currentIndex().row()].path;
        dApp->removeLocalPaths(QStringList(path));
        m_viewHistory->m_allItemInfo.removeAt(m_viewHistory->currentIndex().row());
        m_viewHistory->refresh();
    }  else if (m_viewHistory->currentIndex().row() < 0 && m_viewHistory->m_allItemInfo.size() > 0) {
        if (InPageUi::confirm(tr("Delete!!"), tr("Delete all history imports ?"))) {
            m_viewHistory->m_allItemInfo.clear();
            dApp->clearLocalPaths();
            m_viewHistory->refresh();
        }
    }
    updateCounts();
    Q_EMIT dApp->saveSetting();
}

/**
 * @brief 响应界面元素「importBtn」点击的槽函数：文件操作
 */
void historyWidget::on_importBtn_clicked()
{
    QStringList list ;
    if(dApp->m_isNoMpvPause)
    {
        Q_EMIT dApp->setMpvpause();
        dApp->m_isNoMpvPause = false;
        InPageUi::FileRequest req;
        req.preset = InPageUi::FileRequest::Preset::ImportVideos;
        list = InPageUi::pickFiles(this, req);

        Q_EMIT dApp->setMpvPlay();
        dApp->m_isNoMpvPause = true;
    }
    for (QString path : list) {
        if (!dApp->getThumbnail(path).isNull()) {
            dApp->addLocalPaths(QStringList(path));
            m_viewHistory->addPath(path);
        }
    }
    updateCounts();
    Q_EMIT dApp->saveSetting();
}

/**
 * @brief 响应界面元素「addPlaylistBtn」点击的槽函数
 */
void historyWidget::on_addPlaylistBtn_clicked()
{
    if (m_viewHistory->m_allItemInfo.size() > m_viewHistory->currentIndex().row() && m_viewHistory->currentIndex().row() >= 0) {
        QString path = m_viewHistory->m_allItemInfo[m_viewHistory->currentIndex().row()].path;
        dApp->addPlayListaths(QStringList(path));
        dApp->m_playlistPath = dApp->convertQStringListToSet( dApp->m_allPath).values();
        m_viewPlayList->setFiles(dApp->m_playlistPath);
        m_viewPlayList->refresh();
    }
    updateCounts();
    Q_EMIT dApp->saveSetting();
}

/**
 * @brief 响应界面元素「moreSetting」点击的槽函数
 */
void historyWidget::on_moreSetting_clicked()
{
    if (m_embedded && InPageUi::isAttached()) {
        // 循环播放设置不弹出独立窗口，在右侧显示区中央以浮层面板显示
        if (!m_playlistDlg) {
            m_playlistDlg = new PlaylistSettingDialog(nullptr, true);
        }
        InPageUi::showPanel(m_playlistDlg, true, false);
        return;
    }
    PlaylistSettingDialog a;
    a.exec();
}

/**
 * @brief 响应界面元素「loopBox」点击的槽函数
 * @param checked 选中状态
 */
void historyWidget::on_loopBox_clicked(bool checked)
{
    dApp->setisPlayList(checked);
    updateCounts();
    Q_EMIT dApp->saveSetting();
}

/**
 * @brief 响应界面元素「deletePlaylist」点击的槽函数：弹窗提示
 */
void historyWidget::on_deletePlaylist_clicked()
{
    if (m_viewPlayList->m_allItemInfo.size() > m_viewPlayList->currentIndex().row() && m_viewPlayList->currentIndex().row() >= 0) {
        QString path = m_viewPlayList->m_allItemInfo[m_viewPlayList->currentIndex().row()].path;
        dApp->removePlayListPaths(QStringList(path));
        m_viewPlayList->m_allItemInfo.removeAt(m_viewPlayList->currentIndex().row());
        m_viewPlayList->refresh();
    } else if (m_viewPlayList->currentIndex().row() < 0 && m_viewPlayList->m_allItemInfo.size() > 0) {
        if (InPageUi::confirm(tr("Delete!!"), tr("Delete all playback ?"))) {
            m_viewPlayList->m_allItemInfo.clear();
            dApp->clearPlayListPaths();
            m_viewPlayList->refresh();
        }
    }
    updateCounts();
    Q_EMIT dApp->saveSetting();
}

/**
 * @brief 响应界面元素「setWallPaper2」点击的槽函数
 */
void historyWidget::on_setWallPaper2_clicked()
{
    if (m_viewHistory->m_allItemInfo.size() > m_viewHistory->currentIndex().row() && m_viewHistory->currentIndex().row() >= 0) {
        QString path = m_viewHistory->m_allItemInfo[m_viewHistory->currentIndex().row()].path;
        dApp->setWallPaper2(path);
    }
    updateCounts();
    Q_EMIT dApp->saveSetting();
}

/**
 * @brief on_clickedChange：
 * @param path 路径
 */
void historyWidget::on_clickedChange(const QString &path)
{
    WallpaperData wallpaperData = DBManager::instance()->getData(path);
    QString thumbnail = dApp->getThumbnailPath(path);
    m_fullName = wallpaperData.name;
    m_fullPath = wallpaperData.path;
    m_fullThumb = thumbnail;
    updateDetailTexts();
    ui->lbl_thumb->setPixmap(dApp->getThumbnail(path));
    updateCounts();
}

/**
 * @brief 更新DetailTexts：
 */
void historyWidget::updateDetailTexts()
{
    const auto elide = [](QLabel *lbl, const QString &text) {
        const int w = qMax(20, lbl->width() - 2);
        lbl->setText(lbl->fontMetrics().elidedText(text, Qt::ElideMiddle, w));
    };
    elide(ui->lbl_Name, m_fullName);
    elide(ui->lbl_Path, m_fullPath);
    elide(ui->lbl_thumbPath, m_fullThumb);
}

/**
 * @brief 尺寸变化事件：重新布局子控件
 * @param event 事件
 */
void historyWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateDetailTexts();
}

/**
 * @brief 更新Counts：
 */
void historyWidget::updateCounts()
{
    const int total = m_viewHistory->m_allItemInfo.size();
    const int row = m_viewHistory->currentIndex().row();
    if (row >= 0 && row < total) {
        ui->label_count->setText(QString(tr("共 %1 个 · 已选 %2 个")).arg(total).arg(row + 1));
    } else {
        ui->label_count->setText(QString(tr("共 %1 个")).arg(total));
    }
    if (m_viewPlayList) {
        ui->label_playCount->setText(QString(tr("%1 个")).arg(m_viewPlayList->m_allItemInfo.size()));
    }
}

/**
 * @brief 响应界面元素「btn reload」点击的槽函数
 */
void historyWidget::on_btn_reload_clicked()
{
    // 详情区标签显示的是省略后的文本，刷新缩略图必须使用完整路径
    if (m_fullPath.isEmpty()) {
        return;
    }
    const QString path = m_fullPath;
    QPixmap pix = dApp->reloadThumbnail(path);
    for(int i =0 ; i< m_viewHistory->m_allItemInfo.size();i++)
    {
        if(m_viewHistory->m_allItemInfo.at(i).path == path)
        {
            m_viewHistory->m_allItemInfo[i].image = pix;
        }
    }
    m_viewHistory->refresh();
    ui->lbl_thumb->setPixmap(pix);
}


/**
 * @brief 响应界面元素「btn select」点击的槽函数：文件操作
 */
void historyWidget::on_btn_select_clicked()
{
    QString str;
    InPageUi::FileRequest req;
    req.preset = InPageUi::FileRequest::Preset::ThumbnailImage;
    if(dApp->m_isNoMpvPause)
    {
        Q_EMIT dApp->setMpvpause();
        dApp->m_isNoMpvPause = false;
        str = InPageUi::pickFile(this, req);

        Q_EMIT dApp->setMpvPlay();
        dApp->m_isNoMpvPause = true;
    }
    else
    {
        str = InPageUi::pickFile(this, req);
    }
    if(str.isEmpty() || m_fullPath.isEmpty())
    {
        return ;
    }
    const QString path = m_fullPath;
    QPixmap pix = dApp->setNewThumbnail(path,str);
    for(int i =0 ; i< m_viewHistory->m_allItemInfo.size();i++)
    {
        if(m_viewHistory->m_allItemInfo.at(i).path == path)
        {
            m_viewHistory->m_allItemInfo[i].image = pix;
        }
    }
    m_viewHistory->refresh();
    ui->lbl_thumb->setPixmap(pix);

}

