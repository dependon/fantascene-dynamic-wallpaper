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
#ifndef PRESENCESTATUS_H
#define PRESENCESTATUS_H

#include <QString>

/**
 * 桌面环境事实的快照（纯数据）：供设置页「播放策略」卡片显示状态胶囊。
 * 由 Application::presenceStatus() 从 PresenceService 汇总，测试/无服务时取默认值。
 */
struct PresenceStatus {
    bool fullscreenSupported = false;
    QString fullscreenBackend;   // 例如 X11 / KWin
    bool fullscreenActive = false;
    QString fullscreenApp;
    bool locked = false;
    bool sleeping = false;
    bool batteryDetected = false;
    bool onBattery = false;
    int batteryPercent = -1;     // -1 未知
};

#endif // PRESENCESTATUS_H
