#ifndef FANTASCENE_SHAREPATH_H
#define FANTASCENE_SHAREPATH_H

// 运行时定位程序共享数据目录，使同一份二进制同时兼容两种部署方式：
//   1) AppImage：数据位于 $APPDIR/usr/share/fantascene-dynamic-wallpaper
//   2) 系统安装（deb/rpm）：数据位于 /usr/share/fantascene-dynamic-wallpaper
// 优先检测 AppImage 内路径，不存在时回退到系统路径（"重试一次"语义）。
#include <QString>
#include <QFile>
#include <QDir>

inline QString fantasceneShareDir()
{
    const QString appdir = QString::fromLocal8Bit(qgetenv("APPDIR"));
    if (!appdir.isEmpty()) {
        const QString cand = appdir + "/usr/share/fantascene-dynamic-wallpaper";
        if (QFile::exists(cand + "/normal/normal.mp4"))
            return cand;
        // 仅打包了部分资源时，只要目录本身存在也优先使用 AppImage 内路径
        if (QDir(cand).exists())
            return cand;
    }
    return QStringLiteral("/usr/share/fantascene-dynamic-wallpaper");
}

#endif // FANTASCENE_SHAREPATH_H
