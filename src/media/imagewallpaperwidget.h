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
#ifndef IMAGEWALLPAPERWIDGET_H
#define IMAGEWALLPAPERWIDGET_H

#include <QImage>
#include <QSize>
#include <QString>
#include <QWidget>

#include "runtime/rendereffects.h"

class QMovie;

/**
 * 静态图片与 GIF/动态 WebP 的 Qt 渲染控件（阶段二）：
 * - QPainter 按 FillGeometry 绘制（适应/裁切/拉伸/平铺）；
 * - ImageEffects 应用与 mpv 滤镜一致的画面效果；
 * - QMovie 播放 GIF/MNG/WebP 动画，可暂停/恢复/停止。
 */
class ImageWallpaperWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ImageWallpaperWidget(QWidget *parent = nullptr);
    ~ImageWallpaperWidget() override;

    /** 加载图片/动图；失败返回 false 并发出 loadFailed。 */
    bool setFile(const QString &path);
    void clear();
    QString filePath() const { return m_path; }

    void setRenderEffects(const RenderEffects &effects);
    void setFillMode(FillMode mode);
    RenderEffects renderEffects() const { return m_effects; }
    FillMode fillMode() const { return m_fillMode; }

    void play();
    void pause();
    void stop();

    bool hasContent() const { return !m_source.isNull(); }
    bool isAnimated() const;
    QSize contentSize() const { return m_source.size(); }

Q_SIGNALS:
    void loadFailed(const QString &path);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void releaseMovie();
    bool loadMovie(const QString &path);
    bool loadStatic(const QString &path);
    void onMovieFrameChanged();
    void ensureProcessed(const QSize &workSize);
    void resetCache();
    void handleLoaded(const QImage &image);

    QMovie *m_movie = nullptr;
    QString m_path;
    QImage m_source;
    QImage m_processed;
    RenderEffects m_effects;
    FillMode m_fillMode = FillMode::Cover;
    bool m_paused = true;

    bool m_processedValid = false;
    quint64 m_processedSourceKey = 0;
    QSize m_processedWorkSize;
    RenderEffects m_processedEffects;
};

#endif // IMAGEWALLPAPERWIDGET_H
