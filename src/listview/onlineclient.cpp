#include "onlineclient.h"
#include "ui_onlineclient.h"
#include "view.h"
#ifdef FANTASCENE_USE_HTTP
#include "httpclient.h"
static constexpr quint16 kNetPort = 26669; // HTTP 服务端口
#else
#include "tcpclient.h"
static constexpr quint16 kNetPort = 26667; // TCP 服务端口
#endif
#include <QProcess>
#include <QStandardPaths>
#include <QFuture>
#include <QtConcurrent>
#include <QMessageBox>
#include <QMutexLocker>
#include "application.h"
#include "utils/customtitlebar.h"
#include "utils/inpageui.h"
#include "downloadmanager.h"
#ifdef FANTASCENE_USE_HTTP
#include "uploaddialog.h"
#include <QPushButton>
#include <QIcon>
#include <QFontMetrics>
#include <QStyle>
#include <QRegularExpression>
#endif

#define DelayCount 500


const QString downlog = QDir::homePath() +
        "/.config/fantascene-dynamic-wallpaper/downlog.txt";

/**
 * @brief 若目标文件已存在则先删除再替换
 * @param input 输入
 * @return 字符串结果，失败时返回空字符串
 */
QString replaceIfExists(const QString &input)
{
    QString result = input;
    QLocale locale = QLocale::system();
    QString language = locale.name();
    if (language == "zh_CN" ) {
        if (result.contains("http://download.fantacy.online/")) {
            result.replace("http://download.fantacy.online/", "http://server.fantacy.online:26668/");
        }
        else if (result.contains("https://download.fantacy.online/")) {
            result.replace("https://download.fantacy.online/", "http://server.fantacy.online:26668/");
        }
    }
    return result;
}

