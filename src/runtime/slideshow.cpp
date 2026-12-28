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
#include "slideshow.h"
#include "../ini/inimanager.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QtGlobal>

#include <algorithm>

namespace Slideshow {

QStringList supportedImageSuffixes()
{
    static const QStringList suffixes = {
        QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"),
        QStringLiteral("apng"), QStringLiteral("bmp"), QStringLiteral("webp"),
        QStringLiteral("gif"), QStringLiteral("mng"), QStringLiteral("svg"),
        QStringLiteral("tif"), QStringLiteral("tiff"), QStringLiteral("ico"),
        QStringLiteral("icns")
    };
    return suffixes;
}

bool isSupportedImageFile(const QString &path)
{
    const QFileInfo info(path);
    if (!info.isFile())
        return false;
    return supportedImageSuffixes().contains(info.suffix().toLower());
}

Settings normalizeSettings(Settings settings)
{
    settings.folder = settings.folder.trimmed();
    settings.intervalSec = qBound(5, settings.intervalSec, 3600);
    int order = static_cast<int>(settings.order);
    if (order != 0 && order != 1)
        settings.order = Order::Sequential;
    return settings;
}

QStringList collectFiles(const QString &folder)
{
    QStringList files;
    const QString trimmed = folder.trimmed();
    if (trimmed.isEmpty())
        return files;

    const QFileInfo dirInfo(trimmed);
    if (dirInfo.isFile()) {
        if (isSupportedImageFile(trimmed))
            files << dirInfo.absoluteFilePath();
        return files;
    }
    if (!dirInfo.isDir())
        return files;

    const QStringList suffixList = supportedImageSuffixes();
    QSet<QString> suffixes;
    for (const QString &suffix : suffixList) {
        suffixes.insert(suffix);
    }
    const QFileInfoList entries = QDir(trimmed).entryInfoList(
                QDir::Files | QDir::Readable | QDir::NoDotAndDotDot, QDir::NoSort);
    for (const QFileInfo &info : entries) {
        if (info.fileName().startsWith(QLatin1Char('.')))
            continue;
        if (suffixes.contains(info.suffix().toLower()))
            files << info.absoluteFilePath();
    }
    std::sort(files.begin(), files.end(), [](const QString &a, const QString &b) {
        return QString::compare(QFileInfo(a).fileName(), QFileInfo(b).fileName(),
                                Qt::CaseInsensitive) < 0;
    });
    return files;
}

void Controller::setFiles(const QStringList &files)
{
    m_files = files;
    m_current = -1;
}

void Controller::setOrder(Order order)
{
    m_order = order;
}

void Controller::setSeed(quint32 seed)
{
    m_rng.seed(seed);
}

QString Controller::currentFile() const
{
    if (m_current < 0 || m_current >= m_files.size())
        return QString();
    return m_files.at(m_current);
}

int Controller::pickShuffleIndex(int exclude) const
{
    const int n = m_files.size();
    if (n <= 0)
        return -1;
    if (n == 1)
        return 0;
    std::uniform_int_distribution<int> dist(0, n - 2);
    int idx = dist(m_rng);
    if (idx >= exclude)
        ++idx;
    return idx;
}

QString Controller::start()
{
    if (m_files.isEmpty()) {
        m_current = -1;
        return QString();
    }
    if (m_order == Order::Shuffle)
        m_current = pickShuffleIndex(-1);
    else
        m_current = 0;
    return currentFile();
}

QString Controller::advance()
{
    if (m_files.isEmpty()) {
        m_current = -1;
        return QString();
    }
    if (m_current < 0 || m_current >= m_files.size())
        return start();
    if (m_order == Order::Shuffle) {
        m_current = pickShuffleIndex(m_current);
    } else {
        m_current = (m_current + 1) % m_files.size();
    }
    return currentFile();
}

namespace SlideshowStore {

Settings load()
{
    IniManager *ini = IniManager::instance();
    Settings s;
    s.enabled = ini->value("Slideshow/Enabled", false).toBool();
    s.folder = ini->value("Slideshow/Folder", QString()).toString();
    s.intervalSec = ini->value("Slideshow/IntervalSec", 60).toInt();
    int order = ini->value("Slideshow/Order", 0).toInt();
    s.order = (order == 1) ? Order::Shuffle : Order::Sequential;
    return normalizeSettings(s);
}

void save(const Settings &settings)
{
    const Settings s = normalizeSettings(settings);
    IniManager *ini = IniManager::instance();
    ini->setValue("Slideshow/Enabled", s.enabled);
    ini->setValue("Slideshow/Folder", s.folder);
    ini->setValue("Slideshow/IntervalSec", s.intervalSec);
    ini->setValue("Slideshow/Order", static_cast<int>(s.order));
    ini->sync();
}

} // namespace SlideshowStore

} // namespace Slideshow
