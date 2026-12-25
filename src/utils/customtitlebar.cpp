/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * Author:     LiuMingHang <liuminghang0821@gmail.com>
 *
 * Maintainer: LiuMingHang <liuminghang0821@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#include "customtitlebar.h"

#include "application.h"

#include <QDebug>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QList>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QWindow>
#include <QVBoxLayout>

namespace {

/**
 * @brief 取鼠标事件的全局坐标（兼容 Qt5/Qt6 接口差异）
 */
QPoint globalMousePos(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->globalPosition().toPoint();
#else
    return event->globalPos();
#endif
}

QPushButton *createTitleButton(QWidget *parent, const QString &objectName, const QString &text)
{
    QPushButton *button = new QPushButton(text, parent);
    button->setObjectName(objectName);
    button->setFocusPolicy(Qt::NoFocus);
    button->setCursor(Qt::ArrowCursor);
    button->setFixedSize(34, 28);
    return button;
}

/**
 * @brief 无边框窗口单条边缘/边角的拖拽缩放热区
 *
 * 热区是覆盖在窗口边缘的透明子控件，只负责接收鼠标事件并调整顶层窗口
 * geometry；不参与任何布局，也不绘制内容。
 */
class WindowResizeHandle : public QWidget
{
public:
    WindowResizeHandle(QWidget *target, Qt::Edges edges, QWidget *parent)
        : QWidget(parent), m_target(target), m_edges(edges)
    {
        setObjectName(QStringLiteral("windowResizeHandle"));
        setAttribute(Qt::WA_NoSystemBackground, true);
        setCursor(cursorForEdges(edges));
    }

protected:
    /** @brief 按下左键：记录起始窗口位置与鼠标全局坐标并抓取鼠标 */
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton || !m_target) {
            QWidget::mousePressEvent(event);
            return;
        }
        if (m_target->isMaximized() || m_target->isFullScreen()) {
            QWidget::mousePressEvent(event);
            return;
        }
        m_active = true;
        m_startGlobal = globalMousePos(event);
        m_startGeometry = m_target->geometry();
        // 拖拽时窗口边缘随鼠标移动，抓取鼠标保证持续收到移动/释放事件
        grabMouse();
        event->accept();
    }

    /** @brief 拖动中：按当前拖拽的边/角计算新窗口矩形 */
    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!m_active || !m_target) {
            QWidget::mouseMoveEvent(event);
            return;
        }
        const QPoint delta = globalMousePos(event) - m_startGlobal;
        QRect geometry = m_startGeometry;
        const int minWidth = qMax(1, m_target->minimumWidth());
        const int minHeight = qMax(1, m_target->minimumHeight());

        if (m_edges & Qt::LeftEdge) {
            geometry.setLeft(qMin(geometry.left() + delta.x(),
                                  m_startGeometry.right() - minWidth + 1));
        } else if (m_edges & Qt::RightEdge) {
            geometry.setRight(qMax(geometry.right() + delta.x(),
                                   m_startGeometry.left() + minWidth - 1));
        }
        if (m_edges & Qt::TopEdge) {
            geometry.setTop(qMin(geometry.top() + delta.y(),
                                 m_startGeometry.bottom() - minHeight + 1));
        } else if (m_edges & Qt::BottomEdge) {
            geometry.setBottom(qMax(geometry.bottom() + delta.y(),
                                    m_startGeometry.top() + minHeight - 1));
        }
        if (geometry != m_target->geometry()) {
            m_target->setGeometry(geometry);
        }
        event->accept();
    }

    /** @brief 松开左键：结束缩放并释放鼠标抓取 */
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (m_active && event->button() == Qt::LeftButton) {
            m_active = false;
            releaseMouse();
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

private:
    /** @brief 按拖拽方向选择对应的缩放光标 */
    static Qt::CursorShape cursorForEdges(Qt::Edges edges)
    {
        const bool left = edges & Qt::LeftEdge;
        const bool right = edges & Qt::RightEdge;
        const bool top = edges & Qt::TopEdge;
        const bool bottom = edges & Qt::BottomEdge;
        if ((left && top) || (right && bottom)) {
            return Qt::SizeFDiagCursor;
        }
        if ((right && top) || (left && bottom)) {
            return Qt::SizeBDiagCursor;
        }
        if (left || right) {
            return Qt::SizeHorCursor;
        }
        return Qt::SizeVerCursor;
    }

    QPointer<QWidget> m_target;   // 被缩放的顶层窗口
    Qt::Edges m_edges;            // 该热区负责的边/角
    QPoint m_startGlobal;         // 按下时的鼠标全局坐标
    QRect m_startGeometry;        // 按下时的窗口矩形
    bool m_active{false};         // 是否正在拖拽缩放
};

