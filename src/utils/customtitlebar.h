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
#ifndef CUSTOMTITLEBAR_H
#define CUSTOMTITLEBAR_H

#include <QEvent>
#include <QIcon>
#include <QPoint>
#include <QString>
#include <QWidget>

class QLabel;
class QMainWindow;
class QPushButton;
class QMouseEvent;
class QResizeEvent;

/**
 * @brief 应用内自绘标题栏
 *
 * 用于替代窗口管理器提供的原生标题栏，使标题栏背景、文字和按钮跟随
 * 当前应用主题。窗口本身通过 FramelessWindowHelper 去掉系统边框，
 * 但拖动、最小化、最大化/还原、关闭行为仍然保留。
 */
class CustomTitleBar : public QWidget
{
    Q_OBJECT

public:
    /**
     * @brief 构造标题栏
     * @param hostWindow 标题栏所服务的顶层窗口
     * @param parent 标题栏父对象
     */
    explicit CustomTitleBar(QWidget *hostWindow, QWidget *parent = nullptr);

    /** @brief 设置标题文字 */
    void setTitle(const QString &title);

    /** @brief 设置标题栏左侧图标 */
    void setIcon(const QIcon &icon);

    /** @brief 是否显示最大化/还原按钮 */
    void setMaximizeVisible(bool visible);

    /** @brief 根据宿主窗口状态刷新最大化按钮 */
    void updateWindowState();

protected:
    /** @brief 监听宿主窗口状态变化 */
    bool eventFilter(QObject *obj, QEvent *event) override;

    /** @brief 标题栏尺寸变化时重新省略过长的标题 */
    void resizeEvent(QResizeEvent *event) override;

    /** @brief 鼠标按下：记录拖动起点或启动系统级移动 */
    void mousePressEvent(QMouseEvent *event) override;

    /** @brief 鼠标移动：无系统级移动支持时手动移动窗口 */
    void mouseMoveEvent(QMouseEvent *event) override;

    /** @brief 鼠标释放：结束拖动 */
    void mouseReleaseEvent(QMouseEvent *event) override;

    /** @brief 双击标题栏切换最大化/还原 */
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private Q_SLOTS:
    /** @brief 最小化宿主窗口 */
    void minimizeWindow();

    /** @brief 最大化或还原宿主窗口 */
    void toggleMaximize();

    /** @brief 关闭宿主窗口 */
    void closeWindow();

    /** @brief 按标题栏可用宽度省略过长标题 */
    void elideTitle();

private:
    QWidget *m_host{nullptr};
    QLabel *m_iconLabel{nullptr};
    QLabel *m_titleLabel{nullptr};
    QPushButton *m_minimizeButton{nullptr};
    QPushButton *m_maximizeButton{nullptr};
    QPushButton *m_closeButton{nullptr};
    QString m_titleText;
    QPoint m_dragOffset;
    bool m_dragging{false};
    bool m_systemMoveStarted{false};
};

/**
 * @brief 无边框窗口辅助工具
 *
 * 统一给顶层窗口设置 Qt::FramelessWindowHint，并把自绘标题栏插入窗口
 * 布局。对 QMainWindow 使用专用入口，避免破坏原有 centralWidget。
 */
class FramelessWindowHelper
{
public:
    /**
     * @brief 为普通 QWidget/QDialog 安装自绘标题栏
     * @param window 顶层窗口
     * @param title 标题文字；为空时使用 window->windowTitle()
     * @param allowMaximize 是否允许最大化
     * @return 安装好的标题栏
     */
    static CustomTitleBar *install(QWidget *window,
                                   const QString &title = QString(),
                                   bool allowMaximize = false);

    /**
     * @brief 为 QMainWindow 安装自绘标题栏
     * @param window 主窗口
     * @param title 标题文字；为空时使用 window->windowTitle()
     * @return 安装好的标题栏
     */
    static CustomTitleBar *installOnMainWindow(QMainWindow *window,
                                               const QString &title = QString());

    /**
     * @brief 为无边框顶层窗口启用边缘拖拽缩放
     *
     * 使用 FramelessWindowHint 的窗口没有系统缩放边框，此处在窗口四边与四角
     * 放置透明热区，按下拖动时直接调整窗口 geometry；窗口最大化/全屏时隐藏。
     * 同一窗口重复调用只生效一次。
     * @param window 顶层窗口
     * @param margin 边缘可拖拽宽度（像素）
     */
    static void enableResize(QWidget *window, int margin = 6);
};

#endif // CUSTOMTITLEBAR_H
