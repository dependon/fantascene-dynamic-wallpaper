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
#include <QtTest>
#include <QByteArray>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QWidget>

#include "ini/inimanager.h"
#include "media/imagewallpaperwidget.h"
#include "media/transitionoverlay.h"
#include "runtime/rendereffects.h"
#include "runtime/transitions.h"

namespace {

QString writeSolidPng(const QTemporaryDir &dir, const QString &name,
                      int w, int h, const QColor &color)
{
    QImage image(w, h, QImage::Format_ARGB32);
    image.fill(color);
    const QString path = dir.filePath(name);
    if (!image.save(path, "PNG"))
        return QString();
    return path;
}

/** 2×1：左红右蓝，用于填充模式几何断言 */
QString writeRedBluePng(const QTemporaryDir &dir, const QString &name)
{
    QImage image(2, 1, QImage::Format_ARGB32);
    image.setPixel(0, 0, qRgba(255, 0, 0, 255));
    image.setPixel(1, 0, qRgba(0, 0, 255, 255));
    const QString path = dir.filePath(name);
    if (!image.save(path, "PNG"))
        return QString();
    return path;
}

bool writeGif(const QTemporaryDir &dir, const QString &name, QString *error)
{
    static const char kBase64[] =
            "R0lGODlhBAAEAIEAAP8AAAAAAAAAAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQACgAAACwAAAAABAAEAAAICQABCBxIsCCAgAAh"
            "+QQBCgABACwAAAAABAAEAIEAAP8AAAAAAAAAAAAICQABCBxIsCCAgAA7";
    const QByteArray bytes = QByteArray::fromBase64(QByteArray(kBase64));
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
        if (error)
            *error = QStringLiteral("cannot write gif");
        return false;
    }
    file.close();
    return true;
}

QImage renderWidget(QWidget &widget)
{
    QImage out(widget.size(), QImage::Format_ARGB32);
    out.fill(Qt::transparent);
    widget.render(&out);
    return out;
}

} // namespace

class TstImageWallpaper : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void loadsStaticImageAndEmitsLoadFailed();
    void gifMovieControls();
    void renderEffectsAppliedInPaint();
    void fillModesDrawExpectedRegions();
    void transitionOverlayImmediateCases();
    void transitionOverlayCrossfade();
    void transitionOverlayFadeBlack();
    void transitionOverlayCancelAndRestart();
    void transitionOverlayLevelClamp();
};

void TstImageWallpaper::init()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();
}

void TstImageWallpaper::loadsStaticImageAndEmitsLoadFailed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString png = writeSolidPng(dir, QStringLiteral("solid.png"), 4, 4, Qt::red);
    QVERIFY(!png.isEmpty());

    ImageWallpaperWidget widget;
    QSignalSpy failedSpy(&widget, &ImageWallpaperWidget::loadFailed);

    QVERIFY(widget.setFile(png));
    QVERIFY(widget.hasContent());
    QCOMPARE(widget.contentSize(), QSize(4, 4));
    QCOMPARE(widget.filePath(), png);
    QVERIFY(!widget.isAnimated());
    QCOMPARE(failedSpy.count(), 0);

    // 不存在的文件 → false + loadFailed(path)
    const QString missing = dir.filePath(QStringLiteral("missing.png"));
    QVERIFY(!widget.setFile(missing));
    QVERIFY(!widget.hasContent());
    QVERIFY(widget.filePath().isEmpty());
    QCOMPARE(failedSpy.count(), 1);
    QCOMPARE(failedSpy.at(0).at(0).toString(), missing);

    // 非图片文件 → false + loadFailed
    const QString textPath = dir.filePath(QStringLiteral("notes.txt"));
    QFile textFile(textPath);
    QVERIFY(textFile.open(QIODevice::WriteOnly));
    textFile.write("not an image");
    textFile.close();
    QVERIFY(!widget.setFile(textPath));
    QVERIFY(!widget.hasContent());
    QCOMPARE(failedSpy.count(), 2);

    // 重新加载成功后可清除
    QVERIFY(widget.setFile(png));
    widget.clear();
    QVERIFY(!widget.hasContent());
    QVERIFY(widget.filePath().isEmpty());
}

