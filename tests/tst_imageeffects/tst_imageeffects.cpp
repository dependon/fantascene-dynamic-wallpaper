/*
 * tst_imageeffects - 图片像素效果处理与填充几何单测
 */
#include <QtTest>
#include <QImage>
#include "runtime/imageeffects.h"

class TstImageEffects : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void neutralAndNull();
    void brightnessAndDim();
    void saturationExtremes();
    void contrastSpread();
    void gammaDirection();
    void blurSpreadsImpulse();
    void sharpenIncreasesEdgeContrast();
    void alphaPreserved();
    void fillFitAndCover();
    void fillStretchTileAndDegenerate();
};

void TstImageEffects::neutralAndNull()
{
    QImage src(2, 2, QImage::Format_ARGB32);
    src.fill(qRgba(10, 20, 30, 255));
    const QImage out = ImageEffects::apply(src, RenderEffects());
    QCOMPARE(out.size(), src.size());
    QCOMPARE(QColor(out.pixel(0, 0)), QColor(10, 20, 30, 255));

    const QImage nullImage = ImageEffects::apply(QImage(), RenderEffects());
    QVERIFY(nullImage.isNull());
}

void TstImageEffects::brightnessAndDim()
{
    QImage src(2, 2, QImage::Format_ARGB32);
    src.fill(qRgb(100, 100, 100));

    RenderEffects bright;
    bright.brightness = 100;
    QImage out = ImageEffects::apply(src, bright);
    QVERIFY(qAbs(qRed(out.pixel(0, 0)) - 228) <= 1);
    QCOMPARE(qRed(out.pixel(0, 0)), qGreen(out.pixel(0, 0)));
    QCOMPARE(qGreen(out.pixel(0, 0)), qBlue(out.pixel(0, 0)));

    RenderEffects dark;
    dark.brightness = -100;
    out = ImageEffects::apply(src, dark);
    QVERIFY(qRed(out.pixel(0, 0)) < 100);

    RenderEffects dim;
    dim.dim = 50;
    out = ImageEffects::apply(src, dim);
    QCOMPARE(qRed(out.pixel(0, 0)), 50);
    QCOMPARE(qGreen(out.pixel(0, 0)), 50);

    RenderEffects fullDim;
    fullDim.dim = 100;
    out = ImageEffects::apply(src, fullDim);
    QCOMPARE(qRed(out.pixel(0, 0)), 0);
    QCOMPARE(qBlue(out.pixel(0, 0)), 0);
}

void TstImageEffects::saturationExtremes()
{
    QImage src(1, 1, QImage::Format_ARGB32);
    src.setPixel(0, 0, qRgb(200, 100, 50));

    RenderEffects gray;
    gray.saturation = -100;
    QImage out = ImageEffects::apply(src, gray);
    const QRgb g = out.pixel(0, 0);
    QCOMPARE(qRed(g), qGreen(g));
    QCOMPARE(qGreen(g), qBlue(g));
    QVERIFY(qAbs(qRed(g) - 124) <= 1);

    RenderEffects vivid;
    vivid.saturation = 100;
    out = ImageEffects::apply(src, vivid);
    const QRgb v = out.pixel(0, 0);
    QCOMPARE(qRed(v), 255);
    QCOMPARE(qBlue(v), 0);
    // 饱和度提升应拉大红蓝差距
    QVERIFY(qRed(v) - qBlue(v) > 200 - 50);
}

void TstImageEffects::contrastSpread()
{
    QImage src(2, 1, QImage::Format_ARGB32);
    src.setPixel(0, 0, qRgb(60, 60, 60));
    src.setPixel(1, 0, qRgb(200, 200, 200));

    const int baseline = qRed(src.pixel(1, 0)) - qRed(src.pixel(0, 0));

    RenderEffects low;
    low.contrast = -100;
    QImage out = ImageEffects::apply(src, low);
    const int lowDiff = qRed(out.pixel(1, 0)) - qRed(out.pixel(0, 0));
    QVERIFY(lowDiff < baseline);
    QCOMPARE(qRed(out.pixel(0, 0)), 114);
    QCOMPARE(qRed(out.pixel(1, 0)), 142);

    RenderEffects high;
    high.contrast = 100;
    out = ImageEffects::apply(src, high);
    const int highDiff = qRed(out.pixel(1, 0)) - qRed(out.pixel(0, 0));
    QVERIFY(highDiff > baseline);
    QCOMPARE(qRed(out.pixel(0, 0)), 6);
    QCOMPARE(qRed(out.pixel(1, 0)), 255);
}

void TstImageEffects::gammaDirection()
{
    QImage src(1, 1, QImage::Format_ARGB32);
    src.setPixel(0, 0, qRgb(128, 128, 128));

    RenderEffects up;
    up.gamma = 100;
    QImage out = ImageEffects::apply(src, up);
    QVERIFY(qRed(out.pixel(0, 0)) > 150);

    RenderEffects down;
    down.gamma = -100;
    out = ImageEffects::apply(src, down);
    QVERIFY(qRed(out.pixel(0, 0)) < 50);
}

