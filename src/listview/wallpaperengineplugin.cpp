#include "wallpaperengineplugin.h"
#include "ui_wallpaperengineplugin.h"

#include <QFileDialog>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QThread>
#include <QtConcurrent/QtConcurrent>
#include <QMessageBox>
#include <QIcon>

#include "view.h"
#include "application.h"
#include "inimanager.h"
#include "utils/customtitlebar.h"
#include "utils/inpageui.h"

wallpaperEnginePlugin::wallpaperEnginePlugin(QWidget *parent, bool embedded) :
    QWidget(parent),
    ui(new Ui::wallpaperEnginePlugin),
    m_embedded(embedded)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedSize(680, 380);
    setWindowTitle(tr("壁纸引擎插件"));

    // ---- QSS v2：图标与变体 ----
    ui->label_headerIcon->setPixmap(QIcon(":/icons/film.svg").pixmap(16, 16));
    ui->label_bannerIcon->setPixmap(QIcon(":/icons/info.svg").pixmap(16, 16));
    ui->btnClose->setIcon(QIcon(":/icons/close.svg"));
    ui->btnClose->setIconSize(QSize(14, 14));
    ui->setEnginePath->setIcon(QIcon(":/icons/folder.svg"));
    ui->setEnginePath->setIconSize(QSize(15, 15));
    ui->setBtn->setIcon(QIcon(":/icons/check-white.svg"));
    ui->setBtn->setIconSize(QSize(15, 15));
    ui->viewContainer->hide();
    const auto closeAction = [this]() {
        if (m_embedded) {
            Q_EMIT backRequested();
        } else {
            close();
        }
    };
    connect(ui->btnClose, &QPushButton::clicked, this, closeAction);
    connect(ui->cancelBtn, &QPushButton::clicked, this, closeAction);

    m_view = new view(this);
    m_view->setCompactMode(true);
    ui->horizontalLayout->addWidget(m_view);

    QString path = QDir::homePath() +
                   "/.local/share/Steam/steamapps/workshop/content";
    QDir defaultDir(path);
    if (!dApp->m_wallpaperEnginePath.isEmpty()) {
        path = dApp->m_wallpaperEnginePath;
    } else {
        dApp->m_wallpaperEnginePath = path;
        if (defaultDir.exists()) {
            qDebug() << "file dir exit!";
            IniManager::instance()->setValue("WallPaper/wallpaperEnginePath", dApp->m_wallpaperEnginePath);
        } else {
            qDebug() << "file dir no exit";
        }
    }
    ui->enginePath->setText(path);
    refresh(path);
    if (m_embedded) {
        // 嵌入右侧显示区：不再安装独立窗口标题栏，关闭按钮改为返回
        ui->btnClose->hide();
    } else {
        FramelessWindowHelper::install(this, windowTitle());
    }
}

/**
 * @brief 递归查找指定文件
 * @param _filePath 文件路径
 */
void wallpaperEnginePlugin::FindFile(const QString &_filePath)
{
    QDir folder(_filePath);
    QStringList files = folder.entryList(QStringList() << "*.json", QDir::Files);
    qDebug()<< _filePath;
    // 遍历当前文件夹下的所有json文件
    for (const QString& file : files) {
        if (file == "project.json") {
            qDebug() << folder.filePath(file);
            m_JasonList << folder.filePath(file);
        }
    }

    // 遍历当前文件夹下的所有子文件夹
    QStringList folders = folder.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& subfolder : folders) {
        QString subfolderPath = folder.filePath(subfolder);
        FindFile(subfolderPath); // 递归调用，查找子文件夹中的project.json文件
    }
}

/**
 * @brief 读取并解析 JSON 配置文件
 * @param path 路径
 */