void TstImageWallpaper::gifMovieControls()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString error;
    QVERIFY2(writeGif(dir, QStringLiteral("anim.gif"), &error), qPrintable(error));
    const QString gif = dir.filePath(QStringLiteral("anim.gif"));

    ImageWallpaperWidget widget;
    QVERIFY(widget.setFile(gif));
    QVERIFY(widget.hasContent());
    QCOMPARE(widget.contentSize(), QSize(4, 4));
    QVERIFY(widget.isAnimated());

    widget.play();
    widget.pause();
    widget.stop();
    QVERIFY(widget.hasContent());
    QVERIFY(widget.isAnimated());

    // 再次播放与停止不崩溃，停止后回到首帧内容
    widget.play();
    widget.stop();
    QVERIFY(widget.hasContent());

    widget.clear();
    QVERIFY(!widget.hasContent());
    QVERIFY(!widget.isAnimated());
}

void TstImageWallpaper::renderEffectsAppliedInPaint()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString png = writeSolidPng(dir, QStringLiteral("gray.png"), 4, 4, QColor(128, 128, 128));
    QVERIFY(!png.isEmpty());

    ImageWallpaperWidget widget;
    widget.resize(4, 4);
    QVERIFY(widget.setFile(png));

    QImage neutral = renderWidget(widget);
    QCOMPARE(neutral.size(), QSize(4, 4));
    const QRgb base = neutral.pixel(1, 1);
    QVERIFY(qAbs(qRed(base) - 128) <= 2);
    QVERIFY(qAbs(qGreen(base) - 128) <= 2);
    QVERIFY(qAbs(qBlue(base) - 128) <= 2);

    // dim=100 → 全黑
    RenderEffects dimmed;
    dimmed.dim = 100;
    widget.setRenderEffects(dimmed);
    QCOMPARE(widget.renderEffects().dim, 100);
    const QImage black = renderWidget(widget);
    const QRgb darkPixel = black.pixel(2, 2);
    QVERIFY(qRed(darkPixel) <= 2);
    QVERIFY(qGreen(darkPixel) <= 2);
    QVERIFY(qBlue(darkPixel) <= 2);

    // brightness=50 → 约 128 + 127.5 = 255 附近，明显变亮
    RenderEffects bright;
    bright.brightness = 50;
    widget.setRenderEffects(bright);
    const QImage lit = renderWidget(widget);
    const QRgb litPixel = lit.pixel(1, 1);
    QVERIFY(qRed(litPixel) > 180);
    QVERIFY(qGreen(litPixel) > 180);
    QVERIFY(qBlue(litPixel) > 180);

    // 恢复中性
    widget.setRenderEffects(RenderEffects());
    const QImage restored = renderWidget(widget);
    const QRgb restoredPixel = restored.pixel(1, 1);
    QVERIFY(qAbs(qRed(restoredPixel) - 128) <= 2);
}

