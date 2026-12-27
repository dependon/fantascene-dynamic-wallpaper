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
#include "playbackfanout.h"

void ScreenPlaybackFanout::addRenderer(const QString &screenKey, PlaybackRenderer *renderer)
{
    if (screenKey.isEmpty() || !renderer)
        return;
    m_renderers.insert(screenKey, renderer);
}

void ScreenPlaybackFanout::removeRenderer(const QString &screenKey)
{
    m_renderers.remove(screenKey);
}

void ScreenPlaybackFanout::clear()
{
    m_renderers.clear();
}

void ScreenPlaybackFanout::play()
{
    for (PlaybackRenderer *r : m_renderers)
        r->play();
}

void ScreenPlaybackFanout::pause()
{
    for (PlaybackRenderer *r : m_renderers)
        r->pause();
}

void ScreenPlaybackFanout::stop()
{
    for (PlaybackRenderer *r : m_renderers)
        r->stop();
}

bool ScreenPlaybackFanout::setFpsLimit(int fps)
{
    bool allOk = true;
    for (PlaybackRenderer *r : m_renderers) {
        if (!r->setFpsLimit(fps))
            allOk = false;
    }
    return allOk;
}

double ScreenPlaybackFanout::position() const
{
    if (!m_primaryKey.isEmpty()) {
        PlaybackRenderer *primary = m_renderers.value(m_primaryKey, nullptr);
        if (primary)
            return primary->position();
    }
    double firstValid = -1.0;
    for (PlaybackRenderer *r : m_renderers) {
        const double pos = r->position();
        if (pos > 0.0)
            return pos;
        if (pos >= 0.0 && firstValid < 0.0)
            firstValid = pos;
    }
    return firstValid;
}

bool ScreenPlaybackFanout::reload(bool disableHardwareDecoding)
{
    bool anyOk = m_renderers.isEmpty();
    for (PlaybackRenderer *r : m_renderers) {
        if (r->reload(disableHardwareDecoding))
            anyOk = true;
    }
    return anyOk;
}

bool ScreenPlaybackFanout::seek(double seconds)
{
    bool allOk = true;
    for (PlaybackRenderer *r : m_renderers) {
        if (!r->seek(seconds))
            allOk = false;
    }
    return allOk;
}

void ScreenPlaybackFanout::showStaticFallback(const QString &path)
{
    for (PlaybackRenderer *r : m_renderers)
        r->showStaticFallback(path);
}

void ScreenPlaybackFanout::clearStaticFallback()
{
    for (PlaybackRenderer *r : m_renderers)
        r->clearStaticFallback();
}
