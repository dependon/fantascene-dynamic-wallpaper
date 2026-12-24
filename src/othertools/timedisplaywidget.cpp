#include "timedisplaywidget.h"
#include "application.h"
#include "inimanager.h"
#include <QScreen>
TimeDisplayWidget::TimeDisplayWidget(QWidget *parent)
    : QWidget(parent)
{
    connect(dApp,&Application::setTimeFontFamily,this,&TimeDisplayWidget::setFontFamily);
    connect(dApp,&Application::setTimeFontPointSize,this,&TimeDisplayWidget::setFontPointSize);
    connect(dApp,&Application::setTimeFontColor,this,&TimeDisplayWidget::setFontColor);
    connect(dApp,&Application::setTimeMove,this,&TimeDisplayWidget::setTimeMove);
    connect(dApp,&Application::setTimeFormat,this,&TimeDisplayWidget::setTimeFormat);

    timeLabel = new QLabel(this);
    timeLabel->setObjectName(QStringLiteral("timeDisplayLabel"));
    timeLabel->setAlignment(Qt::AlignLeft);
    // 全局 QSS 的 * / QWidget / QLabel 规则会覆盖 setFont() 与 QPalette，
    // 这里用具体 objectName 的内联样式保证字体、字号、颜色均生效
    timeLabel->setStyleSheet(QStringLiteral(
        "QLabel#timeDisplayLabel { background: transparent; font-family: '%1'; font-size: %2pt; color: rgba(%3,%4,%5,%6); }")
        .arg(QStringLiteral("Moonstar"), QString::number(25))
        .arg(170).arg(255).arg(255).arg(255));

    // 创建定时器，每1秒触发一次更新时间操作
    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &TimeDisplayWidget::updateTime);
    timer->start(1000);

    // 简单的布局设置，将label添加到垂直布局中（可按需更改布局）
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(timeLabel);
    setLayout(layout);
    layout->setStretchFactor(timeLabel, 1);

    QSizePolicy policy = timeLabel->sizePolicy();
    policy.setHorizontalPolicy(QSizePolicy::Expanding);
    policy.setVerticalPolicy(QSizePolicy::Expanding);
    timeLabel ->setSizePolicy(policy);

    // 初始更新时间显示
    updateTime();

    QString FontName = IniManager::instance()->value("TimeDisplay/FontName","Moonstar").toString();
    int FontSize = IniManager::instance()->value("TimeDisplay/FontSize",25).toInt();
    int FontX= IniManager::instance()->value("TimeDisplay/X",0).toInt();
    int FontY = IniManager::instance()->value("TimeDisplay/Y",0).toInt();

    timeFormat = IniManager::instance()->value("TimeDisplay/TimeFormat","yyyy-MM-dd HH:mm:ss").toString();

    QColor color = QColor(170,255,255);
    QVariant variantColor = IniManager::instance()->value("TimeDisplay/Color",color);
    if (variantColor.canConvert<QColor>()) {
        color = variantColor.value<QColor>();
    } else {
        color = QColor(170,255,255);
    }
    this->setFontFamily(FontName);
    this->setFontPointSize(FontSize);
    this->setFontColor(color);
    setTimeMove(FontX,FontY);

    setAttribute(Qt::WA_TransparentForMouseEvents);

    this->setStyleSheet("background: transparent;");
}

/**
 * @brief 设置时间组件字体
 * @param font 字体
 */
void TimeDisplayWidget::setFont(const QFont &font)
{
    timeLabel->setFont(font);
}

/**
 * @brief 以内联样式表应用字体、字号与颜色（含透明度），优先级高于全局 QSS
 */
void TimeDisplayWidget::applyLabelStyle()
{
    if (!timeLabel) return;
    const QString family = m_fontFamily.isEmpty() ? QStringLiteral("Moonstar") : m_fontFamily;
    timeLabel->setStyleSheet(QStringLiteral(
        "QLabel#timeDisplayLabel { background: transparent; font-family: '%1'; font-size: %2pt; color: rgba(%3,%4,%5,%6); }")
        .arg(family, QString::number(m_fontSize))
        .arg(m_fontColor.red()).arg(m_fontColor.green()).arg(m_fontColor.blue()).arg(m_fontColor.alpha()));
}

// 设置字体的接口实现
void TimeDisplayWidget::setFontFamily(const QString &fontFamily)
{
    m_fontFamily = fontFamily;
    QFont currentFont = timeLabel->font();
    currentFont.setFamily(fontFamily);
    timeLabel->setFont(currentFont);
    applyLabelStyle();
}

// 设置字体大小的接口实现
void TimeDisplayWidget::setFontPointSize(int size)
{
    m_fontSize = size;
    QFont currentFont = timeLabel->font();
    currentFont.setPointSize(size);
    timeLabel->setFont(currentFont);
    this->setMinimumSize(size*17,size*3);
    //timeLabel->setMinimumSize(size*14,size*2);
    applyLabelStyle();
}

// 设置字体颜色的接口实现
void TimeDisplayWidget::setFontColor(const QColor &color)
{
    m_fontColor = color;
    QPalette palette = timeLabel->palette();
    palette.setColor(QPalette::WindowText, color);
    timeLabel->setPalette(palette);
    applyLabelStyle();
}

/**
 * @brief 移动时间组件位置
 * @param x X 坐标
 * @param y Y 坐标
 */
void TimeDisplayWidget::setTimeMove(int x, int y)
{
    if( x == 0 && y == 0 )
    {
        if(qApp->screens().size()>0)
        {
            int x = qApp->screens().at(0)->geometry().width()-this->width()-50;
            int y = qApp->screens().at(0)->geometry().height()-this->height()-100;
            this->move(x,y);

        }
    }
    else
    {
        this->move(x, y);
    }
}

/**
 * @brief 设置时间显示格式
 * @param format 格式字符串
 */
void TimeDisplayWidget::setTimeFormat(const QString &format)
{
    timeFormat = format;
}

/**
 * @brief 刷新时间显示
 */
void TimeDisplayWidget::updateTime()
{
    // 获取当前时间并按照设定格式格式化
    QDateTime currentDateTime = QDateTime::currentDateTime();
    QString formattedTime = currentDateTime.toString(timeFormat);
    timeLabel->setText(formattedTime);
}
