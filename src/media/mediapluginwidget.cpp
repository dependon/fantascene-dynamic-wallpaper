#include "mediapluginwidget.h"
#include "ui_mediapluginwidget.h"
#include "ini/inimanager.h"
#include <QTimer>

MediaPluginWidget::MediaPluginWidget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::MediaPluginWidget)
{
    ui->setupUi(this);
    qRegisterMetaType<VideoWidgetType>("VideoWidgetType");
    VideoWidgetType type = VideoWidgetType(IniManager::instance()->value("Media/CurrentPlugin",0).toInt());
    setType(type);
    connect(dApp,&Application::sigSetMeidaType,this,&MediaPluginWidget::setType);
}

MediaPluginWidget::~MediaPluginWidget()
{
    delete ui;
}

/**
 * @brief 设置播放器后端类型
 * @param type 类型
 */
void MediaPluginWidget::setType(VideoWidgetType type)
{
    // 已处于目标后端且控件有效时不做重建，避免打断正在播放的壁纸
    if (type == m_currentType) {
        if ((type == Type_Mpv && m_mpv) || (type == Type_QMedia && m_qmedia)) {
            return;
        }
    }
    if (type == Type_Mpv)
    {
        if(m_mpv)
        {
            delete m_mpv;
            m_mpv = nullptr;
        }
        if(m_qmedia)
        {
            delete m_qmedia;
            m_qmedia = nullptr;
        }
        m_mpv = new MpvWidget(this);
        ui->layout->addWidget(m_mpv);
    }
    else if (type == Type_QMedia)
    {
        if(m_mpv)
        {
            delete m_mpv;
            m_mpv = nullptr;
        }
        if(m_qmedia)
        {
            delete m_qmedia;
            m_qmedia = nullptr;
        }
        m_qmedia = new QMediaWid(this);
        ui->layout->addWidget(m_qmedia);
    }
    m_currentType = type;
    if(!m_currentVideo.isEmpty())
    {
        // 新建的 MpvWidget 是 QOpenGLWidget，initializeGL 尚未创建 mpv 渲染上下文，
        // 此时立即 loadfile 会触发 "No render context set" 导致黑屏；延迟到事件循环
        // 完成首次 GL 初始化后再加载。
        const QString pendingVideo = m_currentVideo;
        QTimer::singleShot(0, this, [this, pendingVideo]() {
            setFile(pendingVideo);
        });
    }
}

/**
 * @brief 设置并播放指定壁纸文件（DBus 接口）
 * @param path 路径
 */
void MediaPluginWidget::setFile(const QString &path)
{
    m_currentVideo = path;
    if (m_currentType == Type_Mpv)
    {
        if(m_mpv)
            m_mpv->command(QStringList() << "loadfile" << path);
    }
    else if (m_currentType == Type_QMedia)
    {
        if(m_qmedia)
        {
            m_qmedia->setFile(path);
            m_qmedia->play();
        }
    }
}

/**
 * @brief 开始播放当前壁纸
 */
void MediaPluginWidget::play()
{
    if (m_currentType == Type_Mpv)
    {
        if(m_mpv)
            m_mpv->setProperty("pause", false);
    }
    else if (m_currentType == Type_QMedia)
    {
        if(m_qmedia)
            m_qmedia->play();
    }
}

/**
 * @brief 停止线程或网络请求
 */
void MediaPluginWidget::stop()
{
    if (m_currentType == Type_Mpv)
    {
        if(m_mpv)
            m_mpv->setProperty("stop", true);
    }
    else if (m_currentType == Type_QMedia)
    {
        if(m_qmedia)
            m_qmedia->stop();
    }
}

/**
 * @brief 暂停播放
 */
void MediaPluginWidget::pause()
{
    if (m_currentType == Type_Mpv)
    {
        if(m_mpv)
            m_mpv->setProperty("pause", true);
    }
    else if (m_currentType == Type_QMedia)
    {
        if(m_qmedia)
            m_qmedia->pause();
    }
}

/**
 * @brief 设置播放器音量
 * @param value 值
 */
void MediaPluginWidget::setVolume(int value)
{
    if (m_currentType == Type_Mpv)
    {
        if(m_mpv)
        {
            m_mpv->setProperty("volume", value);
        }
    }
    else if (m_currentType == Type_QMedia)
    {
        if(m_qmedia)
        {
            m_qmedia->setVolume(value);
        }

    }
}

/**
 * @brief 设置视频宽高比
 * @param value 值
 */
void MediaPluginWidget::setAspect(double value)
{
    if(m_mpv)
    {
        m_mpv->setProperty("video-aspect", value);
        m_mpv->setProperty("video-aspect-override", value);
    }

}

/**
 * @brief 设置播放器属性
 * @param name 名称
 * @param value 值
 */
void MediaPluginWidget::setProperty(const QString &name, const QVariant &value)
{
    if(m_mpv)
    {
        m_mpv->setProperty(name, value);
    }
}

/**
 * @brief 获取播放器属性
 * @param name 名称
 * @return 处理结果
 */
QVariant MediaPluginWidget::getProperty(const QString &name) const
{
    QVariant reValue;
    if(m_mpv)
    {
        reValue = m_mpv->getProperty(name);
    }
    return reValue;
}
