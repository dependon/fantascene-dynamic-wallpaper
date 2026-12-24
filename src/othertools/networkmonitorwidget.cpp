#include "networkmonitorwidget.h"
#include <QVBoxLayout>
#include <QLabel>
#include "application.h"
#include "inimanager.h"
#include <QScreen>

NetworkMonitorWidget::NetworkMonitorWidget(QWidget *parent) : QWidget(parent)
{
    // setWindowFlags(Qt::WindowStaysOnTopHint | Qt::FramelessWindowHint | Qt::Tool);
    // setAttribute(Qt::WA_TranslucentBackground);

    monitor = SystemMonitor::getInstance();

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(3);

    uploadLabel = new QLabel("↑ 0.0 KB/s", this);
    uploadLabel->setObjectName(QStringLiteral("netUploadLabel"));
    downloadLabel = new QLabel("↓ 0.0 KB/s", this);
    downloadLabel->setObjectName(QStringLiteral("netDownloadLabel"));
    // 全局 QSS 的 * / QWidget / QLabel 规则会覆盖 QPalette 颜色，
    // 用带 objectName 的内联样式保证颜色与透明度生效

    layout->addWidget(uploadLabel);
    layout->addWidget(downloadLabel);

    setMove(0,0);
    connect(monitor, &SystemMonitor::uploadSpeedChanged, this, &NetworkMonitorWidget::updateUploadSpeed);
    connect(monitor, &SystemMonitor::downloadSpeedChanged, this, &NetworkMonitorWidget::updateDownloadSpeed);

    // read ini
    connect(dApp,&Application::setNetworkUpFontColor,this,&NetworkMonitorWidget::setFontUpColor);
    connect(dApp,&Application::setNetworkDownFontColor,this,&NetworkMonitorWidget::setFontDownColor);
    connect(dApp,&Application::setNetworkMove,this,&NetworkMonitorWidget::setMove);
    connect(dApp,&Application::setNetworkSize,this,&NetworkMonitorWidget::setSize);

    int FontX= IniManager::instance()->value("NetworkDisplay/X",0).toInt();
    int FontY = IniManager::instance()->value("NetworkDisplay/Y",0).toInt();
    int width= IniManager::instance()->value("NetworkDisplay/Width",400).toInt();
    int height = IniManager::instance()->value("NetworkDisplay/Height",260).toInt();


    QColor color = QColor(170,255,255);
    QVariant variantColor = IniManager::instance()->value("NetworkDisplay/Color_Up",color);
    if (variantColor.canConvert<QColor>()) {
        color = variantColor.value<QColor>();
    } else {
        color = QColor(170,255,255);
    }
    this->setFontUpColor(color);

    color = QColor(170,255,255);
    variantColor = IniManager::instance()->value("NetworkDisplay/Color_Down",color);
    if (variantColor.canConvert<QColor>()) {
        color = variantColor.value<QColor>();
    } else {
        color = QColor(170,255,255);
    }

    this->setFontDownColor(color);
    this->setMove(FontX,FontY);
    this->setSize(width,height);

    setAttribute(Qt::WA_TransparentForMouseEvents);
}

/**
 * @brief 移动监控组件位置
 * @param x X 坐标
 * @param y Y 坐标
 */
void NetworkMonitorWidget::setMove(int x, int y)
{
    if( x <= 0 && y <= 0 )
    {
        if(qApp->screens().size()>0)
        {
            int x = qApp->screens().at(0)->geometry().width()-this->width()-200;
            int y = qApp->screens().at(0)->geometry().height()-this->height()-250;;
            this->move(x,y);

        }
    }
    else
    {
        this->move(x, y);
    }
}

/**
 * @brief 以内联样式表应用上下行颜色（含透明度），优先级高于全局 QSS
 */
void NetworkMonitorWidget::applyLabelStyle()
{
    if (uploadLabel) {
        uploadLabel->setStyleSheet(QStringLiteral(
            "QLabel#netUploadLabel { background: transparent; color: rgba(%1,%2,%3,%4); }")
            .arg(m_upColor.red()).arg(m_upColor.green()).arg(m_upColor.blue()).arg(m_upColor.alpha()));
    }
    if (downloadLabel) {
        downloadLabel->setStyleSheet(QStringLiteral(
            "QLabel#netDownloadLabel { background: transparent; color: rgba(%1,%2,%3,%4); }")
            .arg(m_downColor.red()).arg(m_downColor.green()).arg(m_downColor.blue()).arg(m_downColor.alpha()));
    }
}

/**
 * @brief 设置上行速度字体颜色
 * @param color 颜色
 */
void NetworkMonitorWidget::setFontUpColor(const QColor &color)
{
    m_upColor = color;
    if(uploadLabel)
    {
        QPalette palette = uploadLabel->palette();
        palette.setColor(QPalette::WindowText, color);
        uploadLabel->setPalette(palette);
    }
    applyLabelStyle();
}

/**
 * @brief 设置下行速度字体颜色
 * @param color 颜色
 */
void NetworkMonitorWidget::setFontDownColor(const QColor &color)
{
    m_downColor = color;
    if(downloadLabel)
    {
        QPalette palette = downloadLabel->palette();
        palette.setColor(QPalette::WindowText, color);
        downloadLabel->setPalette(palette);
    }
    applyLabelStyle();
}

/**
 * @brief 设置组件尺寸
 * @param width 宽度
 * @param height 高度
 */
void NetworkMonitorWidget::setSize(int width, int height)
{
    if(width>0 && height > 0)
    {
        resize(width,height);
    }
    else
    {
        resize(100,60);
    }
}

/**
 * @brief 刷新上行速度显示
 * @param speed 速度值
 */
void NetworkMonitorWidget::updateUploadSpeed(const QVector<double>& speed)
{
    double current = speed.isEmpty() ? 0 : speed.last();
    QString unit = current >= 1024 ? "MB/s" : "KB/s";
    double value = current >= 1024 ? current/1024 : current;
    uploadLabel->setText(QString("↑ %1 %2").arg(value, 0, 'f', 1).arg(unit));
}

/**
 * @brief 刷新下行速度显示
 * @param speed 速度值
 */
void NetworkMonitorWidget::updateDownloadSpeed(const QVector<double>& speed)
{
    double current = speed.isEmpty() ? 0 : speed.last();
    QString unit = current >= 1024 ? "MB/s" : "KB/s";
    double value = current >= 1024 ? current/1024 : current;
    downloadLabel->setText(QString("↓ %1 %2").arg(value, 0, 'f', 1).arg(unit));
}
