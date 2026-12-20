/*
 * fantascene-dynamic-wallpaper - desktop extension utilities
 *
 * Copyright (C) 2026 Liu MingHang <liuminghang0821@gmail.com>
 */

#include "desktoputils.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTextStream>
#include <QStandardPaths>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QtMath>

namespace DesktopUtils {

/**
 * @brief 返回桌面图标位置配置文件路径
 * @return 字符串结果，失败时返回空字符串
 */
QString positionsFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
           + "/.config/fantascene-dynamic-wallpaper/desktop_positions.ini";
}

/**
 * @brief 从配置文件加载图标位置
 */
QMap<QString, QPoint> loadIconPositions()
{
    QMap<QString, QPoint> result;
    QSettings settings(positionsFilePath(), QSettings::IniFormat);
    const QByteArray json = settings.value(QStringLiteral("Positions/data")).toByteArray();
    if (json.isEmpty()) {
        return result;
    }
    const QJsonObject obj = QJsonDocument::fromJson(json).object();
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
        const QJsonArray xy = it.value().toArray();
        if (xy.size() == 2) {
            result.insert(it.key(), QPoint(xy.at(0).toInt(), xy.at(1).toInt()));
        }
    }
    return result;
}

/**
 * @brief 保存图标位置到配置文件
 * @param QString QString
 * @param positions positions
 * @return 操作成功返回 true，否则返回 false
 */
bool saveIconPositions(const QMap<QString, QPoint> &positions)
{
    QJsonObject obj;
    for (auto it = positions.constBegin(); it != positions.constEnd(); ++it) {
        obj.insert(it.key(), QJsonArray{it.value().x(), it.value().y()});
    }
    QSettings settings(positionsFilePath(), QSettings::IniFormat);
    settings.setValue(QStringLiteral("Positions/data"),
                      QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
    settings.sync();
    return settings.status() == QSettings::NoError;
}

/**
 * @brief 把图标尺寸限制在允许范围内
 * @param size 尺寸
 * @return 整数结果
 */
int clampIconSize(int size)
{
    if (size < 80) {
        return 80;
    }
    if (size > 240) {
        return 240;
    }
    return size;
}

/**
 * @brief 计算颜色或图片的亮度值
 * @param image 图片
 * @return 处理结果
 */
double luminance(const QImage &image)
{
    if (image.isNull()) {
        return -1.0;
    }
    const QImage sampled = image.scaled(48, 27, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                               .convertToFormat(QImage::Format_RGB32);
    qint64 sum = 0;
    int count = 0;
    for (int y = 0; y < sampled.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(sampled.constScanLine(y));
        for (int x = 0; x < sampled.width(); ++x) {
            const QRgb px = line[x];
            // 感知亮度加权（Rec.709），alpha 忽略（已转 RGB32）
            sum += qRound(0.2126 * qRed(px) + 0.7152 * qGreen(px) + 0.0722 * qBlue(px));
            ++count;
        }
    }
    return count > 0 ? double(sum) / double(count) / 255.0 : -1.0;
}

/**
 * @brief 按键入字符前缀查找匹配的图标项
 * @param names names
 * @param prefix prefix
 * @return 字符串结果，失败时返回空字符串
 */
QString findTypeAheadMatch(const QStringList &names, const QString &prefix)
{
    if (prefix.isEmpty()) {
        return QString();
    }
    const QString lower = prefix.toLower();
    for (const QString &name : names) {
        if (name.toLower().startsWith(lower)) {
            return name;
        }
    }
    return QString();
}

/**
 * @brief 返回桌面模板文件列表
 * @param homePath homePath
 * @return 结果列表
 */
QStringList templateFiles(const QString &homePath)
{
    QStringList result;
    QStringList seen;
    const QStringList dirs = {
        homePath + "/Templates",
        homePath + "/.Templates"
    };
    for (const QString &dirPath : dirs) {
        QDir dir(dirPath);
        if (!dir.exists()) {
            continue;
        }
        const QFileInfoList files = dir.entryInfoList(QDir::Files, QDir::Name);
        for (const QFileInfo &fi : files) {
            if (!seen.contains(fi.absoluteFilePath())) {
                seen << fi.absoluteFilePath();
                result << fi.absoluteFilePath();
            }
        }
    }
    return result;
}

/**
 * @brief 反转义 desktop 文件中的键值
 * @param value 值
 * @return 字符串结果，失败时返回空字符串
 */
static QString unescapeKeyValue(QString value)
{
    value.replace("\\n", "\n").replace("\\t", "\t").replace("\\\\", "\\");
    return value;
}

/**
 * @brief 解析桌面动作配置文件
 * @param dirPath 目录路径
 * @return 结果列表
 */
QVector<DesktopAction> parseActionFiles(const QString &dirPath)
{
    QVector<DesktopAction> result;
    QDir dir(dirPath);
    if (!dir.exists()) {
        return result;
    }
    const QFileInfoList files = dir.entryInfoList(QStringList() << "*.desktop", QDir::Files, QDir::Name);
    for (const QFileInfo &fi : files) {
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;
        }
        DesktopAction action;
        action.fileScope = false;
        bool inEntry = false;
        bool hasName = false, hasExec = false;
        QTextStream ts(&f);  // Qt6 默认 UTF-8
        while (!ts.atEnd()) {
            const QString line = ts.readLine().trimmed();
            if (line.isEmpty() || line.startsWith('#')) {
                continue;
            }
            if (line.startsWith('[')) {
                inEntry = (line == QStringLiteral("[Desktop Entry]"));
                continue;
            }
            if (!inEntry) {
                continue;
            }
            const int eq = line.indexOf('=');
            if (eq <= 0) {
                continue;
            }
            const QString key = line.left(eq).trimmed();
            const QString value = unescapeKeyValue(line.mid(eq + 1).trimmed());
            if (key == QLatin1String("Name")) {
                action.name = value;
                hasName = true;
            } else if (key == QLatin1String("Icon")) {
                action.icon = value;
            } else if (key == QLatin1String("Exec")) {
                action.exec = value;
                hasExec = true;
            } else if (key == QLatin1String("Scope")) {
                action.fileScope = (value.compare(QLatin1String("file"), Qt::CaseInsensitive) == 0);
            }
        }
        if (hasName && hasExec && !action.name.isEmpty() && !action.exec.isEmpty()) {
            result << action;
        }
    }
    return result;
}

/**
 * @brief 生成不与现有文件冲突的唯一路径
 * @param dir 目录
 * @param baseName baseName
 * @param suffix suffix
 * @return 字符串结果，失败时返回空字符串
 */
QString uniqueFilePath(const QString &dir, const QString &baseName, const QString &suffix)
{
    const QString sep = suffix.isEmpty() ? QString() : QStringLiteral(".");
    for (int i = 1; i < 1000; ++i) {
        const QString candidate = dir + "/" + baseName + QString::number(i) + sep + suffix;
        if (!QFileInfo::exists(candidate)) {
            return candidate;
        }
    }
    // 兜底：用时间戳保证唯一
    return dir + "/" + baseName + QString::number(QDateTime::currentMSecsSinceEpoch())
           + sep + suffix;
}

} // namespace DesktopUtils
