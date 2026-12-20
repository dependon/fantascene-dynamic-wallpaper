#include "localwidget.h"
#include "ui_localwidget.h"
#include "view.h"
#include "../application.h"
#include "utils/customtitlebar.h"
#include <QStandardPaths>
#include <QDirIterator>
#include <QFileSystemWatcher>
#include <QDebug>
#include <QDir>
#include <QLineEdit>
#include <QPushButton>
#include <QIcon>
#include <QFileInfo>
const QStringList filetypes {
    "3g2", "3ga", "3gp", "3gp2", "3gpp", "amv", "asf", "asx", "avf", "avi", "bdm", "bdmv",\
    "bik", "clpi", "cpi", "dat", "divx", "drc", "dv", "dvr-ms", "f4v", "flv", "gvi", "gxf", \
    "hdmov", "hlv", "iso", "letv", "lrv", "m1v", "m2p", "m2t", "m2ts", "m2v", "m3u", "m3u8",\
    "m4v", "mkv", "moov", "mov", "mov", "mp2", "mp2v", "mp4", "mp4v", "mpe", "mpeg", "mpeg1",\
    "mpeg2", "mpeg4", "mpg", "mpl", "mpls", "mpv", "mpv2", "mqv", "mts", "mts", "mtv", "mxf", \
    "mxg", "nsv", "nuv", "ogg", "ogm", "ogv", "ogx", "ps", "qt", "qtvr", "ram", "rec", "rm", \
    "rm", "rmj", "rmm", "rms", "rmvb", "rmx", "rp", "rpl", "rv", "rvx", "thp", "tod", "tp",\
    "trp", "ts", "tts", "txd", "vcd", "vdr", "vob", "vp8", "vro", "webm", "wm", "wmv", "wtv", "xesc", "xspf",\
    "mp3", "ogg", "wav", "wma", "m4a", "aac", "ac3", "ape", "flac", "ra", "mka", "dts", "opus","html","htm"
};

LocalWidget::LocalWidget(QWidget *parent, bool embedded) :
    QWidget(parent),
    ui(new Ui::LocalWidget),
    m_embedded(embedded)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    setWindowTitle(tr("本地壁纸"));
    resize(LOCALWINDOWWIDTH, LOCALWINDOWHEIGHT);

    // ---- QSS v2：图标与变体 ----
    ui->label_headerIcon->setPixmap(QIcon(":/icons/nav-local.svg").pixmap(24, 24));
    ui->btnClose->setProperty("variant", "ghost");
    ui->btnClose->setIcon(QIcon(":/icons/close.svg"));
    ui->btnClose->setIconSize(QSize(15, 15));
    ui->btn_refresh->setIcon(QIcon(":/icons/refresh.svg"));
    ui->btn_refresh->setIconSize(QSize(15, 15));
    ui->btn_use->setProperty("variant", "primary");
    ui->btn_use->setIcon(QIcon(":/icons/check-white.svg"));
    ui->btn_use->setIconSize(QSize(15, 15));
    ui->edit_search->addAction(QIcon(":/icons/search.svg"), QLineEdit::LeadingPosition);

    m_viewLocal = new view(this);
    ui->verticalLayout->addWidget(m_viewLocal);
#ifdef Q_OS_WIN
    m_strLocalPATH = QApplication::applicationDirPath()+"/fantascene";
#else
    m_strLocalPATH = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)+"/fantascene";
#endif
    searchVideoFiles(m_strLocalPATH);
    applyFilter();
    ui->label_count->setText(QString(tr("共 %1 个视频")).arg(m_allPath.size()));
    m_fileWacher =new QFileSystemWatcher(this);
    m_fileWacher->addPath(m_strLocalPATH);
    QObject::connect(m_fileWacher, &QFileSystemWatcher::directoryChanged,this, &LocalWidget::on_directoryChanged);
    watchDirectory(m_strLocalPATH,*m_fileWacher);

    connect(ui->edit_search, &QLineEdit::textChanged, this, [this](const QString &) { applyFilter(); });
    connect(ui->btn_refresh, &QPushButton::clicked, this, [this]() {
        rescan();
    });
    connect(ui->btn_use, &QPushButton::clicked, this, [this]() {
        int row = m_viewLocal->currentIndex().row();
        if (row >= 0 && row < m_viewLocal->m_allItemInfo.size()) {
            const QString path = m_viewLocal->m_allItemInfo.at(row).path;
            dApp->setWallPaper(path);
            dApp->saveSetting();
            ui->label_selected->setText(QString(tr("已应用：")) + QFileInfo(path).completeBaseName());
        }
    });
    connect(ui->btnCancel, &QPushButton::clicked, this, [this]() {
        if (m_embedded) {
            Q_EMIT backRequested();
        } else {
            hide();
        }
    });
    connect(ui->btnClose, &QPushButton::clicked, this, [this]() {
        if (m_embedded) {
            Q_EMIT backRequested();
        } else {
            hide();
        }
    });
    connect(m_viewLocal, &view::sigClickedChange, this, [this](const QString &path) {
        ui->label_selected->setText(QString(tr("已选：")) + QFileInfo(path).completeBaseName());
    });

    QString str=tr("Please place the local video on:");
    ui->label->setText(str+m_strLocalPATH);
    if (m_embedded) {
        // 嵌入右侧显示区：不再安装独立窗口标题栏，关闭按钮改为返回
        ui->btnClose->hide();
    } else {
        FramelessWindowHelper::install(this, windowTitle());
    }
}

