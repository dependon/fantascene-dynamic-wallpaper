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
#ifndef SLIDESHOW_H
#define SLIDESHOW_H

#include <QString>
#include <QStringList>

#include <random>

/** 图片轮播（素材库）：目录扫描、顺序/随机选图与配置读写。 */
namespace Slideshow {

enum class Order {
    Sequential = 0,
    Shuffle = 1
};

struct Settings {
    bool enabled = false;
    QString folder;
    int intervalSec = 60;
    Order order = Order::Sequential;
};

Settings normalizeSettings(Settings settings);

/** 支持的图片/动图扩展名（小写，不含点）。 */
QStringList supportedImageSuffixes();
bool isSupportedImageFile(const QString &path);

/**
 * 收集目录下（不递归）支持的图片，按文件名不区分大小写排序。
 * folder 本身是受支持的图片文件时返回该单文件；目录不存在返回空。
 */
QStringList collectFiles(const QString &folder);

/** 轮播选序器：不依赖定时器，便于单测；定时器由 Wallpaper 持有。 */
class Controller
{
public:
    void setFiles(const QStringList &files);
    QStringList files() const { return m_files; }
    void setOrder(Order order);
    void setSeed(quint32 seed);

    int count() const { return m_files.size(); }
    bool isEmpty() const { return m_files.isEmpty(); }
    int currentIndex() const { return m_current; }
    QString currentFile() const;

    /** 选出第一张并返回；空列表返回空串。 */
    QString start();
    /** 选出下一张并返回（顺序循环；随机模式保证不连续重复同一张）。 */
    QString advance();

private:
    int pickShuffleIndex(int exclude) const;

    QStringList m_files;
    Order m_order = Order::Sequential;
    int m_current = -1;
    mutable std::mt19937 m_rng{std::random_device{}()};
};

/** 配置键：Slideshow/Enabled、Folder、IntervalSec(5..3600)、Order(0/1)。 */
namespace SlideshowStore {

Settings load();
void save(const Settings &settings);

} // namespace SlideshowStore

} // namespace Slideshow

#endif // SLIDESHOW_H
