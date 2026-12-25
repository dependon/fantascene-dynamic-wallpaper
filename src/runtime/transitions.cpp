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
#include "transitions.h"
#include "../ini/inimanager.h"

#include <QCoreApplication>
#include <QtGlobal>

TransitionSettings normalizeTransitionSettings(TransitionSettings settings)
{
    int type = static_cast<int>(settings.type);
    if (type < 0 || type > 2)
        settings.type = TransitionType::Crossfade;
    settings.durationMs = qBound(100, settings.durationMs, 2000);
    return settings;
}

QString transitionTypeKey(TransitionType type)
{
    switch (type) {
    case TransitionType::Disabled:
        return QStringLiteral("none");
    case TransitionType::Crossfade:
        return QStringLiteral("crossfade");
    case TransitionType::FadeBlack:
        return QStringLiteral("fade_black");
    }
    return QStringLiteral("crossfade");
}

TransitionType transitionTypeFromKey(const QString &key, TransitionType fallback)
{
    const QString k = key.trimmed().toLower();
    if (k == QLatin1String("none"))
        return TransitionType::Disabled;
    if (k == QLatin1String("crossfade"))
        return TransitionType::Crossfade;
    if (k == QLatin1String("fade_black") || k == QLatin1String("fadeblack"))
        return TransitionType::FadeBlack;
    return fallback;
}

QString transitionTypeDisplayName(TransitionType type)
{
    switch (type) {
    case TransitionType::Disabled:
        return QCoreApplication::translate("Transitions", "不启用");
    case TransitionType::Crossfade:
        return QCoreApplication::translate("Transitions", "淡入淡出");
    case TransitionType::FadeBlack:
        return QCoreApplication::translate("Transitions", "经黑场过渡");
    }
    return QString();
}

namespace TransitionStore {

TransitionSettings load()
{
    IniManager *ini = IniManager::instance();
    TransitionSettings s;
    int type = ini->value("Transition/Type", static_cast<int>(TransitionType::Crossfade)).toInt();
    if (type < 0 || type > 2)
        type = static_cast<int>(TransitionType::Crossfade);
    s.type = static_cast<TransitionType>(type);
    s.durationMs = ini->value("Transition/DurationMs", 300).toInt();
    return normalizeTransitionSettings(s);
}

void save(const TransitionSettings &settings)
{
    const TransitionSettings s = normalizeTransitionSettings(settings);
    IniManager *ini = IniManager::instance();
    ini->setValue("Transition/Type", static_cast<int>(s.type));
    ini->setValue("Transition/DurationMs", s.durationMs);
    ini->sync();
}

} // namespace TransitionStore
