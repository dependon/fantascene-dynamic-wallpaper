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
#include <QMainWindow>
#include <QMouseEvent>
#include <QPushButton>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QWindow>
#include <QVBoxLayout>

namespace {

QPushButton *createTitleButton(QWidget *parent, const QString &objectName, const QString &text)
{
    QPushButton *button = new QPushButton(text, parent);
    button->setObjectName(objectName);
    button->setFocusPolicy(Qt::NoFocus);
    button->setCursor(Qt::ArrowCursor);
    button->setFixedSize(34, 28);
    return button;
}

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
    bar->setMaximizeVisible(false);
    hostLayout->addWidget(bar);

    if (content) {
        content->setParent(host);
        hostLayout->addWidget(content);
    }

    window->setCentralWidget(host);

    Qt::WindowFlags flags = window->windowFlags();
    flags |= Qt::FramelessWindowHint | Qt::WindowSystemMenuHint;
    window->setWindowFlags(flags);
    window->setFixedSize(contentSize.width(), contentSize.height() + TITLEBAR_HEIGHT);

    return bar;
}
