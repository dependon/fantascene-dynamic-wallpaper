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
#include <QList>
#include <QString>
#include <QStringList>
#include <QWidget>

/**
 * @brief 窗口内的页内提示 / 确认 / 颜色选择 / 文件选择 / 浮层面板
 *
 * 主窗口与桌面根窗口都不再弹出独立的 QMessageBox / QColorDialog / QFileDialog，
 * 所有提示、确认卡片、颜色选择器、文件选择卡和二级面板统一显示在各自窗口的
 * 内容区域之上（按宿主区域注册表解析作用域）。
 *
 * 使用方式：
 *  - settingWindow 构造时调用 InPageUi::attach(contentArea) 注册主宿主；
 *  - Wallpaper（桌面根窗口）构造时调用 InPageUi::attach(this) 注册桌面宿主；
 *  - 业务代码调用 InPageUi::info()/warning()/confirm()/pickColor()/pickFile()/
 *    showPanel()/alert()，或传入 scope（当前窗口内任意控件）自动解析到对应宿主。
 *
 * 浮层采用栈结构：页面面板在栈底，文件选择卡 / 确认卡等模态卡片压在栈顶，
 * 取消后回到下层；仅栈顶接收输入与焦点。
 *
 * 若尚未绑定宿主（例如组件被单独实例化），所有接口都会自动回退到系统对话框，
 * 保证原有功能不受影响。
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
     * @brief 文件/目录/应用选择请求描述
     *
     * 用途预设（Preset）决定默认标题、过滤分组与起始目录；
     * 业务侧只需指定预设和可选的起始目录。
     */
    struct FileRequest {
        /** @brief 选择器用途预设 */
        enum class Preset {
            WallpaperVideo,       ///< 选择壁纸视频（主界面 / 第二屏 / 默认壁纸）
            ImportVideos,         ///< 批量导入历史视频
            ThumbnailImage,       ///< 选择缩略图（图片）
            UploadVideo,          ///< 上传壁纸选择视频
            SteamDirectory,       ///< 选择 Wallpaper Engine 所在目录
            ApplicationFile,      ///< 选择应用程序（.desktop）
            Custom                ///< 自定义（按字段生效）
        };

        /** @brief 选择模式 */
        enum class Mode {
            OpenFile,         ///< 单选文件
            OpenFiles,        ///< 多选文件
            ExistingDirectory ///< 选择目录
        };

        /** @brief 过滤器分组（显示在下拉框中的一组扩展名） */
        struct FilterGroup {
            QString label;
            QStringList patterns;

            FilterGroup() {}
            FilterGroup(const QString &l, const QStringList &p) : label(l), patterns(p) {}
        };

        Preset preset = Preset::Custom;
        Mode mode = Mode::OpenFile;
        QString title;                  ///< 为空时按预设取默认标题
        QString startDir;               ///< 为空时按"上次目录 → 预设默认目录"解析
        QStringList nameFilters;        ///< 兼容字段：未指定 filters 时作为唯一过滤分组
        QList<FilterGroup> filters;     ///< 过滤器分组；为空时按预设取默认
        QString acceptText;             ///< 为空时按模式取「打开 / 选择 / 选择此文件夹」
        bool multiple = false;          ///< 兼容字段：为 true 时等同 Mode::OpenFiles
    };

    /**
     * @brief 注册一个页内 UI 宿主区域（主窗口内容区、桌面根窗口等）
     *
     * 第一个注册的宿主作为默认宿主（未传 scope 的旧接口使用它）。
     * 重复对同一区域调用不会创建多个宿主。
     * @param area 宿主区域控件
     */
    static void attach(QWidget *area);

    /**
     * @brief 解除宿主绑定
     * @param area 指定要移除的宿主区域；传 nullptr 时清空全部宿主
     */
    static void detach(QWidget *area = nullptr);

    /** @brief 是否已经绑定任意宿主 */
    static bool isAttached();

    /** @brief 默认（主窗口）宿主的页内 UI 浮层控件（用于监听显示/隐藏以禁用侧边栏） */
    static QWidget *layerWidget();

    // ---------------- 非阻塞提示条（顶部 toast） ----------------
    static void notify(Kind kind, const QString &title, const QString &text);
    static void notify(QWidget *scope, Kind kind, const QString &title, const QString &text);

    /** @brief 普通信息提示（非阻塞） */
    static void info(const QString &title, const QString &text);
    static void info(QWidget *scope, const QString &title, const QString &text);

    /** @brief 成功提示（非阻塞） */
    static void success(const QString &title, const QString &text);
    static void success(QWidget *scope, const QString &title, const QString &text);

    /** @brief 警告提示（非阻塞） */
    static void warning(const QString &title, const QString &text);
    static void warning(QWidget *scope, const QString &title, const QString &text);

    /** @brief 错误提示（非阻塞） */
    static void error(const QString &title, const QString &text);
    static void error(QWidget *scope, const QString &title, const QString &text);

    // ---------------- 阻塞卡片 ----------------
    /**
     * @brief 页内确认卡片（阻塞，直到用户点击确认/取消）
     * @return 用户点击确认返回 true，取消 / Esc / 隐藏返回 false
     */
    static bool confirm(const QString &title, const QString &text);
    static bool confirm(QWidget *scope, const QString &title, const QString &text);

    /**
     * @brief 页内单按钮信息卡（阻塞，仅「知道了」按钮；用于属性、错误等长文本）
     * @param scope 作用域控件（解析到所在窗口的宿主）
     */
    static void alert(QWidget *scope, Kind kind, const QString &title, const QString &text);

    /**
     * @brief 页内颜色选择器（阻塞）
     * @param initial 初始颜色
     * @param withAlpha 是否允许调整透明度
     * @return 选中的颜色；取消时返回无效 QColor
     */
    static QColor pickColor(const QColor &initial, bool withAlpha);
    static QColor pickColor(QWidget *scope, const QColor &initial, bool withAlpha);

    // ---------------- 文件/目录/应用选择卡 ----------------
    /**
     * @brief 页内单文件/目录选择（阻塞）
     * @param scope 作用域控件；用于解析宿主
     * @param req 选择请求
     * @return 选中的本地绝对路径；取消返回空字符串
     */
    static QString pickFile(QWidget *scope, const FileRequest &req);

    /**
     * @brief 页内多文件/目录选择（阻塞）
     * @param scope 作用域控件；用于解析宿主
     * @param req 选择请求
     * @return 选中的本地绝对路径列表；取消返回空列表
     */
    static QStringList pickFiles(QWidget *scope, const FileRequest &req);

    // ---------------- 浮层面板与浮层栈 ----------------
    /**
     * @brief 在右侧显示区中央显示一个基础浮层面板（清空旧栈后压入栈底）
     * @param content 面板内容控件，会被重新挂到浮层上
     * @param closeOnBackdrop 点击遮罩是否关闭面板
     * @param owned 面板关闭后是否自动销毁 content
     * @return 绑定宿主时返回 true；未绑定时返回 false（调用方自行回退）
     */
    static bool showPanel(QWidget *content, bool closeOnBackdrop = true, bool owned = false);

    /**
     * @brief 在当前栈顶之上压入一张模态卡片
     * @param content 卡片控件
     * @param closeOnBackdrop 点击遮罩是否关闭该卡片
     * @param owned 弹出后是否自动销毁 content
     */
    static void pushCard(QWidget *content, bool closeOnBackdrop = true, bool owned = false);

    /** @brief 弹出并关闭栈顶卡片（若为 owned 则销毁；栈空时隐藏遮罩） */
    static void popCard();

    /** @brief 关闭当前基础浮层面板 */
    static void hidePanel();

    /** @brief 当前是否有基础浮层面板显示 */
    static bool hasPanel();

    /** @brief 当前显示的栈底基础浮层面板控件（没有时返回 nullptr） */
    static QWidget *currentPanel();

private:
    InPageUi() = delete;
};

#endif // INPAGEUI_H
