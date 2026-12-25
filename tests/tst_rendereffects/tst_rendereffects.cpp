/*
 * tst_rendereffects - 画面效果 / 填充模式 / 转场 纯逻辑与配置单测
 */
#include <QtTest>
#include "runtime/rendereffects.h"
#include "runtime/transitions.h"
#include "ini/inimanager.h"

class TstRenderEffects : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void normalizeAndNeutral();
    void fpsOnlyKeepsLegacyFilter();
    void fullFilterChainBuildsLavfi();
    void partialFiltersOmitNeutral();
    void filterClampsExtremeValues();
    void fillModeKeysAndNames();
    void effectsStoreRoundTripAndClamp();
    void fillModeStoreDefaultsAndFallback();
    void transitionNormalizeAndKeys();
    void transitionStoreRoundTrip();
};

void TstRenderEffects::init()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();
}

void TstRenderEffects::normalizeAndNeutral()
{
    RenderEffects e;
    QVERIFY(isNeutralEffects(e));

    e.brightness = 999;
    e.contrast = -999;
    e.saturation = 101;
    e.gamma = -101;
    e.sharpen = -5;
    e.blur = 500;
    e.dim = -1;
    const RenderEffects n = normalizeRenderEffects(e);
    QCOMPARE(n.brightness, 100);
    QCOMPARE(n.contrast, -100);
    QCOMPARE(n.saturation, 100);
    QCOMPARE(n.gamma, -100);
    QCOMPARE(n.sharpen, 0);
    QCOMPARE(n.blur, 100);
    QCOMPARE(n.dim, 0);
    QVERIFY(!isNeutralEffects(n));

    RenderEffects onlySharpen;
    onlySharpen.sharpen = 1;
    QVERIFY(!isNeutralEffects(onlySharpen));
    QVERIFY(onlySharpen != RenderEffects());
    QVERIFY(RenderEffects() == RenderEffects());
}

void TstRenderEffects::fpsOnlyKeepsLegacyFilter()
{
    QCOMPARE(mpvVideoFilterString(RenderEffects(), 0), QString());
    QCOMPARE(mpvVideoFilterString(RenderEffects(), 30), QStringLiteral("fps=30"));
    QCOMPARE(mpvVideoFilterString(RenderEffects(), 15), QStringLiteral("fps=15"));
    // 负帧率视为取消
    QCOMPARE(mpvVideoFilterString(RenderEffects(), -3), QString());
}

void TstRenderEffects::fullFilterChainBuildsLavfi()
{
    RenderEffects e;
    e.brightness = 50;
    e.contrast = 50;
    e.saturation = -50;
    e.gamma = 100;
    e.blur = 50;
    e.sharpen = 50;
    e.dim = 25;
    const QString expected = QStringLiteral(
                "lavfi=[fps=30,eq=brightness=0.250:contrast=1.400:saturation=0.500:gamma=2.000,"
                "gblur=sigma=6.00,unsharp=5:5:0.75,"
                "drawbox=x=0:y=0:w=iw:h=ih:color=black@0.250:t=fill]");
    QCOMPARE(mpvVideoFilterString(e, 30), expected);

    // 无帧率限制时 lavfi 内不带 fps
    const QString noFps = mpvVideoFilterString(e, 0);
    QVERIFY(noFps.startsWith(QStringLiteral("lavfi=[eq=")));
    QVERIFY(!noFps.contains(QStringLiteral("fps=")));
}

void TstRenderEffects::partialFiltersOmitNeutral()
{
    RenderEffects blur;
    blur.blur = 100;
    QCOMPARE(mpvVideoFilterString(blur, 0), QStringLiteral("lavfi=[gblur=sigma=12.00]"));
    QCOMPARE(mpvVideoFilterString(blur, 24),
             QStringLiteral("lavfi=[fps=24,gblur=sigma=12.00]"));

    RenderEffects dim;
    dim.dim = 100;
    QCOMPARE(mpvVideoFilterString(dim, 0),
             QStringLiteral("lavfi=[drawbox=x=0:y=0:w=iw:h=ih:color=black@1.000:t=fill]"));

    RenderEffects sharpen;
    sharpen.sharpen = 20;
    QCOMPARE(mpvVideoFilterString(sharpen, 0), QStringLiteral("lavfi=[unsharp=5:5:0.30]"));

    RenderEffects sat;
    sat.saturation = -100;
    QCOMPARE(mpvVideoFilterString(sat, 0),
             QStringLiteral("lavfi=[eq=brightness=0.000:contrast=1.000:saturation=0.000:gamma=1.000]"));
    RenderEffects contrast;
    contrast.contrast = 100;
    QCOMPARE(mpvVideoFilterString(contrast, 0),
             QStringLiteral("lavfi=[eq=brightness=0.000:contrast=1.800:saturation=1.000:gamma=1.000]"));
}