void TstImageWallpaper::fillModesDrawExpectedRegions()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString png = writeRedBluePng(dir, QStringLiteral("redblue.png"));
    QVERIFY(!png.isEmpty());

    ImageWallpaperWidget widget;
    widget.resize(4, 4);
    QVERIFY(widget.setFile(png));

    // Cover：裁切铺满，左侧红、右侧蓝
    widget.setFillMode(FillMode::Cover);
    QCOMPARE(widget.fillMode(), FillMode::Cover);
    const QImage cover = renderWidget(widget);
    const QRgb coverLeft = cover.pixel(0, 2);
    const QRgb coverRight = cover.pixel(3, 2);
    QVERIFY(qRed(coverLeft) > 200 && qBlue(coverLeft) < 60);
    QVERIFY(qBlue(coverRight) > 200 && qRed(coverRight) < 60);

    // Fit：上下留黑边，画面高 2 行
    widget.setFillMode(FillMode::Fit);
    const QImage fit = renderWidget(widget);
    QVERIFY(qRed(fit.pixel(0, 0)) <= 20 && qBlue(fit.pixel(0, 0)) <= 20);
    QVERIFY(qRed(fit.pixel(0, 1)) > 200);
    QVERIFY(qBlue(fit.pixel(3, 1)) > 200);
    QVERIFY(qRed(fit.pixel(0, 3)) <= 20);

    // Stretch：铺满且左右渐变
    widget.setFillMode(FillMode::Stretch);
    const QImage stretch = renderWidget(widget);
    QVERIFY(qRed(stretch.pixel(0, 0)) > 200 && qBlue(stretch.pixel(0, 0)) < 60);
    QVERIFY(qBlue(stretch.pixel(3, 3)) > 200 && qRed(stretch.pixel(3, 3)) < 60);
    QVERIFY(qRed(stretch.pixel(0, 3)) > 200);

    // Tile：2×1 图元按原尺寸平铺
    widget.setFillMode(FillMode::Tile);
    const QImage tile = renderWidget(widget);
    QVERIFY(qRed(tile.pixel(0, 0)) > 200);
    QVERIFY(qBlue(tile.pixel(1, 0)) > 200);
    QVERIFY(qRed(tile.pixel(2, 0)) > 200);
    QVERIFY(qBlue(tile.pixel(3, 1)) > 200);
    QVERIFY(qRed(tile.pixel(0, 3)) > 200);

    // 空图：只绘制黑底
    ImageWallpaperWidget empty;
    empty.resize(4, 4);
    const QImage blank = renderWidget(empty);
    QVERIFY(qRed(blank.pixel(1, 1)) <= 2 && qGreen(blank.pixel(1, 1)) <= 2
            && qBlue(blank.pixel(1, 1)) <= 2);
    QVERIFY(!empty.hasContent());
}

void TstImageWallpaper::transitionOverlayImmediateCases()
{
    QWidget parent;
    parent.resize(120, 80);
    TransitionOverlay overlay(&parent);
    QSignalSpy finishedSpy(&overlay, &TransitionOverlay::finished);

    int switches = 0;
    auto switchFn = [&switches]() { ++switches; };

    // None：立即切换并发 finished
    TransitionSettings none;
    none.type = TransitionType::Disabled;
    overlay.start(none, QPixmap(120, 80), switchFn);
    QCOMPARE(switches, 1);
    QCOMPARE(finishedSpy.count(), 1);
    QVERIFY(!overlay.isRunning());
    QVERIFY(overlay.isHidden());

    // 空快照 + Crossfade：立即切换并发 finished
    TransitionSettings cross;
    cross.type = TransitionType::Crossfade;
    cross.durationMs = 300;
    overlay.start(cross, QPixmap(), switchFn);
    QCOMPARE(switches, 2);
    QCOMPARE(finishedSpy.count(), 2);
    QVERIFY(!overlay.isRunning());

    // 时长为 0：立即切换并发 finished
    TransitionSettings zero = cross;
    zero.durationMs = 0;
    QPixmap old(120, 80);
    old.fill(Qt::red);
    overlay.start(zero, old, switchFn);
    QCOMPARE(switches, 3);
    QCOMPARE(finishedSpy.count(), 3);
    QVERIFY(!overlay.isRunning());
    QVERIFY(overlay.isHidden());
}

