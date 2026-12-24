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
#ifndef RENDEREFFECTS_H
#define RENDEREFFECTS_H

#include <QString>

/** 壁纸画面的填充方式。 */
enum class FillMode {
    Fit = 0,      ///< 适应：完整显示，可能留边
    Cover = 1,    ///< 填充：铺满裁切（默认，与旧 panscan=1 行为一致）
    Stretch = 2,  ///< 拉伸：不保持比例铺满
    Tile = 3      ///< 平铺：按原始尺寸重复（仅图片）
};

/**
 * 画面效果设置：亮度/对比度/饱和度/伽马可正可负，锐化/模糊/暗化非负。
 * 中性值（全 0）表示不改画面。
 */
struct RenderEffects {
    int brightness = 0;
    int contrast = 0;
    int saturation = 0;
    int gamma = 0;
    int sharpen = 0;
    int blur = 0;
    int dim = 0;

    bool operator==(const RenderEffects &other) const
    {
        return brightness == other.brightness && contrast == other.contrast
                && saturation == other.saturation && gamma == other.gamma
                && sharpen == other.sharpen && blur == other.blur && dim == other.dim;
    }
    bool operator!=(const RenderEffects &other) const { return !(*this == other); }
};

/** 把所有字段钳制到合法范围。 */
RenderEffects normalizeRenderEffects(RenderEffects effects);
bool isNeutralEffects(const RenderEffects &effects);

/**
 * 生成 mpv 的 vf 属性字符串。
 * - 效果中性：只输出帧率限制（保持阶段一行为 `fps=N`），无帧率限制返回空串；
 * - 有效果：合成单条 `lavfi=[...]`，依次为 fps、eq、gblur、unsharp、drawbox。
 */
QString mpvVideoFilterString(const RenderEffects &effects, int fpsLimit);

QString fillModeKey(FillMode mode);
FillMode fillModeFromKey(const QString &key, FillMode fallback = FillMode::Cover);
QString fillModeDisplayName(FillMode mode);

/** 画面效果 / 填充模式配置读写（config.ini）。 */
namespace RenderEffectsStore {

constexpr int DefaultFillMode = 1;

RenderEffects loadEffects();
void saveEffects(const RenderEffects &effects);

FillMode loadFillMode();
void saveFillMode(FillMode mode);

} // namespace RenderEffectsStore

#endif // RENDEREFFECTS_H
