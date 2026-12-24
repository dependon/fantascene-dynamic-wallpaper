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
#include "rendereffects.h"
#include "../ini/inimanager.h"

#include <QCoreApplication>
#include <QStringList>
#include <QtGlobal>

RenderEffects normalizeRenderEffects(RenderEffects effects)
{
    effects.brightness = qBound(-100, effects.brightness, 100);
    effects.contrast = qBound(-100, effects.contrast, 100);
    effects.saturation = qBound(-100, effects.saturation, 100);
    effects.gamma = qBound(-100, effects.gamma, 100);
    effects.sharpen = qBound(0, effects.sharpen, 100);
    effects.blur = qBound(0, effects.blur, 100);
    effects.dim = qBound(0, effects.dim, 100);
    return effects;
}

bool isNeutralEffects(const RenderEffects &effects)
{
    const RenderEffects e = normalizeRenderEffects(effects);
    return e.brightness == 0 && e.contrast == 0 && e.saturation == 0
            && e.gamma == 0 && e.sharpen == 0 && e.blur == 0 && e.dim == 0;
}

QString mpvVideoFilterString(const RenderEffects &effects, int fpsLimit)
{
    const RenderEffects e = normalizeRenderEffects(effects);
    const int fps = fpsLimit > 0 ? fpsLimit : 0;

    if (isNeutralEffects(e))
        return fps > 0 ? QStringLiteral("fps=%1").arg(fps) : QString();

    QStringList chain;
    if (fps > 0)
        chain << QStringLiteral("fps=%1").arg(fps);

    if (e.brightness != 0 || e.contrast != 0 || e.saturation != 0 || e.gamma != 0) {
        const double brightness = e.brightness * 0.5 / 100.0;
        const double contrast = qBound(0.2, 1.0 + e.contrast * 0.8 / 100.0, 1.8);
        const double saturation = qBound(0.0, 1.0 + e.saturation / 100.0, 2.0);
        const double gamma = qBound(0.2, 1.0 + e.gamma / 100.0, 2.0);
        chain << QStringLiteral("eq=brightness=%1:contrast=%2:saturation=%3:gamma=%4")
                     .arg(QString::number(brightness, 'f', 3),
                          QString::number(contrast, 'f', 3),
                          QString::number(saturation, 'f', 3),
                          QString::number(gamma, 'f', 3));
    }
    if (e.blur > 0) {
        const double sigma = e.blur * 12.0 / 100.0;
        chain << QStringLiteral("gblur=sigma=%1").arg(QString::number(sigma, 'f', 2));
    }
    if (e.sharpen > 0) {
        const double amount = e.sharpen * 1.5 / 100.0;
        chain << QStringLiteral("unsharp=5:5:%1").arg(QString::number(amount, 'f', 2));
    }
    if (e.dim > 0) {
        const double alpha = e.dim / 100.0;
        chain << QStringLiteral("drawbox=x=0:y=0:w=iw:h=ih:color=black@%1:t=fill")
                     .arg(QString::number(alpha, 'f', 3));
    }
    return QStringLiteral("lavfi=[%1]").arg(chain.join(QLatin1Char(',')));
}

QString fillModeKey(FillMode mode)
{
    switch (mode) {
    case FillMode::Fit:
        return QStringLiteral("fit");
    case FillMode::Cover:
        return QStringLiteral("cover");
    case FillMode::Stretch:
        return QStringLiteral("stretch");
    case FillMode::Tile:
        return QStringLiteral("tile");
    }
    return QStringLiteral("cover");
}

FillMode fillModeFromKey(const QString &key, FillMode fallback)
{
    const QString k = key.trimmed().toLower();
    if (k == QLatin1String("fit"))
        return FillMode::Fit;
    if (k == QLatin1String("cover"))
        return FillMode::Cover;
    if (k == QLatin1String("stretch"))
        return FillMode::Stretch;
    if (k == QLatin1String("tile"))
        return FillMode::Tile;
    return fallback;
}

QString fillModeDisplayName(FillMode mode)
{
    switch (mode) {
    case FillMode::Fit:
        return QCoreApplication::translate("RenderEffects", "适应（完整显示）");
    case FillMode::Cover:
        return QCoreApplication::translate("RenderEffects", "填充（裁切铺满）");
    case FillMode::Stretch:
        return QCoreApplication::translate("RenderEffects", "拉伸（铺满）");
    case FillMode::Tile:
        return QCoreApplication::translate("RenderEffects", "平铺（仅图片）");
    }
    return QString();
}

namespace RenderEffectsStore {

RenderEffects loadEffects()
{
    IniManager *ini = IniManager::instance();
    RenderEffects e;
    e.brightness = ini->value("Effects/Brightness", 0).toInt();
    e.contrast = ini->value("Effects/Contrast", 0).toInt();
    e.saturation = ini->value("Effects/Saturation", 0).toInt();
    e.gamma = ini->value("Effects/Gamma", 0).toInt();
    e.sharpen = ini->value("Effects/Sharpen", 0).toInt();
    e.blur = ini->value("Effects/Blur", 0).toInt();
    e.dim = ini->value("Effects/Dim", 0).toInt();
    return normalizeRenderEffects(e);
}

void saveEffects(const RenderEffects &effects)
{
    const RenderEffects e = normalizeRenderEffects(effects);
    IniManager *ini = IniManager::instance();
    ini->setValue("Effects/Brightness", e.brightness);
    ini->setValue("Effects/Contrast", e.contrast);
    ini->setValue("Effects/Saturation", e.saturation);
    ini->setValue("Effects/Gamma", e.gamma);
    ini->setValue("Effects/Sharpen", e.sharpen);
    ini->setValue("Effects/Blur", e.blur);
    ini->setValue("Effects/Dim", e.dim);
    ini->sync();
}

FillMode loadFillMode()
{
    int raw = IniManager::instance()->value("Render/FillMode", DefaultFillMode).toInt();
    if (raw < 0 || raw > 3)
        raw = DefaultFillMode;
    return static_cast<FillMode>(raw);
}

void saveFillMode(FillMode mode)
{
    int raw = static_cast<int>(mode);
    if (raw < 0 || raw > 3)
        raw = DefaultFillMode;
    IniManager *ini = IniManager::instance();
    ini->setValue("Render/FillMode", raw);
    ini->sync();
}

} // namespace RenderEffectsStore