/**
 * @brief 管理无边框窗口的八个缩放松手：随窗口尺寸重排，最大化/全屏时隐藏
 */
class WindowResizeGripper : public QObject
{
public:
    WindowResizeGripper(QWidget *window, int margin)
        : QObject(window), m_window(window), m_margin(qMax(2, margin))
    {
        // 热区挂在主窗口内容宿主上（QMainWindow 取 centralWidget），
        // 这样热区坐标与窗口客户区一致，也不会被主窗口私有布局干扰
        QWidget *surface = window;
        if (QMainWindow *mainWindow = qobject_cast<QMainWindow *>(window)) {
            if (mainWindow->centralWidget()) {
                surface = mainWindow->centralWidget();
            }
        }
        m_surface = surface;

        // 先创建四条边，再创建四个角；后创建的四角位于最上层
        const Qt::Edges edges[] = {
            Qt::LeftEdge, Qt::RightEdge, Qt::TopEdge, Qt::BottomEdge,
            Qt::LeftEdge | Qt::TopEdge, Qt::RightEdge | Qt::TopEdge,
            Qt::LeftEdge | Qt::BottomEdge, Qt::RightEdge | Qt::BottomEdge
        };
        for (Qt::Edges edge : edges) {
            m_handles.append(new WindowResizeHandle(window, edge, surface));
        }

        window->installEventFilter(this);
        surface->installEventFilter(this);
        layoutHandles();
    }

protected:
    /** @brief 窗口/内容区尺寸或状态变化时重排热区 */
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == m_window || watched == m_surface) {
            switch (event->type()) {
            case QEvent::Resize:
            case QEvent::Show:
            case QEvent::LayoutRequest:
            case QEvent::WindowStateChange:
                layoutHandles();
                break;
            default:
                break;
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    /** @brief 按内容区尺寸摆放八个热区；窗口最大化或全屏时隐藏 */
    void layoutHandles()
    {
        if (!m_window || !m_surface) {
            return;
        }
        const bool disabled = m_window->isMaximized() || m_window->isFullScreen();
        const int w = m_surface->width();
        const int h = m_surface->height();
        if (w <= 0 || h <= 0) {
            return;
        }
        const int m = m_margin;
        // 四角热区略大，方便从角落沿两个方向同时缩放
        const int c = qBound(1, qMin(qMin(m * 2, w / 2), h / 2), qMax(m, 1));

        const QRect rects[] = {
            QRect(0, c, m, qMax(0, h - 2 * c)),               // 左
            QRect(w - m, c, m, qMax(0, h - 2 * c)),           // 右
            QRect(c, 0, qMax(0, w - 2 * c), m),               // 上
            QRect(c, h - m, qMax(0, w - 2 * c), m),           // 下
            QRect(0, 0, c, c),                                // 左上
            QRect(w - c, 0, c, c),                            // 右上
            QRect(0, h - c, c, c),                            // 左下
            QRect(w - c, h - c, c, c)                         // 右下
        };
        for (int i = 0; i < m_handles.size(); ++i) {
            WindowResizeHandle *handle = m_handles.at(i);
            handle->setVisible(!disabled);
            if (!disabled) {
                handle->setGeometry(rects[i]);
                // 热区必须压在页面内容及标题栏之上才能收到边缘鼠标事件
                handle->raise();
            }
        }
    }

    QPointer<QWidget> m_window;    // 顶层窗口
    QPointer<QWidget> m_surface;   // 热区宿主（窗口客户区）
    int m_margin;                  // 边缘热区宽度
    QList<WindowResizeHandle *> m_handles;
};

} // namespace

