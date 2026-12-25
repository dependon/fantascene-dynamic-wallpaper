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
#include "imagewallpaperwidget.h"
#include "runtime/imageeffects.h"

#include <QFileInfo>
#include <QImageReader>
#include <QMovie>
#include <QPainter>
#include <QPixmap>

ImageWallpaperWidget::ImageWallpaperWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("imageWallpaperWidget"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_effects = RenderEffectsStore::loadEffects();
    m_fillMode = RenderEffectsStore::loadFillMode();
}

ImageWallpaperWidget::~ImageWallpaperWidget()
{
    releaseMovie();
}

bool ImageWallpaperWidget::setFile(const QString &path)
{
    releaseMovie();
    m_source = QImage();
    resetCache();
    m_paused = true;
    m_path = path;

    const QString suffix = QFileInfo(path).suffix().toLower();
    const bool tryMovie = suffix == QLatin1String("gif") || suffix == QLatin1String("mng")
            || suffix == QLatin1String("webp");

    bool ok = false;
    if (tryMovie)
        ok = loadMovie(path);
    if (!ok)
        ok = loadStatic(path);
    if (!ok) {
        m_path.clear();
        m_source = QImage();
        resetCache();
        Q_EMIT loadFailed(path);
        return false;
    }
    return true;
}

void ImageWallpaperWidget::clear()
{
    releaseMovie();
    m_source = QImage();
    m_path.clear();
    resetCache();
    update();
}

void ImageWallpaperWidget::releaseMovie()
{
    if (!m_movie)
        return;
    m_movie->disconnect(this);
    m_movie->stop();
    delete m_movie;
    m_movie = nullptr;
}

bool ImageWallpaperWidget::loadMovie(const QString &path)
{
    auto *movie = new QMovie(path, QByteArray(), this);
    if (!movie->isValid() || movie->frameCount() <= 0) {
        delete movie;
        return false;
    }
    movie->setCacheMode(QMovie::CacheNone);
    movie->setPaused(true);
    if (!movie->jumpToFrame(0) && movie->currentImage().isNull()) {
        delete movie;
        return false;
    }
    QImage first = movie->currentImage();
    if (first.isNull()) {
        delete movie;
        return false;
    }
    m_movie = movie;
    connect(m_movie, &QMovie::frameChanged, this, &ImageWallpaperWidget::onMovieFrameChanged);
    handleLoaded(first);
    return true;
}

bool ImageWallpaperWidget::loadStatic(const QString &path)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QImage image = reader.read();
    if (image.isNull())
        return false;
    handleLoaded(image);
    return true;
}

void ImageWallpaperWidget::handleLoaded(const QImage &image)
{
    m_source = image;
    resetCache();
    update();
}

void ImageWallpaperWidget::onMovieFrameChanged()
{
    if (!m_movie)
        return;
    const QImage frame = m_movie->currentImage();
    if (frame.isNull())
        return;
    m_source = frame;
    resetCache();
    update();
}

void ImageWallpaperWidget::setRenderEffects(const RenderEffects &effects)
{
    const RenderEffects normalized = normalizeRenderEffects(effects);
    if (normalized == m_effects)
        return;
    m_effects = normalized;
    resetCache();
    update();
}

void ImageWallpaperWidget::setFillMode(FillMode mode)
{
    if (m_fillMode == mode)
        return;
    m_fillMode = mode;
    update();
}

void ImageWallpaperWidget::play()
{
    m_paused = false;
    if (!m_movie)
        return;
    m_movie->setPaused(false);
    if (m_movie->state() == QMovie::NotRunning)
        m_movie->start();
    update();
}

void ImageWallpaperWidget::pause()
{
    m_paused = true;
    if (m_movie)
        m_movie->setPaused(true);
    update();
}

void ImageWallpaperWidget::stop()
{
    m_paused = true;
    if (!m_movie)
        return;
    m_movie->stop();
    m_movie->setPaused(true);
    if (m_movie->jumpToFrame(0))
        onMovieFrameChanged();
    update();
}

bool ImageWallpaperWidget::isAnimated() const
{
    return m_movie && m_movie->frameCount() > 1;
}

void ImageWallpaperWidget::resetCache()
{
    m_processedValid = false;
    m_processed = QImage();
    m_processedSourceKey = 0;
    m_processedWorkSize = QSize();
}

void ImageWallpaperWidget::ensureProcessed(const QSize &workSize)
{
    if (m_source.isNull() || !workSize.isValid() || workSize.isEmpty())
        return;
    const quint64 sourceKey = m_source.cacheKey();
    if (m_processedValid && m_processedSourceKey == sourceKey
            && m_processedWorkSize == workSize && m_processedEffects == m_effects) {
        return;
    }
    QImage work = m_source;
    if (work.size() != workSize) {
        work = work.scaled(workSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    m_processed = ImageEffects::apply(work, m_effects);
    m_processedSourceKey = sourceKey;
    m_processedWorkSize = workSize;
    m_processedEffects = m_effects;
    m_processedValid = true;
}

void ImageWallpaperWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), Qt::black);
    if (m_source.isNull() || size().isEmpty())
        return;
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const FillGeometry::FillLayout layout =
            FillGeometry::compute(m_fillMode, m_source.size(), size());
    if (layout.tiled) {
        ensureProcessed(m_source.size());
        if (m_processed.isNull())
            return;
        const QPixmap tile = QPixmap::fromImage(m_processed);
        if (layout.tileSize.isEmpty())
            return;
        painter.drawTiledPixmap(rect(), tile, QPoint(0, 0));
        return;
    }
    ensureProcessed(layout.target.size());
    if (m_processed.isNull())
        return;
    painter.drawImage(layout.target, m_processed);
}