void TstRenderEffects::filterClampsExtremeValues()
{
    RenderEffects e;
    e.contrast = -1000;
    e.gamma = -1000;
    const QString s = mpvVideoFilterString(e, 0);
    QCOMPARE(s, QStringLiteral("lavfi=[eq=brightness=0.000:contrast=0.200:saturation=1.000:gamma=0.200]"));

    RenderEffects b;
    b.brightness = 1000;
    b.gamma = 1000;
    QCOMPARE(mpvVideoFilterString(b, 0),
             QStringLiteral("lavfi=[eq=brightness=0.500:contrast=1.000:saturation=1.000:gamma=2.000]"));

    // 用规范化后的值判断中性：越界到 0 的字段仍属中性
    RenderEffects zero;
    zero.brightness = 0;
    zero.dim = -100;
    QVERIFY(isNeutralEffects(zero));
    QCOMPARE(mpvVideoFilterString(zero, 0), QString());
}

void TstRenderEffects::fillModeKeysAndNames()
{
    QCOMPARE(fillModeKey(FillMode::Fit), QStringLiteral("fit"));
    QCOMPARE(fillModeKey(FillMode::Cover), QStringLiteral("cover"));
    QCOMPARE(fillModeKey(FillMode::Stretch), QStringLiteral("stretch"));
    QCOMPARE(fillModeKey(FillMode::Tile), QStringLiteral("tile"));

    QCOMPARE(fillModeFromKey(QStringLiteral("fit")), FillMode::Fit);
    QCOMPARE(fillModeFromKey(QStringLiteral(" COVER ")), FillMode::Cover);
    QCOMPARE(fillModeFromKey(QStringLiteral("stretch")), FillMode::Stretch);
    QCOMPARE(fillModeFromKey(QStringLiteral("tile")), FillMode::Tile);
    QCOMPARE(fillModeFromKey(QStringLiteral("unknown")), FillMode::Cover);
    QCOMPARE(fillModeFromKey(QStringLiteral("unknown"), FillMode::Fit), FillMode::Fit);

    const QList<FillMode> modes = {FillMode::Fit, FillMode::Cover, FillMode::Stretch, FillMode::Tile};
    for (FillMode m : modes)
        QVERIFY(!fillModeDisplayName(m).isEmpty());
}

void TstRenderEffects::effectsStoreRoundTripAndClamp()
{
    const RenderEffects defaults = RenderEffectsStore::loadEffects();
    QVERIFY(isNeutralEffects(defaults));

    RenderEffects e;
    e.brightness = 35;
    e.contrast = -20;
    e.saturation = 60;
    e.gamma = -10;
    e.sharpen = 45;
    e.blur = 15;
    e.dim = 25;
    RenderEffectsStore::saveEffects(e);
    QCOMPARE(RenderEffectsStore::loadEffects(), e);

    // 直接写入越界值，读取时应被钳制
    IniManager *ini = IniManager::instance();
    ini->setValue("Effects/Brightness", 500);
    ini->setValue("Effects/Contrast", -500);
    ini->setValue("Effects/Sharpen", 999);
    ini->setValue("Effects/Blur", -30);
    ini->setValue("Effects/Dim", 101);
    const RenderEffects loaded = RenderEffectsStore::loadEffects();
    QCOMPARE(loaded.brightness, 100);
    QCOMPARE(loaded.contrast, -100);
    QCOMPARE(loaded.sharpen, 100);
    QCOMPARE(loaded.blur, 0);
    QCOMPARE(loaded.dim, 100);

    // 保存越界值亦应钳制
    RenderEffectsStore::saveEffects(loaded);
    QCOMPARE(ini->value("Effects/Brightness").toInt(), 100);
    QCOMPARE(ini->value("Effects/Blur").toInt(), 0);
}

