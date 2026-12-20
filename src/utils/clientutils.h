#ifndef CLIENTUTILS_H
#define CLIENTUTILS_H

#include <QByteArray>
#include <QString>

class QImage;

// 客户端与界面无关的纯逻辑工具，供主程序与单元测试共用。
namespace ClientUtils {

// 十六进制 MD5（小写）
QString md5Hex(const QByteArray &data);

// 判断是否为旧版本 v1 缓存的“白底 + 红色文字”占位缩略图（256x144）
bool isLegacyPlaceholderThumbnail(const QImage &img);

// 清理目录中旧版占位缩略图，返回删除数量
int cleanupLegacyPlaceholderThumbnails(const QString &dirPath);

// 循环播放间隔文案（翻译上下文保持为 PlaylistSettingDialog）
QString formatPlaylistInterval(int seconds);

} // namespace ClientUtils

#endif // CLIENTUTILS_H