/**
 * @brief 按关键字过滤壁纸列表
 */
void LocalWidget::applyFilter()
{
    if (!m_viewLocal)
        return;
    const QString key = ui->edit_search->text().trimmed();
    QStringList filtered;
    for (const QString &p : m_allPath) {
        if (key.isEmpty() || QFileInfo(p).fileName().contains(key, Qt::CaseInsensitive)) {
            filtered << p;
        }
    }
    m_viewLocal->setFiles(filtered);
    m_viewLocal->refresh();
    ui->label_selected->setText(tr("已选：未选择"));
}

/**
 * @brief 重新扫描本地壁纸目录
 */
void LocalWidget::rescan()
{
    m_allPath.clear();
    searchVideoFiles(m_strLocalPATH);
    applyFilter();
    ui->label_count->setText(QString(tr("共 %1 个视频")).arg(m_allPath.size()));
}

LocalWidget::~LocalWidget()
{
    delete ui;
}

/**
 * @brief 返回所有本地壁纸路径
 * @return 结果列表
 */
QStringList LocalWidget::getAllpath()
{
    QDir dir(m_strLocalPATH);

    if (!dir.exists()) {
        dir.mkpath(".");
    }
    QStringList reStrList;
    QDirIterator it(m_strLocalPATH, QDir::Files |  QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QString filePath = it.next();

        reStrList << filePath;
    }
    return reStrList;
}
/**
 * @brief 递归搜索目录下的视频文件
 * @param path 路径
 */
void LocalWidget::searchVideoFiles(const QString& path)
{
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
        return ;
    }
    // 遍历当前目录下的所有文件和文件夹
    QFileInfoList fileList = dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);

    for (const QFileInfo& fileInfo: fileList) {
        if (fileInfo.isDir()) {
            // 如果是文件夹，则递归调用函数
            searchVideoFiles(fileInfo.absoluteFilePath());
        } else {
            // 如果是文件，则检查文件是否为视频文件
            QString extension = fileInfo.suffix().toLower();
             if (filetypes.contains(extension)) {
                // 这是一个视频文件，进行相应的操作
                m_allPath << fileInfo.absoluteFilePath();
            }
        }
    }
}

/**
 * @brief 处理 Qt 事件（主要是语言/主题变更事件）
 * @param event 事件
 */
void LocalWidget::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        ui->retranslateUi(this);
    }
    QWidget::changeEvent(event);
}

/**
 * @brief 响应界面元素「playBtn」点击的槽函数
 */
void LocalWidget::on_playBtn_clicked()
{

}

/**
 * @brief on_directoryChanged：
 * @param path 路径
 */
void LocalWidget::on_directoryChanged(const QString &path)
{
    qDebug()<< path;
    rescan();
    watchDirectory(m_strLocalPATH,*m_fileWacher);
}

/**
 * @brief 监听目录变化
 * @param path 路径
 * @param watcher 目录监视器
 */
void LocalWidget::watchDirectory(const QString& path, QFileSystemWatcher& watcher)
{
    QDir dir(path);
    if (!dir.exists()) {
        return;
    }

    watcher.addPath(path);
    qDebug() << "Watching directory:" << path;

    QStringList subdirs = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& subdir : subdirs) {
        QString subPath = path + QDir::separator() + subdir;
        watchDirectory(subPath, watcher);
    }
}

/**
 * @brief on_fileChanged：文件操作
 * @param path 路径
 */
void LocalWidget::on_fileChanged(const QString &path)
{
    //未知原因,不触发
    return ;
    if(QFile::exists(path))
    {
        if(!m_allPath.contains(path))
        {
            m_allPath.push_back(path);
            m_viewLocal->addPath(path);

        }

    }
    else {
        if(m_allPath.contains(path))
        {
            m_allPath.push_back(path);
            m_viewLocal->removePath(path);
        }
    }
}
