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
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#ifndef INPAGEUI_H
#define INPAGEUI_H

#include <QColor>
#include <QString>
#include <QWidget>

/**
 * @brief 右侧显示区内的页内提示 / 确认 / 颜色选择 / 浮层面板
 *
 * 应用主窗口不再弹出独立的 QMessageBox / QColorDialog / 二级对话框，
 * 所有提示、确认卡片、颜色选择器和面板统一显示在右侧内容区之上。
 *
 * 使用方式：
 *  - settingWindow 构造时调用 InPageUi::attach(contentArea) 绑定宿主区域；
 *  - 业务代码调用 InPageUi::info()/warning()/confirm()/pickColor()/showPanel()。
 *
 * 若尚未绑定宿主（例如组件被单独实例化、或在桌面图标浮层中使用），
 * 所有接口都会自动回退到系统对话框，保证原有功能不受影响。
 */
class InPageUi
{
public:
    /** @brief 提示条样式：普通信息 / 成功 / 警告 / 错误 */
    enum class Kind {
        Info,
        Success,
        Warning,
        Error
    };

    /**
     * @brief 绑定右侧显示区作为页内 UI 的宿主
     * @param area 右侧显示区控件（内容区）
     */
    static void attach(QWidget *area);

    /** @brief 解除绑定并销毁页内 UI 层 */
    static void detach();

    /** @brief 是否已经绑定宿主 */
    static bool isAttached();

    /** @brief 页内 UI 浮层控件（用于监听显示/隐藏以禁用侧边栏） */
    static QWidget *layerWidget();

    /**
     * @brief 在右侧显示区顶部弹出一条非阻塞提示
     * @param kind 提示类型
     * @param title 标题（可为空）
     * @param text 正文
     */
    static void notify(Kind kind, const QString &title, const QString &text);

    /** @brief 普通信息提示（非阻塞） */
    static void info(const QString &title, const QString &text);

    /** @brief 成功提示（非阻塞） */
    static void success(const QString &title, const QString &text);

    /** @brief 警告提示（非阻塞） */
    static void warning(const QString &title, const QString &text);

    /** @brief 错误提示（非阻塞） */
    static void error(const QString &title, const QString &text);

    /**
     * @brief 页内确认卡片（阻塞，直到用户点击确认/取消）
     * @return 用户点击确认返回 true，取消返回 false
     */
    static bool confirm(const QString &title, const QString &text);

    /**
     * @brief 页内颜色选择器（阻塞）
     * @param initial 初始颜色
     * @param withAlpha 是否允许调整透明度
     * @return 选中的颜色；取消时返回无效 QColor
     */
    static QColor pickColor(const QColor &initial, bool withAlpha);

    /**
     * @brief 在右侧显示区中央显示一个浮层面板（表单 / 设置 / 上传 / 循环设置等）
     * @param content 面板内容控件，会被重新挂到浮层上
     * @param closeOnBackdrop 点击遮罩是否关闭面板
     * @param owned 面板关闭后是否自动销毁 content
     * @return 绑定宿主时返回 true；未绑定时返回 false（调用方自行回退）
     */
    static bool showPanel(QWidget *content, bool closeOnBackdrop = true, bool owned = false);

    /** @brief 关闭当前浮层面板 */
    static void hidePanel();

    /** @brief 当前是否有浮层面板显示 */
    static bool hasPanel();

    /** @brief 当前显示的浮层面板控件（没有时返回 nullptr） */
    static QWidget *currentPanel();

private:
    InPageUi() = delete;
};

#endif // INPAGEUI_H
