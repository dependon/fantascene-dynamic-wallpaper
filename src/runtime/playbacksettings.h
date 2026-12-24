/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#ifndef PLAYBACKSETTINGS_H
#define PLAYBACKSETTINGS_H

#include "playbackpolicy.h"

/**
 * 播放策略相关配置键的读写（Playback/* Power/* Session/*）。
 * 集中在这里便于 UI、备份白名单与控制器共用同一套默认值。
 */
namespace PlaybackSettingsStore {

PlaybackSettings load();
void save(const PlaybackSettings &settings);

} // namespace PlaybackSettingsStore

#endif // PLAYBACKSETTINGS_H
