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
#ifndef TRANSITIONS_H
#define TRANSITIONS_H

#include <QString>

/** 壁纸切换（手动切换与轮播换图）的转场方式。 */
enum class TransitionType {
    Disabled = 0,      ///< 直接切换
    Crossfade = 1, ///< 旧画面淡出露出新画面
    FadeBlack = 2  ///< 旧画面经黑场过渡到新画面
};

struct TransitionSettings {
    TransitionType type = TransitionType::Crossfade;
    int durationMs = 300;
};

TransitionSettings normalizeTransitionSettings(TransitionSettings settings);

QString transitionTypeKey(TransitionType type);
TransitionType transitionTypeFromKey(const QString &key, TransitionType fallback = TransitionType::Crossfade);
QString transitionTypeDisplayName(TransitionType type);

/** 配置键：Transition/Type（0/1/2）、Transition/DurationMs（100..2000）。 */
namespace TransitionStore {

TransitionSettings load();
void save(const TransitionSettings &settings);

} // namespace TransitionStore

#endif // TRANSITIONS_H
