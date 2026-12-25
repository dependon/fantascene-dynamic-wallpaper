#include "mediapluginwidget.h"
#include "ui_mediapluginwidget.h"
#include "ini/inimanager.h"
#include <QDebug>
#include <QTimer>

MediaPluginWidget::MediaPluginWidget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::MediaPluginWidget)
{
    ui->setupUi(this);
    qRegisterMetaType<VideoWidgetType>("VideoWidgetType");
    m_renderEffects = RenderEffectsStore::loadEffects();
    m_fillMode = RenderEffectsStore::loadFillMode();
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
        connect(m_mpv, &MpvWidget::decodeFailed, this, &MediaPluginWidget::decodeFailed);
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
    if (m_currentType == Type_Mpv) {
        applyVideoFilters();
        applyFillMode();
    }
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

/**
 * @brief 设置/取消视频帧率上限（mpv 视频滤镜 vf=fps=N）；返回是否被解码链路接受
 */
bool MediaPluginWidget::setFpsLimit(int fps)
{
    m_fpsLimit = qMax(0, fps);
    if (m_currentType == Type_Mpv && m_mpv)
        return applyVideoFilters();
    return false;
}

/**
 * @brief 设置画面效果（与阶段二图片路径同一套 RenderEffects 语义）
 */
void MediaPluginWidget::setRenderEffects(const RenderEffects &effects)
{
    const RenderEffects normalized = normalizeRenderEffects(effects);
    if (normalized == m_renderEffects)
        return;
    m_renderEffects = normalized;
    if (m_currentType == Type_Mpv && m_mpv)
        applyVideoFilters();
}

/**
 * @brief 设置填充模式（mpv: keepaspect / panscan；平铺对视频回退为适应）
 */
void MediaPluginWidget::setFillMode(FillMode mode)
{
    if (m_fillMode == mode)
        return;
    m_fillMode = mode;
    if (m_currentType == Type_Mpv && m_mpv)
        applyFillMode();
}

/**
 * @brief 重建 mpv 的 vf 滤镜链：效果 + 帧率限制；被拒绝时退回仅帧率限制并只提示一次
 */
bool MediaPluginWidget::applyVideoFilters()
{
    if (m_currentType != Type_Mpv || !m_mpv)
        return false;
    const QString vf = mpvVideoFilterString(m_renderEffects, m_fpsLimit);
    if (m_mpv->setPropertyString(QStringLiteral("vf"), vf))
        return true;

    const QString fpsOnly = mpvVideoFilterString(RenderEffects(), m_fpsLimit);
    if (fpsOnly != vf && m_mpv->setPropertyString(QStringLiteral("vf"), fpsOnly)) {
        if (!m_filterWarned) {
            m_filterWarned = true;
            qWarning().noquote() << "mpv rejected effect filters, fallback to fps-only:" << vf;
        }
        return true;
    }
    if (!vf.isEmpty() && !m_filterWarned) {
        m_filterWarned = true;
        qWarning().noquote() << "mpv rejected video filter chain:" << vf;
    }
    return false;
}

void MediaPluginWidget::applyFillMode()
{
    if (m_currentType != Type_Mpv || !m_mpv)
        return;
    bool keepAspect = true;
    double panscan = 0.0;
    switch (m_fillMode) {
    case FillMode::Fit:
        keepAspect = true;
        panscan = 0.0;
        break;
    case FillMode::Cover:
        keepAspect = true;
        panscan = 1.0;
        break;
    case FillMode::Stretch:
        keepAspect = false;
        panscan = 0.0;
        break;
    case FillMode::Tile:
        // 视频不支持平铺，按「适应」显示
        keepAspect = true;
        panscan = 0.0;
        break;
    }
    m_mpv->setProperty(QStringLiteral("keepaspect"), keepAspect);
    m_mpv->setProperty(QStringLiteral("panscan"), panscan);
}

/**
 * @brief 当前播放位置（秒）；不可用返回 -1
 */
double MediaPluginWidget::positionSeconds() const
{
    if (m_currentType == Type_Mpv && m_mpv) {
        bool ok = false;
        const double pos = m_mpv->doubleProperty(QStringLiteral("time-pos"), &ok);
        return ok ? pos : -1.0;
    }
    return -1.0;
}

/**
 * @brief 重新加载当前文件；disableHardwareDecoding=true 时禁用硬解
 */
bool MediaPluginWidget::reload(bool disableHardwareDecoding)
{
    if (m_currentType != Type_Mpv || !m_mpv || m_currentVideo.isEmpty())
        return false;
    if (disableHardwareDecoding)
        m_mpv->setPropertyString(QStringLiteral("hwdec"), QStringLiteral("no"));
    return m_mpv->commandChecked(QStringList() << QStringLiteral("loadfile")
                                                << m_currentVideo
                                                << QStringLiteral("replace"));
}

/**
 * @brief 跳转到指定秒数
 */
bool MediaPluginWidget::seek(double seconds)
{
    if (m_currentType != Type_Mpv || !m_mpv)
        return false;
    return m_mpv->commandChecked(QStringList() << QStringLiteral("seek")
                                                << QString::number(seconds, 'f', 3)
                                                << QStringLiteral("absolute"));
}
