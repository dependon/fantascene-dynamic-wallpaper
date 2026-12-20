/*
 * fantascene-dynamic-wallpaper - desktop extension utilities
 *
 * Copyright (C) 2026 Liu MingHang <liuminghang0821@gmail.com>
 *
 * Pure-logic helpers for the built-in desktop (IconView): icon position
 * persistence, background luminance estimation, type-ahead matching,
 * ~/Templates scanning, custom desktop-action parsing and unique file
 * naming. Kept free of widget dependencies so it is unit-testable.
 */

#ifndef DESKTOPUTILS_H
#define DESKTOPUTILS_H

#include <QString>
#include <QStringList>
#include <QMap>
#include <QPoint>
#include <QVector>
#include <QImage>

namespace DesktopUtils {

// ---------- 自定义右键动作（desktop-actions 注册表） ----------
struct DesktopAction
{
    QString name;        // 菜单显示名
    QString icon;        // 主题图标名（可为空）
    QString exec;        // 命令行（支持 %f 占位：逐个选中文件执行）
    bool fileScope;      // true=文件菜单可用, false=空白菜单可用
};

// 图标位置文件路径：$HOME/.config/fantascene-dynamic-wallpaper/desktop_positions.ini
QString positionsFilePath();

// 读取持久化的图标位置（key=绝对文件路径, value=网格坐标）
QMap<QString, QPoint> loadIconPositions();

// 持久化图标位置（原子写：先写临时文件再替换）
bool saveIconPositions(const QMap<QString, QPoint> &positions);

// 图标网格尺寸钳制：合法区间 [80, 240]，越界归到最近的预设档位
int clampIconSize(int size);

// 估算图片平均相对亮度（0.0=黑, 1.0=白），使用感知加权并按 48x27 采样
double luminance(const QImage &image);

// 在给定候选名中找出以 prefix 开头（不区分大小写）的第一项；无命中返回空串
QString findTypeAheadMatch(const QStringList &names, const QString &prefix);

// 扫描模板目录（~/Templates 与 ~/.Templates，均存在时合并去重）
QStringList templateFiles(const QString &homePath);

// 解析 desktop-actions 目录下的 .desktop 动作文件（非法/缺 Name/Exec 的跳过）
QVector<DesktopAction> parseActionFiles(const QString &dirPath);

// 在目录中生成不冲突的目标路径：baseName[i].suffix 从 1 起递增（suffix 可空）
QString uniqueFilePath(const QString &dir, const QString &baseName, const QString &suffix);

} // namespace DesktopUtils

#endif // DESKTOPUTILS_H