OnlineClient::OnlineClient(QWidget *parent, bool embedded) :
    QWidget(parent),
    ui(new Ui::OnlineClient),
    m_embedded(embedded)
{
    ui->setupUi(this);
    setWindowTitle(tr("星火仓库"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedSize(1090, 700);

    // ---- QSS v2：图标与变体 ----
    ui->label_brandIcon->setPixmap(QIcon(":/icons/spark.svg").pixmap(32, 32));
    ui->btn_hubSettings->setProperty("variant", "nav");
    ui->btn_hubSettings->setIcon(QIcon(":/icons/sliders.svg"));
    ui->btn_hubSettings->setIconSize(QSize(16, 16));
    ui->btn_search->setIcon(QIcon(":/icons/search.svg"));
    ui->btn_search->setIconSize(QSize(15, 15));
    ui->edit_search->addAction(QIcon(":/icons/search.svg"), QLineEdit::LeadingPosition);
    ui->btn_Left->setProperty("variant", "nav");
    ui->btn_Left->setIcon(QIcon(":/icons/chevron-left.svg"));
    ui->btn_Left->setIconSize(QSize(15, 15));
    ui->btn_Right->setProperty("variant", "nav");
    ui->btn_Right->setIcon(QIcon(":/icons/chevron-right.svg"));
    ui->btn_Right->setIconSize(QSize(15, 15));
    ui->btn_to->setProperty("variant", "ghost");
    ui->btn_download->setProperty("variant", "primary");
    ui->btn_download->setIcon(QIcon(":/icons/download-white.svg"));
    ui->btn_download->setIconSize(QSize(15, 15));
    ui->btn_Recommend->setIcon(QIcon(":/icons/pulse.svg"));
    ui->btn_try->setIcon(QIcon(":/icons/refresh.svg"));
    ui->btn_Recommend->setIconSize(QSize(15, 15));
    ui->btn_try->setIconSize(QSize(15, 15));

    // 设置弹层：收纳 推荐 / 尝试连接 / 下载工具
    if (m_embedded) {
        // 嵌入右侧显示区：设置面板改为页内浮层，不再使用 Qt::Popup 独立弹窗
        if (QVBoxLayout *rootLayout = qobject_cast<QVBoxLayout *>(layout())) {
            rootLayout->removeWidget(ui->hubSettings);
        }
        ui->hubSettings->setWindowFlags(Qt::Widget);
        ui->hubSettings->setAttribute(Qt::WA_StyledBackground, true);
        ui->hubSettings->setFixedWidth(260);
        ui->hubSettings->hide();
        connect(ui->btn_hubSettings, &QPushButton::clicked, this, [this]() {
            if (InPageUi::currentPanel() == ui->hubSettings) {
                InPageUi::hidePanel();
                return;
            }
            ui->hubSettings->adjustSize();
            if (!InPageUi::showPanel(ui->hubSettings, true, false)) {
                ui->hubSettings->show();
            }
        });
    } else {
        ui->hubSettings->setWindowFlags(Qt::Popup);
        ui->hubSettings->setAttribute(Qt::WA_StyledBackground, true);
        ui->hubSettings->setFixedWidth(260);
        ui->hubSettings->hide();
        connect(ui->btn_hubSettings, &QPushButton::clicked, this, [this]() {
            ui->hubSettings->adjustSize();
            const QPoint p = ui->btn_hubSettings->mapToGlobal(QPoint(0, ui->btn_hubSettings->height() + 6));
            ui->hubSettings->move(p.x() + ui->btn_hubSettings->width() - ui->hubSettings->width(), p.y());
            ui->hubSettings->show();
        });
    }

    m_viewDowload = new view(this);
    m_viewDowload->m_delegate->setCardSize(136, 162);
    ui->verticalLayout->addWidget(m_viewDowload);

    m_client = new NetClient("server.fantacy.online", kNetPort);

    connect(this,&OnlineClient::sigStart,m_client,&NetClient::slotStart,Qt::QueuedConnection);
    connect(this,&OnlineClient::sigSendData,m_client,&NetClient::sendData,Qt::QueuedConnection);

    connect(m_client,&NetClient::connected,this,&OnlineClient::slotConnected,Qt::QueuedConnection);
    connect(m_client,&NetClient::disconnected,this,&OnlineClient::slotDisconnected,Qt::QueuedConnection);

    Q_EMIT sigStart();

#ifdef Q_OS_WIN
     saveDir = QApplication::applicationDirPath();
#else
     saveDir = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
#endif

    QString path = saveDir+"/fantascene";

    if (!QDir(path).exists()) {
        // 路径不存在，尝试创建路径
        QDir dir;
        if (dir.mkpath(path)) {
            qDebug() << "Path created:" << path;
        }
    }
    connect(m_client,&NetClient::sigShowData,this,&OnlineClient::slotShowData);
    connect(m_client,&NetClient::sigSearchTotalCount,this,&OnlineClient::slotSearchTotalCount);

    connect(m_viewDowload,&view::sigClickedChange,this,&OnlineClient::slotClickedChange);
    connect(m_viewDowload,&view::sigDoubleClicked,this,&OnlineClient::slotDoubleClickedChange);

    ui->label_tip1->setWordWrap(true);
    ui->label_tip2->setWordWrap(true);
    ui->label_Description->setWordWrap(true);
    ui->label_Name->setWordWrap(false);

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &OnlineClient::readProgressFile);
    m_timer->start(1000);

    m_timerFunction = new QTimer(this);
    connect(m_timerFunction, &QTimer::timeout, this, &OnlineClient::delayedPageFunction);
    m_timerFunction->setSingleShot(true);
    m_timerFunction->setInterval(DelayCount);

    connect(dApp,&Application::sigSetDownloadIng,ui->btn_download,&QPushButton::setEnabled);
    connect(dApp,&Application::sigDownloadError,this,[=]{
        InPageUi::error(tr("Error"), tr("Downlaod Error!"));
    });

     m_downloadManger = new DownloadManager();
     connect(m_downloadManger,&DownloadManager::downloadStarted,this,&OnlineClient::downloadStarted);
     connect(m_downloadManger,&DownloadManager::downloadFinished,this,&OnlineClient::downloadFinished);
     connect(m_downloadManger,&DownloadManager::downloadError,this,&OnlineClient::downloadError);

     ui->label_wTip->setWordWrap(true);

#ifdef FANTASCENE_USE_HTTP
     // 上传入口：仅 HTTP 模式可用（Go 服务端提供 /api/upload）
     QPushButton *btnUpload = new QPushButton(tr("上传壁纸"), this);
     btnUpload->setObjectName("btnUpload");
     btnUpload->setProperty("variant", "primary");
     btnUpload->setIcon(QIcon(":/icons/upload-white.svg"));
     btnUpload->setIconSize(QSize(15, 15));
     btnUpload->setMinimumHeight(36);
     btnUpload->setToolTip(tr("上传视频到审核队列"));
     if (ui->horizontalLayout) {
         const int idx = ui->horizontalLayout->indexOf(ui->btn_hubSettings);
         if (idx >= 0) {
             ui->horizontalLayout->insertWidget(idx, btnUpload);
         } else {
             ui->horizontalLayout->addWidget(btnUpload);
         }
     }
     connect(btnUpload, &QPushButton::clicked, this, [this]() {
         // 走 Cloudflare 代理的 HTTPS 域名（443），不再用明文 26669 端口。
         if (InPageUi::isAttached()) {
             // 嵌入右侧显示区：上传表单以页内浮层面板显示
             InPageUi::showPanel(new UploadDialog("download1.fantacy.online", 443, nullptr, true), true, true);
             return;
         }
         UploadDialog dlg("download1.fantacy.online", 443, this);
         dlg.exec();
     });
#endif
    if (!m_embedded) {
        FramelessWindowHelper::install(this, windowTitle());
    }
}

OnlineClient::~OnlineClient()
{
    delete ui;
}

/**
 * @brief 使用 curl 下载文件到本地
 * @param oldurl 原始 URL
 * @param outputFilePath 输出文件路径
 * @param extraPath 附加路径
 * @return 操作成功返回 true，否则返回 false
 */
bool OnlineClient::downloadFileWithCurl(const QString &oldurl, const QString &outputFilePath, const QString &extraPath)
{
    QString url = replaceIfExists(oldurl);
    qDebug()<< url;
    // 构建curl命令
#ifdef Q_OS_WIN
    QString strWget = QApplication::applicationDirPath()+"/wget.exe ";
#else
    QString strWget = "wget ";
#endif
    QString command = strWget + " -o "+downlog +" -O " + outputFilePath + " " + url;



    if(outputFilePath.contains(".html"))
    {
        QString path = saveDir+"/fantascene/"+extraPath;

        // 构建wget命令
        if (url.endsWith('/') || url.endsWith("mp4") || url.endsWith("webm") || url.endsWith("mkv")) {
            command = strWget + " -o "+downlog +" -r -np -nH --cut-dirs=3 -P " + path + " " + url;
        } else {
            command = strWget + " -o "+downlog +" -r -np -nH --cut-dirs=3 -P " + path + " " + url+"/";
        }
    }

    if (url.endsWith(".mp4", Qt::CaseInsensitive) || url.endsWith(".mkv", Qt::CaseInsensitive) || url.endsWith(".webm", Qt::CaseInsensitive)) {
        int slashIndex = url.lastIndexOf('/');
        if (slashIndex!= -1) {
            QString part1 = url.left(slashIndex);
            QString part2 = url.mid(slashIndex + 1);
            QString encodedFilename = QUrl::toPercentEncoding(part2);
            command = strWget + " -o "+downlog +" -O " + outputFilePath + " " + part1+"/"+encodedFilename;
            if(ui->com_tool->currentText() == "aria2")
            {
                command = "aria2c -d "+outputFilePath+" "+part1+"/"+encodedFilename + " >> " +downlog;
            }
        } else {
            qDebug() << "未找到'/'";
        }
    } else {
        qDebug() << "字符串后缀不是.mp4 mkv webm";
    }
#if 0
    // 创建QProcess对象
    QProcess process;

    // 启动进程并执行命令
    process.start(command);
    if (!process.waitForStarted()) {
        qDebug() << "Failed to start process: " + process.errorString();
        return false;
    }
    // 等待命令执行完成
    process.waitForFinished(900000);//15min


    // 检查命令执行结果
    if (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0) {
        qDebug() << "Download finished successfully.";
        QFileInfo fileInfo(outputFilePath);
        QString suffix = fileInfo.suffix();
        if(suffix == "zip")
        {
            QProcess processUnzip;
            QString str ="unzip -o "+outputFilePath + " -d "+fileInfo.path()+"/";
            processUnzip.start(str);
            if (!processUnzip.waitForStarted()) {
                return false;
            }

            if (!processUnzip.waitForFinished(-1)) {
                return false;
            }
        }
    } else {
        qDebug() << "Download failed with exit code: " + QString::number(process.exitCode());
        return false;
    }
#else
    DownloadInfo info;
    info.url = url;
    info.outputFilePath = outputFilePath;
    info.extraPath = extraPath;
    info.dowloadCode = command;
    m_downloadManger->addDownload(info);
#endif
    return true;
}

/**
 * @brief 把字节数格式化为易读的体积字符串
 * @param fileNameSize 文件名长度（字节）
 * @return 字符串结果，失败时返回空字符串
 */
QString OnlineClient::fileSizeToMString(const qint64  &fileNameSize)
{
    qint64 size = fileNameSize;
    double sizeInM = static_cast<double>(size) / (1024 * 1024);
    return QString::number(sizeInM, 'f', 2) + " M";
}

/**
 * @brief 去掉文件名中的 .zip 后缀
 * @param str 字符串
 * @return 字符串结果，失败时返回空字符串
 */
QString OnlineClient::removeZipSuffix(const QString &str) {
    if (str.endsWith(".zip")) {
        return str.left(str.length() - 4);
    }
    return str;
}

/**
 * @brief 处理 Qt 事件（主要是语言/主题变更事件）
 * @param event 事件
 */
void OnlineClient::changeEvent(QEvent *event)
{
//    if (event->type() == QEvent::LanguageChange) {
//        ui->retranslateUi(this);
//    }
    QWidget::changeEvent(event);
}

/**
 * @brief 响应界面元素「btn download」点击的槽函数
 */
void OnlineClient::on_btn_download_clicked()
{
    slotDoubleClickedChange(m_currentMd5);
}

/**
 * @brief 槽函数：ClickedChange  
 * @param md5 MD5 校验值
 */
void OnlineClient::slotClickedChange(const QString &md5)
{
    m_currentMd5 = md5;
    if(m_datas.keys().contains(md5))
    {

        VideoData data = m_datas.value(md5);
        const auto orDash = [](const QString &v) { return v.trimmed().isEmpty() ? QStringLiteral("—") : v; };

        ui->label_Name->setWordWrap(false);
        QString nameText = orDash(data.name);
        ui->label_Name->setText(ui->label_Name->fontMetrics().elidedText(nameText, Qt::ElideRight, 264));
        ui->label_Name->setToolTip(nameText);

        // 清理描述中的 BBCode 链接标记并截断为 3 行内显示
        QString desc = data.description;
        desc.replace(QRegularExpression(QStringLiteral("\\[url=[^\\]]*\\](.*?)\\[/url\\]")), QStringLiteral("\\1"));
        desc.remove(QRegularExpression(QStringLiteral("\\[[^\\]]*\\]")));
        desc = desc.simplified();
        const int maxDescChars = 72;
        if (desc.size() > maxDescChars) {
            desc = desc.left(maxDescChars).trimmed() + QStringLiteral("…");
        }
        ui->label_Description->setText(desc.isEmpty() ? orDash(QString()) : desc);
        ui->label_Description->setToolTip(data.description);
        ui->label_Category->setText(orDash(data.category));
        ui->label_Author->setText(orDash(data.author));
        ui->label_Count->setText(QString::number(data.downloadCount));
        const QString fileName = orDash(data.fileName);
        ui->label_FileName->setText(ui->label_FileName->fontMetrics().elidedText(fileName, Qt::ElideMiddle, 160));
        ui->label_FileName->setToolTip(fileName);
        ui->label_FileSize->setText(fileSizeToMString(data.filesize));
        ui->label_Width->setText(data.width > 0 ? QString::number(data.width) : QStringLiteral("—"));
        ui->label_Height->setText(data.height > 0 ? QString::number(data.height) : QStringLiteral("—"));

        QImage a = QImage::fromData(data.picture);
        if (a.isNull()) {
            ui->label_picPreview->setPixmap(QPixmap());
        } else {
            ui->label_picPreview->setPixmap(QPixmap::fromImage(a));
        }
    }
}

/**
 * @brief 槽函数：DoubleClickedChange  
 * @param md5 MD5 校验值
 */
void OnlineClient::slotDoubleClickedChange(const QString &md5)
{
    slotClickedChange(md5);
    QString name = m_datas.value(m_currentMd5).fileName;
#if QT_VERSION_MAJOR == 5
    QString newName = name.replace(QRegExp("\\s+"), "");
#else
    QString newName = name.replace(QRegularExpression("\\s+"), "");
#endif


    QString saveFile = saveDir+"/fantascene/"+newName;
    QString saveHtml = saveDir+"/fantascene/"+m_currentMd5+"/"+newName;
    QFuture<void> future = QtConcurrent::run([=]()
    {
        QMutexLocker locker(&m_downloadMutex);
        ui->label_DTip->setText(tr("Download Ing....."));
        bool isExists = QFileInfo(saveFile).exists();
        bool isExistsHtml = QFileInfo(saveHtml).exists();
        if(isExists )
        {
            if(QFileInfo(saveFile).size() <10)
            {
                QFile(saveFile).remove();
                isExists = false;
            }
        }

        if(isExistsHtml )
        {
            if(QFileInfo(saveHtml).size() <10)
            {
                QFile(saveHtml).remove();
                isExistsHtml = false;
            }
        }


        if(!isExists && !isExistsHtml)
        {
            ui->label_DownloadCount->setText(QString::number(ui->label_DownloadCount->text().toInt()+1));
            //Q_EMIT dApp->sigSetDownloadIng(false);
            QString strExtra;
            strExtra = m_currentMd5;
            bool bDown = downloadFileWithCurl(m_datas.value(m_currentMd5).downloadPath,
                                              saveFile,strExtra);
#if 0
            if(bDown && QFileInfo(saveFile).exists())
            {
                QString newPath = removeZipSuffix(saveFile);
                QString newPathMp4 = newPath+".mp4";
                QString newPathHtml= newPath+"/"+QFileInfo(saveFile).baseName()+".html";
                if(QFileInfo(newPathMp4).exists())
                {
                    dApp->setWallPaper(newPathMp4);
                }
                else if(QFileInfo(newPathHtml).exists())
                {
                    dApp->setWallPaper(newPathHtml);
                }
                else
                {
                    dApp->setWallPaper(newPath);
                }
                //ui->label_Count->setText(QString::number(ui->label_Count->text().toInt()+1));
                Q_EMIT sigSendData(QByteArrayLiteral("VIDEO_COUNT_ADD|") + m_currentMd5.toLatin1());
            }
            else if(QFileInfo(saveDir+"/fantascene/"+m_currentMd5+"/"+ newName).exists())
            {
                dApp->setWallPaper(saveDir+"/fantascene/"+m_currentMd5+"/"+ newName);

                //ui->label_Count->setText(QString::number(ui->label_Count->text().toInt()+1));
                Q_EMIT sigSendData(QByteArrayLiteral("VIDEO_COUNT_ADD|") + m_currentMd5.toLatin1());
            }
            else
            {
                Q_EMIT dApp->sigDownloadError();
            }
            Q_EMIT dApp->sigSetDownloadIng(true);
#endif
        }
        else if(isExistsHtml)
        {
            dApp->setWallPaper(saveHtml);
        }
        else
        {
            dApp->setWallPaper(saveFile);
        }
        ui->label_DTip->setText("");
    });

}


/**
 * @brief 响应界面元素「btn search」点击的槽函数
 */
void OnlineClient::on_btn_search_clicked()
{
    m_isRecommd = false;
    m_currentPage = 1;
    QByteArray str = QByteArrayLiteral("GET_VIDEO_LIST|") + ui->edit_search->text().toUtf8() + QByteArrayLiteral("|1");
    m_searchString = ui->edit_search->text();
    Q_EMIT sigSendData(str);
}

/**
 * @brief 槽函数：ShowData  
 * @param datas 数据列表
 */
void OnlineClient::slotShowData(const QList<VideoData> &datas)
{
    m_datas.clear();
    for (VideoData data : datas)
    {
        m_datas.insert(data.md5,data);
    }
    m_viewDowload->setOnlienData(datas);
    m_viewDowload->refresh();
}


/**
 * @brief 响应界面元素「btn Recommend」点击的槽函数
 */
void OnlineClient::on_btn_Recommend_clicked()
{
    // 回到推荐列表：后续翻页也必须走推荐接口，而不是沿用上次搜索关键词
    m_isRecommd = true;
    m_searchString.clear();
    m_currentPage = 1;
    Q_EMIT sigSendData(QByteArrayLiteral("GET_VIDEO_RECOMMEND|1"));
}

/**
 * @brief 槽函数：SearchTotalCount  
 * @param count 数量
 */
void OnlineClient::slotSearchTotalCount(const int &count)
{
    int totalPage = qMax(1, (count + 19) / 20);
    ui->label_Total->setText(QString::number(totalPage));
    ui->label_CurrentCount->setText(QString::number(1));
    ui->edit_currentPage->setText(QString::number(1));
}


/**
 * @brief 响应界面元素「btn Right」点击的槽函数
 */
void OnlineClient::on_btn_Right_clicked()
{
    int current = ui->label_CurrentCount->text().toInt();
    int totalPage = ui->label_Total->text().toInt();
    current +=1;
    if(current <= 1 || current > totalPage)
    {
        return ;
    }
    m_currentPage = current;
    ui->label_CurrentCount->setText(QString::number(m_currentPage));
    ui->edit_currentPage->setText(QString::number(m_currentPage));
    m_timerFunction->start();
}


/**
 * @brief 响应界面元素「btn Left」点击的槽函数
 */
void OnlineClient::on_btn_Left_clicked()
{
    int current = ui->label_CurrentCount->text().toInt();
    current -=1;
    int totalPage = ui->label_Total->text().toInt();
    if(current < 1 || current > totalPage)
    {
        return ;
    }
    m_currentPage = current;
    ui->label_CurrentCount->setText(QString::number(m_currentPage));
    ui->edit_currentPage->setText(QString::number(m_currentPage));
    m_timerFunction->start();
}

/**
 * @brief 读取下载进度记录文件
 */
void OnlineClient::readProgressFile()
{
 //   QFile dfile(m_downlaodData.outputFilePath);
    bool isFile =false;
//    if(dfile.size() > 0)
//    {
//        m_downlaodData.extraPath;
//        if(m_datas.contains(m_downlaodData.extraPath))
//        {
//            VideoData data = m_datas.value(m_downlaodData.extraPath);
//            double dd  = 100 * (double)dfile.size() / (double)data.filesize;

//            QString str = tr("Name :")+ data.name + "\n";
//            str + QString("Downloading %1%").arg(QString::number(dd));
//            ui->label_downStatus ->setText(str);
//            isFile = true;
//            if(dfile.size() == data.filesize)
//            {
//                ui->label_downStatus ->setText("");
//            }
//        }

//    }
    if(!isFile)
    {
        QFile file(downlog);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            QStringList lines;
            while (!in.atEnd()) {
                lines.append(in.readLine());
            }
            file.close();

            if (lines.size() >= 2) {
                ui->label_downStatus ->setText(lines[lines.size() - 2].remove(".."));

                QFile fileTruncate(downlog);
                if (fileTruncate.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    fileTruncate.close();
                }
            } else {
                ui->label_downStatus ->setText("");
            }
        }
    }

}


