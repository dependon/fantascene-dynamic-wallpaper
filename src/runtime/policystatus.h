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
#ifndef POLICYSTATUS_H
#define POLICYSTATUS_H

#include <QString>
#include "playbackpolicy.h"
#include "presencestatus.h"

/**
 * 播放策略卡片的状态胶囊文案（纯函数）：设置 + 桌面事实 → 文本 + 色调。
 * 色调映射到 QSS 动态属性 state：ok / warn / off / muted。
 */
namespace PolicyStatus {

enum class Tone {
    Ok,
    Warn,
    Off,
    Muted
};

struct Pill {
    QString text;
    Tone tone = Tone::Off;

    Pill() = default;
    Pill(const QString &t, Tone toneValue) : text(t), tone(toneValue) {}
};

QString toneName(Tone tone);

/** 第 1 张卡片：全屏时自动暂停。 */
Pill fullscreenPill(const PlaybackSettings &settings, const PresenceStatus &presence);
/** 第 2 张卡片：电池供电时省电。 */
Pill batteryPill(const PlaybackSettings &settings, const PresenceStatus &presence);
/** 第 3 张卡片：锁屏与休眠。 */
Pill lockSleepPill(const PlaybackSettings &settings, const PresenceStatus &presence);

} // namespace PolicyStatus

#endif // POLICYSTATUS_H