void TstImageEffects::blurSpreadsImpulse()
{
    QImage src(5, 5, QImage::Format_ARGB32);
    src.fill(qRgb(0, 0, 0));
    src.setPixel(2, 2, qRgb(255, 255, 255));

    RenderEffects e;
    e.blur = 10;
    QImage out = ImageEffects::apply(src, e);
    QVERIFY(qRed(out.pixel(2, 2)) < 255);
    QVERIFY(qRed(out.pixel(2, 2)) > 0);
    QVERIFY(qRed(out.pixel(2, 1)) > 0);
    QVERIFY(qRed(out.pixel(1, 2)) > 0);
    QCOMPARE(qRed(out.pixel(0, 0)), 0);

    RenderEffects strong;
    strong.blur = 100;
    const QImage strongOut = ImageEffects::apply(src, strong);
    QVERIFY(qRed(strongOut.pixel(2, 2)) < 255);
    QVERIFY(qRed(strongOut.pixel(2, 2)) <= qRed(out.pixel(2, 2)));
}

void TstImageEffects::sharpenIncreasesEdgeContrast()
{
    QImage src(5, 5, QImage::Format_ARGB32);
    for (int y = 0; y < 5; ++y) {
        for (int x = 0; x < 5; ++x)
            src.setPixel(x, y, x < 2 ? qRgb(80, 80, 80) : qRgb(180, 180, 180));
    }

    RenderEffects e;
    e.sharpen = 100;
    const QImage out = ImageEffects::apply(src, e);
    QVERIFY(qRed(out.pixel(1, 2)) < 80);
    QVERIFY(qRed(out.pixel(2, 2)) > 180);
    // 远离边缘处（中间行第 4 列）不应被反相
    QVERIFY(qRed(out.pixel(4, 2)) >= 180);
}

void TstImageEffects::alphaPreserved()
{
    QImage src(3, 3, QImage::Format_ARGB32);
    src.fill(qRgba(120, 120, 120, 128));
    src.setPixel(1, 1, qRgba(255, 255, 255, 128));

    RenderEffects e;
    e.brightness = 50;
    e.blur = 20;
    e.sharpen = 20;
    e.dim = 30;
    const QImage out = ImageEffects::apply(src, e);
    QCOMPARE(out.format(), QImage::Format_ARGB32);
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 3; ++x)
            QCOMPARE(qAlpha(out.pixel(x, y)), 128);
    }
}

void TstImageEffects::fillFitAndCover()
{
    // 200x100 内容放入 100x100 画布
    const FillGeometry::FillLayout fit = FillGeometry::compute(FillMode::Fit, QSize(200, 100), QSize(100, 100));
    QVERIFY(!fit.tiled);
    QCOMPARE(fit.target, QRect(0, 25, 100, 50));

    const FillGeometry::FillLayout cover = FillGeometry::compute(FillMode::Cover, QSize(200, 100), QSize(100, 100));
    QVERIFY(!cover.tiled);
    QCOMPARE(cover.target, QRect(-50, 0, 200, 100));

    // 同宽高比：Fit 与 Cover 均铺满
    const FillGeometry::FillLayout fitSame = FillGeometry::compute(FillMode::Fit, QSize(160, 90), QSize(1920, 1080));
    QCOMPARE(fitSame.target, QRect(0, 0, 1920, 1080));
    const FillGeometry::FillLayout coverSame = FillGeometry::compute(FillMode::Cover, QSize(160, 90), QSize(1920, 1080));
    QCOMPARE(coverSame.target, QRect(0, 0, 1920, 1080));

    // Cover 四舍五入后不得小于画布，避免 1px 缝隙
    const FillGeometry::FillLayout noGap = FillGeometry::compute(FillMode::Cover, QSize(3, 2), QSize(100, 100));
    QVERIFY(noGap.target.width() >= 100);
    QVERIFY(noGap.target.height() >= 100);
    QVERIFY(noGap.target.left() <= 0);
    QVERIFY(noGap.target.top() <= 0);
}

void TstImageEffects::fillStretchTileAndDegenerate()
{
    const FillGeometry::FillLayout stretch = FillGeometry::compute(FillMode::Stretch, QSize(200, 100), QSize(100, 100));
    QVERIFY(!stretch.tiled);
    QCOMPARE(stretch.target, QRect(0, 0, 100, 100));

    const FillGeometry::FillLayout tile = FillGeometry::compute(FillMode::Tile, QSize(64, 48), QSize(100, 100));
    QVERIFY(tile.tiled);
    QCOMPARE(tile.target, QRect(0, 0, 100, 100));
    QCOMPARE(tile.tileSize, QSize(64, 48));

    // 空画布 → 空布局
    const FillGeometry::FillLayout emptyCanvas = FillGeometry::compute(FillMode::Cover, QSize(100, 100), QSize());
    QVERIFY(emptyCanvas.target.isEmpty());
    QVERIFY(!emptyCanvas.tiled);

    // 空内容 → 铺满画布，不平铺
    const FillGeometry::FillLayout emptyContent = FillGeometry::compute(FillMode::Tile, QSize(), QSize(100, 100));
    QCOMPARE(emptyContent.target, QRect(0, 0, 100, 100));
    QVERIFY(!emptyContent.tiled);
}

QTEST_MAIN(TstImageEffects)
#include "tst_imageeffects.moc"