/**
 * @brief 响应界面元素「btn to」点击的槽函数
 */
void OnlineClient::on_btn_to_clicked()
{
    int page = ui->edit_currentPage->text().toInt();
    int total = ui->label_Total->text().toInt();
    if(page <= total && page > 0)
    {
        m_currentPage = page;
        if(m_isRecommd)
        {
            QByteArray str = QByteArrayLiteral("GET_VIDEO_RECOMMEND|") + QString::number(page).toUtf8();
            Q_EMIT sigSendData(str);
        }
        else
        {
            QByteArray str = QByteArrayLiteral("GET_VIDEO_LIST|") + m_searchString.toUtf8() + QByteArrayLiteral("|") + QString::number(page).toUtf8();
            Q_EMIT sigSendData(str);
        }
        ui->label_CurrentCount->setText(QString::number(page));
    }

}

/**
 * @brief 槽函数：Connected  
 */
void OnlineClient::slotConnected()
{
    ui->lbl_status->setProperty("state", "online");
    ui->lbl_status->style()->unpolish(ui->lbl_status);
    ui->lbl_status->style()->polish(ui->lbl_status);
    ui->lbl_status->setText(QStringLiteral("● ") + tr("Online"));
    if(ui->label_CurrentCount->text().toInt() <= 1)
    {
        Q_EMIT sigSendData(QByteArrayLiteral("GET_VIDEO_RECOMMEND|1"));
    }
    //ui->btn_try->setEnabled(false);
}

