/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 */
#include "playbacksettings.h"
#include "../ini/inimanager.h"

namespace PlaybackSettingsStore {

PlaybackSettings load()
{
    IniManager *ini = IniManager::instance();
    PlaybackSettings s;
    s.autoPauseFullscreen = ini->value("Playback/AutoPauseFullscreen", true).toBool();
    s.fullscreenEnterDelayMs = ini->value("Playback/FullscreenEnterDelayMs", 400).toInt();
    s.fullscreenExitDelayMs = ini->value("Playback/FullscreenExitDelayMs", 1200).toInt();
    s.autoPauseAppsOnly = ini->value("Playback/AutoPauseAppsOnly", false).toBool();
    s.resumeWatchdogMs = ini->value("Playback/ResumeWatchdogMs", 3000).toInt();
    s.staticFallback = ini->value("Playback/StaticFallback", true).toBool();

    s.batteryFpsLimit = ini->value("Power/BatteryFpsLimit", 30).toInt();
    s.lowBatteryPause = ini->value("Power/LowBatteryPause", false).toBool();
    s.lowBatteryThreshold = ini->value("Power/LowBatteryThreshold", 15).toInt();
    s.pauseOnBattery = ini->value("Power/PauseOnBattery", false).toBool();

    s.pauseOnLock = ini->value("Session/PauseOnLock", true).toBool();
    s.pauseOnSleep = ini->value("Session/PauseOnSleep", true).toBool();
    s.resumeFadeIn = ini->value("Session/ResumeFadeIn", true).toBool();
    return normalizedSettings(s);
}

void save(const PlaybackSettings &raw)
{
    const PlaybackSettings s = normalizedSettings(raw);
    IniManager *ini = IniManager::instance();
    ini->setValue("Playback/AutoPauseFullscreen", s.autoPauseFullscreen);
    ini->setValue("Playback/FullscreenEnterDelayMs", s.fullscreenEnterDelayMs);
    ini->setValue("Playback/FullscreenExitDelayMs", s.fullscreenExitDelayMs);
    ini->setValue("Playback/AutoPauseAppsOnly", s.autoPauseAppsOnly);
    ini->setValue("Playback/ResumeWatchdogMs", s.resumeWatchdogMs);
    ini->setValue("Playback/StaticFallback", s.staticFallback);

    ini->setValue("Power/BatteryFpsLimit", s.batteryFpsLimit);
    ini->setValue("Power/LowBatteryPause", s.lowBatteryPause);
    ini->setValue("Power/LowBatteryThreshold", s.lowBatteryThreshold);
    ini->setValue("Power/PauseOnBattery", s.pauseOnBattery);

    ini->setValue("Session/PauseOnLock", s.pauseOnLock);
    ini->setValue("Session/PauseOnSleep", s.pauseOnSleep);
    ini->setValue("Session/ResumeFadeIn", s.resumeFadeIn);
    ini->sync();
}

} // namespace PlaybackSettingsStore
