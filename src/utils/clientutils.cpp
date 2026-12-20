#include "clientutils.h"

#include <QColor>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QStringList>

namespace ClientUtils {

/**
 * @brief 计算文件的 MD5 校验值（十六进制字符串）
 * @param data 数据
 * @return 字符串结果，失败时返回空字符串
 */
QString md5Hex(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Md5).toHex();
}

/**
 * @brief 判断是否为旧版占位缩略图
 * @param img img
 * @return 操作成功返回 true，否则返回 false
 */
bool isLegacyPlaceholderThumbnail(const QImage &img)
{
    if (img.isNull() || img.width() != 256 || img.height() != 144) {
        return false;
    }
    const QColor bg = img.pixelColor(2, 2);
    if (bg.red() < 248 || bg.green() < 248 || bg.blue() < 248) {
        return false;
    }
    int redCount = 0;
    for (int y = 0; y < img.height() && redCount <= 100; ++y) {
        for (int x = 0; x < img.width(); ++x) {
            const QColor c = img.pixelColor(x, y);
            if (c.red() > 200 && c.green() < 80 && c.blue() < 80) {
                if (++redCount > 100) {
                    break;
                }
            }
        }
    }
    return redCount > 100;
}

/**
 * @brief 清理旧版占位缩略图文件
 * @param dirPath 目录路径
 * @return 整数结果
 */
int cleanupLegacyPlaceholderThumbnails(const QString &dirPath)
{
    QDir dir(dirPath);
    if (!dir.exists()) {
        return 0;
    }

    int removed = 0;
    const QStringList files = dir.entryList(QStringList() << QStringLiteral("*.png"), QDir::Files);
    for (const QString &name : files) {
        const QString filePath = dir.filePath(name);
        const QImage img(filePath);
        if (isLegacyPlaceholderThumbnail(img) && QFile::remove(filePath)) {
            ++removed;
        }
    }
    return removed;
}

/**
 * @brief 格式化播放列表切换间隔的显示文本
 * @param seconds seconds
 * @return 字符串结果，失败时返回空字符串
 */
QString formatPlaylistInterval(int seconds)
{
    const auto translate = [](const char *text) {
        return QCoreApplication::translate("PlaylistSettingDialog", text);
    };
    static const char *kNotSet = QT_TRANSLATE_NOOP("PlaylistSettingDialog", "未设置");
    static const char *kPerHours = QT_TRANSLATE_NOOP("PlaylistSettingDialog", "每 %1 小时切换");
    static const char *kPerMinutes = QT_TRANSLATE_NOOP("PlaylistSettingDialog", "每 %1 分钟切换");
    static const char *kPerMinSec = QT_TRANSLATE_NOOP("PlaylistSettingDialog", "每 %1 分 %2 秒切换");
    static const char *kPerSeconds = QT_TRANSLATE_NOOP("PlaylistSettingDialog", "每 %1 秒切换");
    if (seconds <= 0) {
        return translate(kNotSet);
    }
    if (seconds % 3600 == 0) {
        return translate(kPerHours).arg(seconds / 3600);
    }
    if (seconds % 60 == 0) {
        return translate(kPerMinutes).arg(seconds / 60);
    }
    if (seconds > 60) {
        return translate(kPerMinSec).arg(seconds / 60).arg(seconds % 60);
    }
    return translate(kPerSeconds).arg(seconds);
}

} // namespace ClientUtils