void TstRenderEffects::fillModeStoreDefaultsAndFallback()
{
    QCOMPARE(RenderEffectsStore::loadFillMode(), FillMode::Cover);

    RenderEffectsStore::saveFillMode(FillMode::Fit);
    QCOMPARE(RenderEffectsStore::loadFillMode(), FillMode::Fit);

    RenderEffectsStore::saveFillMode(FillMode::Tile);
    QCOMPARE(RenderEffectsStore::loadFillMode(), FillMode::Tile);
    QCOMPARE(IniManager::instance()->value("Render/FillMode").toInt(), 3);

    IniManager::instance()->setValue("Render/FillMode", 9);
    QCOMPARE(RenderEffectsStore::loadFillMode(), FillMode::Cover);
    IniManager::instance()->setValue("Render/FillMode", -2);
    QCOMPARE(RenderEffectsStore::loadFillMode(), FillMode::Cover);
}

void TstRenderEffects::transitionNormalizeAndKeys()
{
    TransitionSettings s;
    QCOMPARE(s.type, TransitionType::Crossfade);
    QCOMPARE(s.durationMs, 300);

    s.durationMs = 10;
    s.type = static_cast<TransitionType>(9);
    const TransitionSettings n = normalizeTransitionSettings(s);
    QCOMPARE(n.type, TransitionType::Crossfade);
    QCOMPARE(n.durationMs, 100);

    TransitionSettings longOne;
    longOne.durationMs = 99999;
    QCOMPARE(normalizeTransitionSettings(longOne).durationMs, 2000);

    QCOMPARE(transitionTypeKey(TransitionType::Disabled), QStringLiteral("none"));
    QCOMPARE(transitionTypeKey(TransitionType::Crossfade), QStringLiteral("crossfade"));
    QCOMPARE(transitionTypeKey(TransitionType::FadeBlack), QStringLiteral("fade_black"));
    QCOMPARE(transitionTypeFromKey(QStringLiteral("none")), TransitionType::Disabled);
    QCOMPARE(transitionTypeFromKey(QStringLiteral("fade_black")), TransitionType::FadeBlack);
    QCOMPARE(transitionTypeFromKey(QStringLiteral("fadeblack")), TransitionType::FadeBlack);
    QCOMPARE(transitionTypeFromKey(QStringLiteral("bogus")), TransitionType::Crossfade);
    QCOMPARE(transitionTypeFromKey(QStringLiteral("bogus"), TransitionType::Disabled), TransitionType::Disabled);
    QVERIFY(!transitionTypeDisplayName(TransitionType::Disabled).isEmpty());
    QVERIFY(!transitionTypeDisplayName(TransitionType::Crossfade).isEmpty());
    QVERIFY(!transitionTypeDisplayName(TransitionType::FadeBlack).isEmpty());
}

void TstRenderEffects::transitionStoreRoundTrip()
{
    const TransitionSettings defaults = TransitionStore::load();
    QCOMPARE(defaults.type, TransitionType::Crossfade);
    QCOMPARE(defaults.durationMs, 300);

    TransitionSettings custom;
    custom.type = TransitionType::FadeBlack;
    custom.durationMs = 1200;
    TransitionStore::save(custom);
    const TransitionSettings loaded = TransitionStore::load();
    QCOMPARE(loaded.type, TransitionType::FadeBlack);
    QCOMPARE(loaded.durationMs, 1200);

    IniManager *ini = IniManager::instance();
    ini->setValue("Transition/Type", 77);
    ini->setValue("Transition/DurationMs", 1);
    const TransitionSettings fallback = TransitionStore::load();
    QCOMPARE(fallback.type, TransitionType::Crossfade);
    QCOMPARE(fallback.durationMs, 100);

    // 保存越界时长同样钳制
    TransitionSettings tooLong;
    tooLong.type = TransitionType::Disabled;
    tooLong.durationMs = 5000;
    TransitionStore::save(tooLong);
    QCOMPARE(ini->value("Transition/Type").toInt(), 0);
    QCOMPARE(ini->value("Transition/DurationMs").toInt(), 2000);
}

QTEST_GUILESS_MAIN(TstRenderEffects)
#include "tst_rendereffects.moc"
