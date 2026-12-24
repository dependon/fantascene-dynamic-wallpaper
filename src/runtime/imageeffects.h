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
#ifndef IMAGEEFFECTS_H
#define IMAGEEFFECTS_H

#include "rendereffects.h"

#include <QImage>
#include <QRect>
#include <QSize>

/**
 * 图片/动图路径的像素效果处理，与 mpv 滤镜链参数语义保持一致：
 * 亮度 ±0.5、对比度 1±0.8、饱和度 0..2、伽马 0.2..2.0、模糊/锐化/暗化。
 */
namespace ImageEffects {

/** 对 ARGB32 图片应用效果；中性配置直接返回原图。 */
QImage apply(const QImage &source, const RenderEffects &effects);

} // namespace ImageEffects

/** 填充模式下的绘制几何（图片/Qt 控件用）。 */
namespace FillGeometry {

struct FillLayout {
    QRect target;    ///< 内容绘制矩形（可能超出画布，由绘制时裁剪）
    QSize tileSize;  ///< 平铺时单块尺寸（原始像素）
    bool tiled = false;

    bool operator==(const FillLayout &other) const
    {
        return target == other.target && tileSize == other.tileSize && tiled == other.tiled;
    }
};

FillLayout compute(FillMode mode, const QSize &content, const QSize &canvas);

} // namespace FillGeometry

#endif // IMAGEEFFECTS_H
