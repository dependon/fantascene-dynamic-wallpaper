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
#include "wallpapertypes.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>

namespace WallpaperTypes {

bool isPngApngFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    static const QByteArray pngSignature("\x89PNG\r\n\x1a\n", 8);
    if (file.read(8) != pngSignature)
        return false;

    constexpr qint64 kMaxChunkLength = 64 * 1024 * 1024;
    int guard = 0;
    while (!file.atEnd() && guard++ < 1024) {
        const QByteArray lengthBytes = file.read(4);
        const QByteArray type = file.read(4);
        if (lengthBytes.size() != 4 || type.size() != 4)
            return false;
        const quint32 length = (quint32(quint8(lengthBytes[0])) << 24)
                | (quint32(quint8(lengthBytes[1])) << 16)
                | (quint32(quint8(lengthBytes[2])) << 8)
                | quint32(quint8(lengthBytes[3]));
        if (type == QByteArrayLiteral("acTL"))
            return true;
        if (type == QByteArrayLiteral("IDAT") || type == QByteArrayLiteral("IEND"))
            return false;
        if (qint64(length) > kMaxChunkLength)
            return false;
        // 跳过数据 + 4 字节 CRC
        if (!file.seek(file.pos() + qint64(length) + 4))
            return false;
    }
    return false;
}

WallpaperMediaKind classifyPath(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (trimmed.isEmpty())
        return WallpaperMediaKind::Unknown;

    // 网页 URL / file:// URL
    const QUrl url(trimmed);
    if (url.isValid() && !url.scheme().isEmpty()) {
        const QString scheme = url.scheme().toLower();
        if (scheme == QLatin1String("http") || scheme == QLatin1String("https")) {
            const QString p = url.path().toLower();
            if (p.endsWith(QLatin1String(".html")) || p.endsWith(QLatin1String(".htm")))
                return WallpaperMediaKind::Web;
            return WallpaperMediaKind::Video;
        }
        if (scheme == QLatin1String("file")) {
            const QString local = url.toLocalFile();
            if (!local.isEmpty())
                return classifyPath(local);
            return WallpaperMediaKind::Unknown;
        }
    }

    const QFileInfo info(trimmed);
    if (info.exists()) {
        if (info.isDir()) {
            const QDir dir(trimmed);
            if (dir.exists(QStringLiteral("index.html")) || dir.exists(QStringLiteral("index.htm")))
                return WallpaperMediaKind::Web;
            const QStringList html = dir.entryList(QStringList() << QStringLiteral("*.html")
                                                               << QStringLiteral("*.htm"),
                                                  QDir::Files);
            if (!html.isEmpty())
                return WallpaperMediaKind::Web;
            return WallpaperMediaKind::Unknown;
        }
        if (info.isFile()) {
            const QString suffix = info.suffix().toLower();
            if (suffix == QLatin1String("html") || suffix == QLatin1String("htm"))
                return WallpaperMediaKind::Web;
            if (suffix == QLatin1String("apng"))
                return WallpaperMediaKind::Apng;
            if (suffix == QLatin1String("png"))
                return isPngApngFile(trimmed) ? WallpaperMediaKind::Apng
                                               : WallpaperMediaKind::StaticImage;
            if (suffix == QLatin1String("gif") || suffix == QLatin1String("mng"))
                return WallpaperMediaKind::AnimatedImage;
            if (suffix == QLatin1String("jpg") || suffix == QLatin1String("jpeg")
                    || suffix == QLatin1String("webp") || suffix == QLatin1String("bmp")
                    || suffix == QLatin1String("svg") || suffix == QLatin1String("tif")
                    || suffix == QLatin1String("tiff") || suffix == QLatin1String("ico")
                    || suffix == QLatin1String("icns"))
                return WallpaperMediaKind::StaticImage;
            return WallpaperMediaKind::Video;
        }
    }

    // 路径尚不存在时按扩展名兜底
    const QString lower = trimmed.toLower();
    if (lower.endsWith(QLatin1String(".html")) || lower.endsWith(QLatin1String(".htm")))
        return WallpaperMediaKind::Web;
    if (lower.endsWith(QLatin1String(".apng")))
        return WallpaperMediaKind::Apng;
    if (lower.endsWith(QLatin1String(".gif")) || lower.endsWith(QLatin1String(".mng")))
        return WallpaperMediaKind::AnimatedImage;
    for (const QString &suffix : {QStringLiteral(".jpg"), QStringLiteral(".jpeg"),
                                  QStringLiteral(".png"), QStringLiteral(".webp"),
                                  QStringLiteral(".bmp"), QStringLiteral(".svg"),
                                  QStringLiteral(".tif"), QStringLiteral(".tiff"),
                                  QStringLiteral(".ico"), QStringLiteral(".icns")}) {
        if (lower.endsWith(suffix))
            return WallpaperMediaKind::StaticImage;
    }
    return WallpaperMediaKind::Video;
}

bool isQtImageKind(WallpaperMediaKind kind)
{
    return kind == WallpaperMediaKind::StaticImage || kind == WallpaperMediaKind::AnimatedImage;
}

QString kindKey(WallpaperMediaKind kind)
{
    switch (kind) {
    case WallpaperMediaKind::Video:
        return QStringLiteral("video");
    case WallpaperMediaKind::StaticImage:
        return QStringLiteral("image");
    case WallpaperMediaKind::AnimatedImage:
        return QStringLiteral("animated");
    case WallpaperMediaKind::Apng:
        return QStringLiteral("apng");
    case WallpaperMediaKind::Web:
        return QStringLiteral("web");
    case WallpaperMediaKind::Unknown:
        return QStringLiteral("unknown");
    }
    return QStringLiteral("unknown");
}

} // namespace WallpaperTypes
