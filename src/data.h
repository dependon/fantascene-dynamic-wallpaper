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
#ifndef DATA_H
#define DATA_H
#include <QString>
#include <QStringList>
#include <QMetaType>
enum ScreenMode {
    IdCopyScreen = 0,
    IdlayoutScreen = 1,
    IdManualSet = 2,
    IdPerScreen = 3  // 每屏独立壁纸（旧 IsPath2 迁移目标）
};

struct MoreSetData {
    int fps = 10;
    QString vo = "";
    QString hwdec = "auto-safe";
    bool isShowDesktopIcon = true;
    bool isTop = true;
    bool isEventPenetration = false;
    double m_DesktopTransparency = 0.99;
    double m_WallpaperTransparency = 0.99;
    QString fontColor ="default";
    QString language  ="";
    QString theme = "";
    QString defaultPath1 = "";
    QString defaultPath2 = "";
};

struct VideoData {
    QString md5;
    QString name;
    QString description;
    QString category;
    QString author;
    QString fileName;
    QString downloadPath;
    int downloadCount;
    qint64 filesize;
    int width;
    int height;
    QByteArray picture; // Assuming picture is stored as a binary object
};
// Qt5 的信号/队列连接需要显式注册元类型（Qt6 自动注册，显式声明同样合法）
Q_DECLARE_METATYPE(VideoData)
Q_DECLARE_METATYPE(QList<VideoData>)

struct DownloadInfo
{
    QString url; //原始下载地址
    QString outputFilePath; //保存名称
    QString extraPath; //额外信息
    QString program; //下载程序（wget/aria2c）
    QStringList programArgs; //下载程序参数（直接传给 QProcess，不经过 shell）
    QString logFilePath; //日志文件路径
    bool appendLog = false; //是否把进程输出追加到 logFilePath
    int downloadIngTaskCount = 0; //正在下载的任务数量
    bool bDownloaded = false; //下载成功与否
    bool useBuiltin = false; // true=使用内置 QNetworkAccessManager 下载；false=外部 wget/aria2 进程
    qint64 downloadedBytes = 0; //已下载字节数（内置下载）
    qint64 totalBytes = 0; //总字节数（内置下载，来自 Content-Length）
};
Q_DECLARE_METATYPE(DownloadInfo)

enum VideoWidgetType {
    Type_Mpv = 0,
    Type_QMedia = 1,
};
// Qt5 下信号参数里的枚举需要注册元类型，否则 QSignalSpy/队列连接会丢失参数
Q_DECLARE_METATYPE(VideoWidgetType)

#endif // DATA_H
