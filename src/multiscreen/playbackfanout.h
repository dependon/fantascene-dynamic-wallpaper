/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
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
#ifndef PLAYBACKFANOUT_H
#define PLAYBACKFANOUT_H

#include "runtime/playbackcontroller.h"

#include <QHash>
#include <QString>

/**
 * 聚合渲染器：实现 PlaybackRenderer，把 PlaybackController 的唯一状态机
 * 扇出到任意数量的屏幕渲染器（X11 副屏播放器、Wayland surface 等）。
 * 屏幕热插拔时动态增删，不需要重建 PlaybackController。
 */
class ScreenPlaybackFanout : public PlaybackRenderer
{
public:
    void addRenderer(const QString &screenKey, PlaybackRenderer *renderer);
    void removeRenderer(const QString &screenKey);
    void clear();
    int count() const { return m_renderers.size(); }
    bool contains(const QString &screenKey) const { return m_renderers.contains(screenKey); }
    void setPrimaryScreenKey(const QString &key) { m_primaryKey = key; }
    QString primaryScreenKey() const { return m_primaryKey; }

    void play() override;
    void pause() override;
    void stop() override;
    bool setFpsLimit(int fps) override;
    double position() const override;
    bool reload(bool disableHardwareDecoding) override;
    bool seek(double seconds) override;
    void showStaticFallback(const QString &path) override;
    void clearStaticFallback() override;

private:
    QHash<QString, PlaybackRenderer *> m_renderers;
    QString m_primaryKey;
};

#endif // PLAYBACKFANOUT_H