CustomTitleBar::CustomTitleBar(QWidget *hostWindow, QWidget *parent)
    : QWidget(parent), m_host(hostWindow)
{
    setObjectName("appTitleBar");
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedHeight(TITLEBAR_HEIGHT);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 0, 8, 0);
    layout->setSpacing(8);

    m_iconLabel = new QLabel(this);
    m_iconLabel->setObjectName("appTitleIcon");
    m_iconLabel->setFixedSize(18, 18);
    m_iconLabel->setScaledContents(true);
    layout->addWidget(m_iconLabel);

    m_titleLabel = new QLabel(this);
    m_titleLabel->setObjectName("appTitleText");
    m_titleLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_titleLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    layout->addWidget(m_titleLabel, 1);

    m_minimizeButton = createTitleButton(this, "titleBarBtn", QStringLiteral("−"));
    m_maximizeButton = createTitleButton(this, "titleBarBtn", QStringLiteral("□"));
    m_closeButton = createTitleButton(this, "titleCloseBtn", QStringLiteral("×"));

    layout->addWidget(m_minimizeButton);
    layout->addWidget(m_maximizeButton);
    layout->addWidget(m_closeButton);

    connect(m_minimizeButton, &QPushButton::clicked, this, &CustomTitleBar::minimizeWindow);
    connect(m_maximizeButton, &QPushButton::clicked, this, &CustomTitleBar::toggleMaximize);
    connect(m_closeButton, &QPushButton::clicked, this, &CustomTitleBar::closeWindow);

    setMaximizeVisible(false);

    if (m_host) {
        setTitle(m_host->windowTitle());
        setIcon(m_host->windowIcon());
        m_host->installEventFilter(this);
    }
}

void CustomTitleBar::setTitle(const QString &title)
{
    m_titleText = title;
    elideTitle();
}

void CustomTitleBar::setIcon(const QIcon &icon)
{
    if (!m_iconLabel) {
        return;
    }
    if (icon.isNull()) {
        m_iconLabel->hide();
        return;
    }
    m_iconLabel->setPixmap(icon.pixmap(18, 18));
    m_iconLabel->show();
}

void CustomTitleBar::setMaximizeVisible(bool visible)
{
    if (m_maximizeButton) {
        m_maximizeButton->setVisible(visible);
    }
}

void CustomTitleBar::updateWindowState()
{
    if (!m_maximizeButton || !m_host) {
        return;
    }
    m_maximizeButton->setText(m_host->isMaximized() ? QStringLiteral("❐") : QStringLiteral("□"));
}

bool CustomTitleBar::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == m_host && event->type() == QEvent::WindowStateChange) {
        updateWindowState();
    }
    return QWidget::eventFilter(obj, event);
}

void CustomTitleBar::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    elideTitle();
}

void CustomTitleBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !m_host) {
        return;
    }

    // 只有按钮需要拦截点击；标题文字和图标所在的 QLabel 不应阻止拖动。
    if (qobject_cast<QPushButton *>(childAt(event->pos())) != nullptr) {
        return;
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    m_dragOffset = event->globalPosition().toPoint() - m_host->frameGeometry().topLeft();
#else
    m_dragOffset = event->globalPos() - m_host->frameGeometry().topLeft();
#endif
    m_dragging = true;
    m_systemMoveStarted = false;
    event->accept();
}

void CustomTitleBar::mouseMoveEvent(QMouseEvent *event)
{
    // 最大化/全屏时禁止拖动标题栏移动窗口
    if (m_host && (m_host->isMaximized() || m_host->isFullScreen())) {
        m_dragging = false;
        QWidget::mouseMoveEvent(event);
        return;
    }
    if (m_dragging && !m_systemMoveStarted && m_host) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        m_host->move(event->globalPosition().toPoint() - m_dragOffset);
#else
        m_host->move(event->globalPos() - m_dragOffset);
#endif
    }
    QWidget::mouseMoveEvent(event);
}

void CustomTitleBar::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    m_systemMoveStarted = false;
    QWidget::mouseReleaseEvent(event);
}

void CustomTitleBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_maximizeButton && m_maximizeButton->isVisible()) {
        toggleMaximize();
    }
    QWidget::mouseDoubleClickEvent(event);
}