/**
 * @brief 槽函数：Disconnected  
 */
void OnlineClient::slotDisconnected()
{
    ui->lbl_status->setProperty("state", "offline");
    ui->lbl_status->style()->unpolish(ui->lbl_status);
    ui->lbl_status->style()->polish(ui->lbl_status);
    ui->lbl_status->setText(QStringLiteral("● ") + tr("Not Online"));
    Q_EMIT sigStart();
    //ui->btn_try->setEnabled(true);
}

/**
 * @brief 响应界面元素「btn try」点击的槽函数
 */
void OnlineClient::on_btn_try_clicked()
{
    Q_EMIT sigStart();
}

/**
 * @brief 延迟执行翻页请求
 */
void OnlineClient::delayedPageFunction()
{
    if(m_isRecommd)
    {
        QByteArray str = QByteArrayLiteral("GET_VIDEO_RECOMMEND|") + QString::number(m_currentPage).toUtf8();
        Q_EMIT sigSendData(str);
    }
    else
    {
        QByteArray str = QByteArrayLiteral("GET_VIDEO_LIST|") + m_searchString.toUtf8() + QByteArrayLiteral("|") + QString::number(m_currentPage).toUtf8();
        Q_EMIT sigSendData(str);
    }
}

/**
 * @brief 下载开始时的处理
 * @param data 数据
 */
