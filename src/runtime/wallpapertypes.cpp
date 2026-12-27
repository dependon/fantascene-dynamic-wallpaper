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
#include "runtime/slideshow.h"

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

bool isLocalLibraryFile(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix.isEmpty())
        return false;

    static const QStringList mediaSuffixes = {
        QStringLiteral("3g2"), QStringLiteral("3ga"), QStringLiteral("3gp"), QStringLiteral("3gp2"),
        QStringLiteral("3gpp"), QStringLiteral("amv"), QStringLiteral("asf"), QStringLiteral("asx"),
        QStringLiteral("avf"), QStringLiteral("avi"), QStringLiteral("bdm"), QStringLiteral("bdmv"),
        QStringLiteral("bik"), QStringLiteral("clpi"), QStringLiteral("cpi"), QStringLiteral("dat"),
        QStringLiteral("divx"), QStringLiteral("drc"), QStringLiteral("dv"), QStringLiteral("dvr-ms"),
        QStringLiteral("f4v"), QStringLiteral("flv"), QStringLiteral("gvi"), QStringLiteral("gxf"),
        QStringLiteral("hdmov"), QStringLiteral("hlv"), QStringLiteral("iso"), QStringLiteral("letv"),
        QStringLiteral("lrv"), QStringLiteral("m1v"), QStringLiteral("m2p"), QStringLiteral("m2t"),
        QStringLiteral("m2ts"), QStringLiteral("m2v"), QStringLiteral("m3u"), QStringLiteral("m3u8"),
        QStringLiteral("m4v"), QStringLiteral("mkv"), QStringLiteral("moov"), QStringLiteral("mov"),
        QStringLiteral("mp2"), QStringLiteral("mp2v"), QStringLiteral("mp4"), QStringLiteral("mp4v"),
        QStringLiteral("mpe"), QStringLiteral("mpeg"), QStringLiteral("mpeg1"), QStringLiteral("mpeg2"),
        QStringLiteral("mpeg4"), QStringLiteral("mpg"), QStringLiteral("mpl"), QStringLiteral("mpls"),
        QStringLiteral("mpv"), QStringLiteral("mpv2"), QStringLiteral("mqv"), QStringLiteral("mts"),
        QStringLiteral("mtv"), QStringLiteral("mxf"), QStringLiteral("mxg"), QStringLiteral("nsv"),
        QStringLiteral("nuv"), QStringLiteral("ogg"), QStringLiteral("ogm"), QStringLiteral("ogv"),
        QStringLiteral("ogx"), QStringLiteral("ps"), QStringLiteral("qt"), QStringLiteral("qtvr"),
        QStringLiteral("ram"), QStringLiteral("rec"), QStringLiteral("rm"), QStringLiteral("rmj"),
        QStringLiteral("rmm"), QStringLiteral("rms"), QStringLiteral("rmvb"), QStringLiteral("rmx"),
        QStringLiteral("rp"), QStringLiteral("rpl"), QStringLiteral("rv"), QStringLiteral("rvx"),
        QStringLiteral("thp"), QStringLiteral("tod"), QStringLiteral("tp"), QStringLiteral("trp"),
        QStringLiteral("ts"), QStringLiteral("tts"), QStringLiteral("txd"), QStringLiteral("vcd"),
        QStringLiteral("vdr"), QStringLiteral("vob"), QStringLiteral("vp8"), QStringLiteral("vro"),
        QStringLiteral("webm"), QStringLiteral("wm"), QStringLiteral("wmv"), QStringLiteral("wtv"),
        QStringLiteral("xesc"), QStringLiteral("xspf"),
        QStringLiteral("mp3"), QStringLiteral("wav"), QStringLiteral("wma"), QStringLiteral("m4a"),
        QStringLiteral("aac"), QStringLiteral("ac3"), QStringLiteral("ape"), QStringLiteral("flac"),
        QStringLiteral("ra"), QStringLiteral("mka"), QStringLiteral("dts"), QStringLiteral("opus"),
        QStringLiteral("html"), QStringLiteral("htm")
    };
    if (mediaSuffixes.contains(suffix))
        return true;
    return Slideshow::supportedImageSuffixes().contains(suffix);
}

bool isWebWallpaper(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (trimmed.isEmpty())
        return false;
    const QUrl url(trimmed);
    if (url.isValid() && !url.scheme().isEmpty()) {
        const QString scheme = url.scheme().toLower();
        if (scheme == QLatin1String("http") || scheme == QLatin1String("https"))
            return true;
        if (scheme == QLatin1String("file"))
            return isWebWallpaper(url.toLocalFile());
    }
    const QFileInfo info(trimmed);
    if (info.exists()) {
        if (info.isFile()) {
            const QString suffix = info.suffix().toLower();
            return suffix == QLatin1String("html") || suffix == QLatin1String("htm");
        }
        if (info.isDir()) {
            const QDir dir(trimmed);
            if (dir.exists(QStringLiteral("index.html")) || dir.exists(QStringLiteral("index.htm")))
                return true;
            return !dir.entryList(QStringList() << QStringLiteral("*.html") << QStringLiteral("*.htm"),
                                  QDir::Files).isEmpty();
        }
    }
    return trimmed.endsWith(QLatin1String(".html"), Qt::CaseInsensitive)
            || trimmed.endsWith(QLatin1String(".htm"), Qt::CaseInsensitive);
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