void TstImageWallpaper::transitionOverlayCrossfade()
{
    QWidget parent;
    parent.resize(120, 80);
    TransitionOverlay overlay(&parent);
    QSignalSpy finishedSpy(&overlay, &TransitionOverlay::finished);

    QPixmap old(120, 80);
    old.fill(Qt::red);
    int switches = 0;
    TransitionSettings settings;
    settings.type = TransitionType::Crossfade;
    settings.durationMs = 60;

    overlay.start(settings, old, [&switches]() { ++switches; });
    QCOMPARE(switches, 1);
    QVERIFY(overlay.isRunning());
    QVERIFY(!overlay.isHidden());
    QVERIFY(qAbs(overlay.level() - 1.0) < 0.001);

    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 2000);
    QCOMPARE(switches, 1);
    QVERIFY(!overlay.isRunning());
    QVERIFY(overlay.isHidden());
    QVERIFY(qAbs(overlay.level() - 0.0) < 0.001);
}

void TstImageWallpaper::transitionOverlayFadeBlack()
{
    QWidget parent;
    parent.resize(120, 80);
    TransitionOverlay overlay(&parent);
    QSignalSpy finishedSpy(&overlay, &TransitionOverlay::finished);

    QPixmap old(120, 80);
    old.fill(Qt::red);
    int switches = 0;
    TransitionSettings settings;
    settings.type = TransitionType::FadeBlack;
    settings.durationMs = 80;

    overlay.start(settings, old, [&switches]() { ++switches; });
    // 先盖黑，此时尚未切换底层内容
    QCOMPARE(switches, 0);
    QVERIFY(overlay.isRunning());
    QVERIFY(!overlay.isHidden());

    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 2000);
    QCOMPARE(switches, 1);
    QVERIFY(!overlay.isRunning());
    QVERIFY(overlay.isHidden());
    QVERIFY(qAbs(overlay.level() - 0.0) < 0.001);
}

void TstImageWallpaper::transitionOverlayCancelAndRestart()
{
    QWidget parent;
    parent.resize(120, 80);
    TransitionOverlay overlay(&parent);
    QSignalSpy finishedSpy(&overlay, &TransitionOverlay::finished);

    QPixmap old(120, 80);
    old.fill(Qt::red);

    // 取消 FadeBlack：底层切换尚未发生时不调用、不发 finished
    int oldSwitches = 0;
    TransitionSettings black;
    black.type = TransitionType::FadeBlack;
    black.durationMs = 5000;
    overlay.start(black, old, [&oldSwitches]() { ++oldSwitches; });
    QCOMPARE(oldSwitches, 0);
    overlay.cancel();
    QVERIFY(!overlay.isRunning());
    QVERIFY(overlay.isHidden());
    QTest::qWait(90);
    QCOMPARE(oldSwitches, 0);
    QCOMPARE(finishedSpy.count(), 0);

    // 进行中的 FadeBlack 被新的 Crossfade 打断：旧回调永不执行，新转场正常完成
    int slowSwitches = 0;
    overlay.start(black, old, [&slowSwitches]() { ++slowSwitches; });
    int fastSwitches = 0;
    TransitionSettings cross;
    cross.type = TransitionType::Crossfade;
    cross.durationMs = 50;
    overlay.start(cross, old, [&fastSwitches]() { ++fastSwitches; });
    QCOMPARE(slowSwitches, 0);
    QCOMPARE(fastSwitches, 1);

    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 2000);
    QTest::qWait(80);
    QCOMPARE(slowSwitches, 0);
    QCOMPARE(fastSwitches, 1);
    QCOMPARE(finishedSpy.count(), 1);
    QVERIFY(!overlay.isRunning());
}

void TstImageWallpaper::transitionOverlayLevelClamp()
{
    TransitionOverlay overlay;
    overlay.setLevel(2.0);
    QCOMPARE(overlay.level(), 1.0);
    overlay.setLevel(-0.5);
    QCOMPARE(overlay.level(), 0.0);
    overlay.setLevel(0.25);
    QCOMPARE(overlay.level(), 0.25);
}

QTEST_MAIN(TstImageWallpaper)
#include "tst_imagewallpaper.moc"