void CustomTitleBar::minimizeWindow()
{
    if (m_host) {
        m_host->showMinimized();
    }
}

void CustomTitleBar::toggleMaximize()
{
    if (!m_host) {
        return;
    }
    if (m_host->isMaximized()) {
        m_host->showNormal();
    } else {
        m_host->showMaximized();
    }
    updateWindowState();
}

void CustomTitleBar::closeWindow()
{
    if (m_host) {
        m_host->close();
    }
}

void CustomTitleBar::elideTitle()
{
    if (!m_titleLabel) {
        return;
    }
    const int available = qMax(20, m_titleLabel->width());
    const QString elided = QFontMetrics(m_titleLabel->font()).elidedText(m_titleText, Qt::ElideRight, available);
    m_titleLabel->setText(elided);
}

CustomTitleBar *FramelessWindowHelper::install(QWidget *window, const QString &title, bool allowMaximize)
{
    if (!window) {
        return nullptr;
    }

    CustomTitleBar *bar = new CustomTitleBar(window, window);
    bar->setTitle(title.isEmpty() ? window->windowTitle() : title);
    bar->setMaximizeVisible(allowMaximize && window->minimumSize() != window->maximumSize());

    QVBoxLayout *layout = qobject_cast<QVBoxLayout *>(window->layout());
    if (layout) {
        layout->insertWidget(0, bar);
    } else {
        qWarning() << "FramelessWindowHelper: window" << window->metaObject()->className()
                   << "has no QVBoxLayout; title bar was not inserted into layout";
        bar->setParent(window);
        bar->move(0, 0);
    }

    Qt::WindowFlags flags = window->windowFlags();
    flags |= Qt::FramelessWindowHint | Qt::WindowSystemMenuHint;
    if (allowMaximize) {
        flags |= Qt::WindowMinMaxButtonsHint;
    }
    window->setWindowFlags(flags);

    const QSize current = window->size();
    if (window->minimumSize() == window->maximumSize()) {
        window->setFixedSize(current.width(), current.height() + TITLEBAR_HEIGHT);
    } else {
        window->resize(current.width(), current.height() + TITLEBAR_HEIGHT);
    }

    return bar;
}

CustomTitleBar *FramelessWindowHelper::installOnMainWindow(QMainWindow *window, const QString &title)
{
    if (!window) {
        return nullptr;
    }

    QWidget *content = window->takeCentralWidget();
    const QSize contentSize = content ? content->size() : window->size();

    QWidget *host = new QWidget(window);
    host->setObjectName("appWindowHost");
    host->setAttribute(Qt::WA_StyledBackground, true);

    QVBoxLayout *hostLayout = new QVBoxLayout(host);
    hostLayout->setContentsMargins(0, 0, 0, 0);
    hostLayout->setSpacing(0);

    CustomTitleBar *bar = new CustomTitleBar(window, host);
    bar->setTitle(title.isEmpty() ? window->windowTitle() : title);
    bar->setMaximizeVisible(true);
    hostLayout->addWidget(bar);

    if (content) {
        content->setParent(host);
        hostLayout->addWidget(content);
    }

    window->setCentralWidget(host);

    Qt::WindowFlags flags = window->windowFlags();
    flags |= Qt::FramelessWindowHint | Qt::WindowSystemMenuHint | Qt::WindowMinMaxButtonsHint;
    window->setWindowFlags(flags);

    // 主窗口不再固定大小：按默认尺寸打开，允许用户拖拽边缘自由缩放与最大化/还原
    window->resize(contentSize.width(), contentSize.height() + TITLEBAR_HEIGHT);
    // 无边框窗口没有系统缩放边框，补充八个方向的边缘缩放热区
    FramelessWindowHelper::enableResize(window);

    return bar;
}

void FramelessWindowHelper::enableResize(QWidget *window, int margin)
{
    if (!window) {
        return;
    }
    // 同一窗口只安装一次
    if (window->findChild<QObject *>(QStringLiteral("windowResizeGripper"))) {
        return;
    }
    WindowResizeGripper *gripper = new WindowResizeGripper(window, margin);
    gripper->setObjectName(QStringLiteral("windowResizeGripper"));
}