void OnlineClient::downloadStarted(const DownloadInfo &data)
{
    ui->label_DownloadCount->setText(QString::number(data.downloadIngTaskCount));
    m_downlaodData = data;
}

/**
 * @brief 下载完成时的处理
 * @param data 数据
 */
void OnlineClient::downloadFinished(const DownloadInfo &data)
{
    //Q_EMIT dApp->sigSetDownloadIng(false);
    QString strExtra;
    strExtra = data.extraPath;
    QString name = m_datas.value(strExtra).fileName;
    QString newName = name.replace(QRegularExpression("\\s+"), "");

    if(data.bDownloaded && QFileInfo(data.outputFilePath).exists())
    {
        QString newPath = removeZipSuffix(data.outputFilePath);
        QString newPathMp4 = newPath+".mp4";
        QString newPathHtml= newPath+"/"+QFileInfo(data.outputFilePath).baseName()+".html";
        if(QFileInfo(newPathMp4).exists())
        {
            dApp->setWallPaper(newPathMp4);
        }
        else if(QFileInfo(newPathHtml).exists())
        {
            dApp->setWallPaper(newPathHtml);
        }
        else
        {
            dApp->setWallPaper(newPath);
        }
        Q_EMIT sigSendData(QByteArrayLiteral("VIDEO_COUNT_ADD|") + strExtra.toLatin1());
    }
    else if(QFileInfo(saveDir+"/fantascene/"+m_currentMd5+"/"+ newName).exists())
    {
        dApp->setWallPaper(saveDir+"/fantascene/"+m_currentMd5+"/"+ newName);
        Q_EMIT sigSendData(QByteArrayLiteral("VIDEO_COUNT_ADD|") + m_currentMd5.toLatin1());
    }
    else
    {
        Q_EMIT dApp->sigDownloadError();
    }
    ui->label_DownloadCount->setText(QString::number(data.downloadIngTaskCount));
    //Q_EMIT dApp->sigSetDownloadIng(true);
}

/**
 * @brief 下载失败时的处理
 * @param data 数据
 * @param errorMessage 错误信息
 */
void OnlineClient::downloadError(const DownloadInfo &data, const QString &errorMessage)
{
    Q_EMIT dApp->sigDownloadError();
    ui->label_DownloadCount->setText(QString::number(data.downloadIngTaskCount));
}

/**
 * @brief 响应界面元素「com tool」当前索引变化的槽函数
 * @param arg1 参数一
 */
void OnlineClient::on_com_tool_currentIndexChanged(const QString &arg1)
{
    if(arg1 == "wget")
    {
        ui->label_wTip->setText(tr("If unable to download, please check if 'wget' is installed on the command line."));
    }
    else if(arg1 == "aria2")
    {
        ui->label_wTip->setText(tr("If unable to download, please check if 'aria2' is installed on the command line.But download html web wallpaper need 'wget' ."));
    }
    else
    {
        ui->label_wTip->setText(tr("If unable to download, please check if 'wget' is installed on the command line."));
    }
}