void wallpaperEnginePlugin::readJson(const QString &path)
{
    QFile loadFile(path);
    if (!loadFile.open(QIODevice::ReadOnly)) {
        qDebug() << "could't open projects json";
        return;
    }
    QByteArray allData = loadFile.readAll();
    loadFile.close();

    QJsonDocument jsonDoc = QJsonDocument::fromJson(allData);

    QJsonObject rootObj = jsonDoc.object();

    QStringList keys = rootObj.keys();
    wallpaperEengineData data;
    data.JsonPath = path;
    data.JsonBasePath = QFileInfo(path).path();

    data.descrption = rootObj.value("descrption").toString();
    data.path = rootObj.value("path").toString();
    data.general = rootObj.value("general").toString();
    data.preview = rootObj.value("preview").toString();
    data.tags = rootObj.value("tags").toString();
    data.title = rootObj.value("title").toString();
    data.type = rootObj.value("type").toString();
    data.visibility = rootObj.value("visibility").toString();
    data.file = rootObj.value("file").toString();
    m_map.insert(data.JsonPath, data);
}

/**
 * @brief 显示插件视图
 */
void wallpaperEnginePlugin::showView()
{
    QStringList list ;
    for (wallpaperEengineData data : m_map) {

        QString videoPath = data.JsonBasePath + "/" + data.file;
        if (QFileInfo(videoPath).isFile()) {
            list.push_back(videoPath);
        }
    }
    m_view->setFiles(list);
    if (list.isEmpty()) {
        ui->viewContainer->hide();
        setFixedSize(680, 380 + TITLEBAR_HEIGHT);
        return;
    }
    ui->viewContainer->show();
    m_view->refresh();
    setFixedSize(680, 640 + TITLEBAR_HEIGHT);
}

/**
 * @brief 刷新界面显示
 * @param path 路径
 */
void wallpaperEnginePlugin::refresh(const QString &path)
{
    m_JasonList.clear();
    m_map.clear();
#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)

    QThread *th = QThread::create([ = ]() {
        FindFile(path);
        for (QString str : m_JasonList) {
            readJson(str);
        }
        QMetaObject::invokeMethod(this, [this]() { showView(); }, Qt::QueuedConnection);
    });
    connect(th, &QThread::finished, th, &QObject::deleteLater);
    th->start();
#else
    QFuture<void> future = QtConcurrent::run([=](){
        // 并行执行的代码
        FindFile(path);
        for (QString str : m_JasonList) {
            readJson(str);
        }
        QMetaObject::invokeMethod(this, [this]() { showView(); }, Qt::QueuedConnection);
    });
#endif
}

/**
 * @brief 处理 Qt 事件（主要是语言/主题变更事件）
 * @param event 事件
 */
void wallpaperEnginePlugin::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        ui->retranslateUi(this);
    }
    QWidget::changeEvent(event);
}

wallpaperEnginePlugin::~wallpaperEnginePlugin()
{
    delete ui;
}

/**
 * @brief 响应界面元素「setEnginePath」点击的槽函数：文件操作，弹窗提示
 */
void wallpaperEnginePlugin::on_setEnginePath_clicked()
{
    InPageUi::FileRequest req;
    req.preset = InPageUi::FileRequest::Preset::SteamDirectory;
    req.startDir = ui->enginePath->text();
    QString path = InPageUi::pickFiles(this, req).value(0);
    if (!path.isEmpty() && path.toLower().contains("steam")) {
        ui->enginePath->setText(path);
    }
    else if (!path.isEmpty())
    {
       InPageUi::warning(tr("Error"), tr("Not containing the word steam!"));
    }
}

/**
 * @brief 响应界面元素「setBtn」点击的槽函数：持久化配置，弹窗提示
 */
void wallpaperEnginePlugin::on_setBtn_clicked()
{
    QString path = ui->enginePath->text();
    if (!path.isNull() && path.toLower().contains("steam")) {
        refresh(ui->enginePath->text());
        dApp->m_wallpaperEnginePath = ui->enginePath->text();
        IniManager::instance()->setValue("WallPaper/wallpaperEnginePath", dApp->m_wallpaperEnginePath);
    }
    else
    {
       InPageUi::warning(tr("Error"), tr("Not containing the word steam!"));
    }
}
