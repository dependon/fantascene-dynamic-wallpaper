/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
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
#ifndef WALLPAPERTYPES_H
#define WALLPAPERTYPES_H

#include <QString>

/**
 * 壁纸媒体类型判定（阶段二渲染增强）：
 * - 静态图片与 GIF/动态 WebP 走 Qt 图片控件；
 * - APNG 与视频走 mpv；
 * - HTML/目录/网页 URL 走 WebEngine。
 */
enum class WallpaperMediaKind {
    Video = 0,
    StaticImage = 1,
    AnimatedImage = 2,
    Apng = 3,
    Web = 4,
    Unknown = 5
};

namespace WallpaperTypes {

/** 通过 PNG 块结构判断是否含 acTL（APNG 动画控制块，必须在 IDAT 之前）。 */
bool isPngApngFile(const QString &path);

WallpaperMediaKind classifyPath(const QString &path);

/** 统一网页壁纸判定（http(s)、.html/.htm、含 index.html 的目录）；X11/Wayland 共用。 */
bool isWebWallpaper(const QString &path);

/** 静态图片与 GIF/WebP 等 Qt 图片控件可渲染的类型。 */
bool isQtImageKind(WallpaperMediaKind kind);

/**
 * 本地壁纸库收录判定：常见视频/音频/网页后缀，或受支持的图片/动图后缀。
 * 仅按扩展名判断，不检查文件是否存在。
 */
bool isLocalLibraryFile(const QString &path);

QString kindKey(WallpaperMediaKind kind);

} // namespace WallpaperTypes

#endif // WALLPAPERTYPES_H
