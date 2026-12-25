#include "wallpaperengineplugin.h"
#include "ui_wallpaperengineplugin.h"

#include <QFileDialog>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QThread>
#include <QMessageBox>
#include <QIcon>

#include "view.h"
#include "application.h"
#include "inimanager.h"
#include "utils/customtitlebar.h"
#include "utils/inpageui.h"
#include <memory>

wallpaperEnginePlugin::wallpaperEnginePlugin(QWidget *parent, bool embedded) :
    QWidget(parent),
    ui(new Ui::wallpaperEnginePlugin),
    m_embedded(embedded)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground, true);
    if (m_embedded) {
        setMinimumSize(660, 360);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    } else {
        setFixedSize(680, 380);
    }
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
 * @brief 递归查找指定目录下的 project.json（限制深度/数量并避免符号链接环）
 * @param dirPath 目录路径
 * @param depth 当前递归深度
 * @param visited 已访问目录集合
 * @param result 扫描结果（仅线程局部）
 */
void wallpaperEnginePlugin::scanDirectory(const QString &dirPath, int depth, QSet<QString> &visited, ScanResult &result)
{
    if (depth > 8 || result.jsonFiles.size() >= 5000) {
        return;
    }
    const QString canonical = QFileInfo(dirPath).canonicalFilePath();
    if (canonical.isEmpty() || visited.contains(canonical)) {
        return;
    }
    visited.insert(canonical);

    QDir folder(dirPath);
    const QStringList files = folder.entryList(QStringList() << "*.json", QDir::Files | QDir::NoDotAndDotDot);
    for (const QString &file : files) {
        if (file == "project.json") {
            result.jsonFiles << folder.filePath(file);
        }
    }

    const QStringList folders = folder.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &subfolder : folders) {
        const QString subfolderPath = folder.filePath(subfolder);
        if (QFileInfo(subfolderPath).isSymLink()) {
            continue;
        }
        scanDirectory(subfolderPath, depth + 1, visited, result);
    }
}

/**
 * @brief 解析单个 project.json 并写入结果映射
 * @param path JSON 文件路径
 * @param map 输出映射
 * @return 解析成功返回 true
 */
bool wallpaperEnginePlugin::parseJsonFile(const QString &path, QMap<QString, wallpaperEengineData> &map)
{
    QFile loadFile(path);
    if (!loadFile.open(QIODevice::ReadOnly)) {
        qDebug() << "could't open projects json";
        return false;
    }
    const QByteArray allData = loadFile.readAll();
    loadFile.close();

    QJsonParseError parseError;
    const QJsonDocument jsonDoc = QJsonDocument::fromJson(allData, &parseError);
    if (parseError.error != QJsonParseError::NoError || !jsonDoc.isObject()) {
        qWarning() << "Invalid project.json:" << path << parseError.errorString();
        return false;
    }

    const QJsonObject rootObj = jsonDoc.object();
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
    map.insert(data.JsonPath, data);
    return true;
}

/**
 * @brief 递归查找指定文件（保留旧接口，仅应在主线程调用）
 * @param _filePath 目录路径
 */
void wallpaperEnginePlugin::FindFile(const QString &_filePath)
{
    ScanResult result;
    QSet<QString> visited;
    scanDirectory(_filePath, 0, visited, result);
    m_JasonList = result.jsonFiles;
}

/**
 * @brief 读取并解析 JSON 配置文件（保留旧接口，仅应在主线程调用）
 * @param path 路径
 */
void wallpaperEnginePlugin::readJson(const QString &path)
{
    parseJsonFile(path, m_map);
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
        if (!m_embedded)
            setFixedSize(680, 380 + TITLEBAR_HEIGHT);
        return;
    }
    ui->viewContainer->show();
    m_view->refresh();
    if (!m_embedded)
        setFixedSize(680, 640 + TITLEBAR_HEIGHT);
}

/**
 * @brief 在主线程应用后台扫描结果（忽略过期任务）
 * @param seq 任务序号
 * @param map 扫描结果
 */
void wallpaperEnginePlugin::applyScanResult(quint64 seq, const QMap<QString, wallpaperEengineData> &map)
{
    if (seq != m_scanSeq) {
        return;
    }
    m_map = map;
    showView();
}

/**
 * @brief 刷新界面显示
 * @param path 路径
 */
void wallpaperEnginePlugin::refresh(const QString &path)
{
    // 回收已经结束的旧扫描线程
    for (int i = m_scanThreads.size() - 1; i >= 0; --i) {
        QThread *thread = m_scanThreads.at(i);
        if (!thread) {
            m_scanThreads.removeAt(i);
            continue;
        }
        if (thread->isFinished()) {
            thread->wait();
            delete thread;
            m_scanThreads.removeAt(i);
        }
    }

    const quint64 seq = ++m_scanSeq;
    auto result = std::make_shared<ScanResult>();
    // 后台线程只写局部结果，完成后通过队列连接回到主线程一次性更新界面成员
    QThread *th = QThread::create([this, path, seq, result]() {
        QSet<QString> visited;
        scanDirectory(path, 0, visited, *result);
        for (const QString &jsonPath : result->jsonFiles) {
            parseJsonFile(jsonPath, result->map);
        }
        QMetaObject::invokeMethod(this, [this, seq, result]() {
            applyScanResult(seq, result->map);
        }, Qt::QueuedConnection);
    });
    m_scanThreads.append(th);
    th->start();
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
    // 使所有进行中的扫描结果失效，并等待后台线程结束后再销毁界面
    ++m_scanSeq;
    for (QThread *th : m_scanThreads) {
        if (th) {
            th->wait();
            delete th;
        }
    }
    m_scanThreads.clear();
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
