/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#ifndef DISPLAYPLANNER_H
#define DISPLAYPLANNER_H

#include "screentopology.h"

#include <QHash>
#include <QRect>
#include <QString>
#include <QVector>

/** 显示模式；数值与旧内部枚举 ScreenMode 前三项保持一致。 */
enum class DisplayMode {
    Copy = 0,       // 复制/镜像：所有屏同一内容源，各自等比适配
    Extend = 1,     // 跨屏拼接：同一内容映射到虚拟桌面并逐屏裁切
    PerScreen = 3,  // 每屏独立：每屏绑定独立壁纸
    Manual = 2      // 手动区域：在指定屏局部坐标内定位
};

QString displayModeToString(DisplayMode mode);
DisplayMode displayModeFromString(const QString &text, DisplayMode fallback = DisplayMode::Copy);

/** 把全局坐标矩形换算到某屏 Surface 的局部坐标（原点 0,0）。 */
QRect localRectForScreen(const QRect &globalRect, const QRect &screenGeometry);

/** 计算虚拟桌面 union 矩形。 */
QRect virtualDesktopRect(const QVector<ScreenDescriptor> &screens);

struct DisplayPlan
{
    QString screenKey;
    QString screenName;
    QRect screenGeometry;   // 全局屏幕几何
    QRect localViewport;    // 相对本屏左上角的绘制区域
    QRect sourceRect;       // Extend 模式下源在虚拟桌面坐标系中的裁剪矩形
    QString source;         // 本屏壁纸路径/URL
    bool muted = true;      // 仅发声屏为 false
    bool visible = true;    // Manual 模式下非目标屏为 false
    bool staticDegraded = false; // 超出解码并发预算时降级为静态首帧
    bool isPrimary = false;
};

struct PlannerInput
{
    ScreenTopologySnapshot topology;
    DisplayMode mode = DisplayMode::Copy;
    QString defaultSource;
    QHash<QString, QString> perScreenSources; // screenKey -> source
    QString audioScreenKey = QStringLiteral("primary"); // "primary" 或具体 screenKey
    QString manualScreenKey;                  // 为空则主屏
    QRect manualRect;                         // 全局坐标
    int maxConcurrentVideoDecoders = 4;       // <=0 表示不限制
};

/**
 * 纯函数显示规划器：给定拓扑与输入，产出每屏一份 DisplayPlan。
 * 不访问 QScreen / QWidget / 播放器，可完整单测 1/2/3/4/6 屏、负坐标、L 形排列。
 */
namespace DisplayPlanner {

QVector<DisplayPlan> plan(const PlannerInput &input);

/** 判断发声屏 key（解析 "primary"、无效 key 回退主屏）。 */
QString resolveAudioScreenKey(const ScreenTopologySnapshot &topology, const QString &audioScreenKey);

/** 对规划结果应用解码并发预算（非主屏优先降级，主屏最后降级）。 */
void applyDecoderBudget(QVector<DisplayPlan> &plans, int maxConcurrentVideoDecoders);

} // namespace DisplayPlanner

#endif // DISPLAYPLANNER_H
