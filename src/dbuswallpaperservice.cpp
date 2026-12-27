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
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "dbuswallpaperservice.h"
#include "wallpaper.h"

#include "application.h"
DBusWallpaperService::DBusWallpaperService(Wallpaper *parent)
    : QDBusAbstractAdaptor(parent),
      m_parent(parent)
{

}

Wallpaper *DBusWallpaperService::parent() const
{
    return m_parent;
}

/**
 * @brief 设置并播放指定壁纸文件（DBus 接口）
 * @param path 路径
 */
void DBusWallpaperService::setFile(const QString &path)
{
    m_parent->setFile(path);
}

void DBusWallpaperService::setScreenFile(const QString &screenKeyOrName, const QString &path)
{
    m_parent->setScreenFile(screenKeyOrName, path);
}

QStringList DBusWallpaperService::listScreens()
{
    return m_parent->listScreens();
}

/**
 * @brief 设置播放器音量
 * @param volume 音量
 */
void DBusWallpaperService::setVolume(const qint32 volume)
{
    m_parent->setVolume(volume);
}

/**
 * @brief 停止播放并清空当前壁纸
 */
void DBusWallpaperService::clear()
{
    m_parent->clear();
}

/**
 * @brief 开始播放当前壁纸
 */
void DBusWallpaperService::play()
{
    m_parent->play();
}

/**
 * @brief 暂停播放
 */
void DBusWallpaperService::pause()
{
    m_parent->pause();
}

/**
 * @brief 停止线程或网络请求
 */
void DBusWallpaperService::stop()
{
    m_parent->stop();
}

/**
 * @brief 激活并展示应用主窗口（DBus 接口）
 */
void DBusWallpaperService::activeWindow()
{
    Q_EMIT dApp->sigActiveWindow();
}

/**
 * @brief 当前播放状态：playing / paused:<reason> / static / stopped（只读）
 */
QString DBusWallpaperService::playbackState()
{
    return m_parent->playbackState();
}

/**
 * @brief 当前暂停原因（只读）
 */
QString DBusWallpaperService::pauseReason()
{
    return m_parent->pauseReason();
}
