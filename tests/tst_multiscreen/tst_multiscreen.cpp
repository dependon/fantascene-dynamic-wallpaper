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
#include <QGuiApplication>
#include <QSignalSpy>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "multiscreen/screentopology.h"
#include "multiscreen/displayplanner.h"
#include "multiscreen/screenconfig.h"
#include "multiscreen/playbackfanout.h"
#include "runtime/playbackcontroller.h"

namespace {

ScreenDescriptor makeScreen(const QString &key, const QRect &geom,
                            bool primary = false, const QString &name = QString(),
                            int tier = 3, qreal dpr = 1.0)
{
    ScreenDescriptor d;
    d.key = key;
    d.name = name.isEmpty() ? key : name;
    d.geometry = geom;
    d.availableGeometry = geom.adjusted(0, 0, 0, -40);
    d.isPrimary = primary;
    d.tier = tier;
    d.devicePixelRatio = dpr;
    return d;
}

ScreenTopologySnapshot makeTopology(std::initializer_list<ScreenDescriptor> list)
{
    ScreenTopologySnapshot s;
    for (const ScreenDescriptor &d : list)
        s.screens.append(d);
    s.revision = 1;
    return s;
}

/** 典型 3 屏：主屏右侧、左屏负坐标、上屏负 y（混合 DPR）。 */
ScreenTopologySnapshot threeScreensWithNegativeCoords()
{
    return makeTopology({
        makeScreen(QStringLiteral("a|b|left"), QRect(-1920, 0, 1920, 1080), false, "DP-1", 1, 1.0),
        makeScreen(QStringLiteral("a|b|main"), QRect(0, 0, 2560, 1440), true, "DP-2", 1, 1.5),
        makeScreen(QStringLiteral("a|b|top"), QRect(0, -1080, 1920, 1080), false, "HDMI-A-1", 1, 2.0)
    });
}

struct FakeRenderer : public PlaybackRenderer
{
    int plays = 0;
    int pauses = 0;
    int stops = 0;
    int fpsCalls = 0;
    int lastFps = -1;
    int reloads = 0;
    int seeks = 0;
    int fallbacks = 0;
    int clearFallbacks = 0;
    double pos = -1.0;
    bool fpsOk = true;
    bool reloadOk = true;
    bool seekOk = true;

    void play() override { ++plays; }
    void pause() override { ++pauses; }
    void stop() override { ++stops; }
    bool setFpsLimit(int fps) override { ++fpsCalls; lastFps = fps; return fpsOk; }
    double position() const override { return pos; }
    bool reload(bool) override { ++reloads; return reloadOk; }
    bool seek(double) override { ++seeks; return seekOk; }
    void showStaticFallback(const QString &) override { ++fallbacks; }
    void clearStaticFallback() override { ++clearFallbacks; }
};

} // namespace

class TestMultiScreen : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // ---- ScreenIdentity ----
    void screenKeyTiers();
    void genericSerialRejected();
    void rebindExactKeyAndConnector();
    void rebindSameModelTwoScreens();
    void rebindPortSwapAndOrderChange();

    // ---- Geometry & DisplayPlanner ----
    void localRectTranslation();
    void virtualDesktopWithNegativeCoords();
    void copyModeAllScreens();
    void extendModeSubRects();
    void perScreenModeSources();
    void manualModeLocalRect();
    void audioScreenSelection();
    void decoderBudgetDegradesNonPrimaryFirst();
    void plannerSixScreens();
    void displayModeStringRoundTrip();

    // ---- ScreenConfigStore ----
    void configRoundTrip();
    void configRejectsMalformedJson();
    void configRejectsOversizedOrTooManyScreens();
    void migrateLegacyMatrix();
    void legacyKeysDualWrite();
    void rebindConfigAndSourcesFor();
    void backupValueValidation();

    // ---- Playback fanout & controller ----
    void fanoutFansOutToAllScreens();
    void fanoutDynamicScreenChanges();
    void fanoutPositionPrefersPrimary();
    void controllerWithFanoutAggregatesState();

    // ---- Topology monitor ----
    void topologyMonitorStartsWithSnapshotAndEmitsRefresh();
};

void TestMultiScreen::screenKeyTiers()
{
    int tier = -1;
    const QString t1 = ScreenIdentity::makeKey("Dell", "U2723QE", "ABC123", "DP-1", &tier);
    QCOMPARE(tier, 1);
    QCOMPARE(t1, QStringLiteral("dell|u2723qe|abc123"));

    const QString t2 = ScreenIdentity::makeKey("Dell", "U2723QE", "", "DP-1", &tier);
    QCOMPARE(tier, 2);
    QCOMPARE(t2, QStringLiteral("dell|u2723qe|dp-1"));

    const QString t3 = ScreenIdentity::makeKey("", "", "", "HDMI-A-1", &tier);
    QCOMPARE(tier, 3);
    QCOMPARE(t3, QStringLiteral("hdmi-a-1"));
}

void TestMultiScreen::genericSerialRejected()
{
    QVERIFY(ScreenIdentity::isGenericSerial(QString()));
    QVERIFY(ScreenIdentity::isGenericSerial(QStringLiteral("0")));
    QVERIFY(ScreenIdentity::isGenericSerial(QStringLiteral("unknown")));
    QVERIFY(!ScreenIdentity::isGenericSerial(QStringLiteral("CN-12345")));

    int tier = -1;
    ScreenIdentity::makeKey("Dell", "U2723QE", "000000000000", "DP-1", &tier);
    QCOMPARE(tier, 2);
}

void TestMultiScreen::rebindExactKeyAndConnector()
{
    const ScreenTopologySnapshot current = threeScreensWithNegativeCoords();
    QVector<ScreenIdentity::SavedBinding> saved;
    saved.append({ QStringLiteral("a|b|main"), 1, QStringLiteral("DP-2"), QRect(0, 0, 2560, 1440) });
    saved.append({ QStringLiteral("a|b|left"), 1, QStringLiteral("DP-1"), QRect(-1920, 0, 1920, 1080) });
    // 换接口但 EDID 不变：精确键命中
    saved.append({ QStringLiteral("a|b|top"), 1, QStringLiteral("DP-3"), QRect(0, -1080, 1920, 1080) });

    const QHash<QString, QString> mapping = ScreenIdentity::rebind(saved, current);
    QCOMPARE(mapping.size(), 3);
    QCOMPARE(mapping.value(QStringLiteral("a|b|main")), QStringLiteral("a|b|main"));
    QCOMPARE(mapping.value(QStringLiteral("a|b|left")), QStringLiteral("a|b|left"));
    QCOMPARE(mapping.value(QStringLiteral("a|b|top")), QStringLiteral("a|b|top"));
}

void TestMultiScreen::rebindSameModelTwoScreens()
{
    const ScreenTopologySnapshot current = makeTopology({
        makeScreen(QStringLiteral("dell|u27|dp-1"), QRect(-1920, 0, 1920, 1080), false, "DP-1", 2),
        makeScreen(QStringLiteral("dell|u27|dp-2"), QRect(0, 0, 1920, 1080), true, "DP-2", 2)
    });
    // 两块同型号无序列号，连接器名互换 => 按连接器名 + 几何消歧，一对一，不串屏
    QVector<ScreenIdentity::SavedBinding> saved;
    saved.append({ QStringLiteral("dell|u27|dp-1"), 2, QStringLiteral("DP-1"), QRect(0, 0, 1920, 1080) });
    saved.append({ QStringLiteral("dell|u27|dp-2"), 2, QStringLiteral("DP-2"), QRect(-1920, 0, 1920, 1080) });

    const QHash<QString, QString> mapping = ScreenIdentity::rebind(saved, current);
    QCOMPARE(mapping.size(), 2);
    QVERIFY(mapping.value(QStringLiteral("dell|u27|dp-1")) != mapping.value(QStringLiteral("dell|u27|dp-2")));
}

void TestMultiScreen::rebindPortSwapAndOrderChange()
{
    const ScreenTopologySnapshot current = makeTopology({
        makeScreen(QStringLiteral("dell|u27|dp-1"), QRect(0, 0, 1920, 1080), true, "DP-1", 2),
        makeScreen(QStringLiteral("dell|u27|dp-2"), QRect(1920, 0, 1920, 1080), false, "DP-2", 2)
    });
    // 旧屏幕都在左侧 HDMI 口，换到 DP 口后连接器名全变，靠几何位置一对一匹配
    QVector<ScreenIdentity::SavedBinding> saved;
    saved.append({ QStringLiteral("dell|u27|hdmi-1"), 2, QStringLiteral("HDMI-1"), QRect(0, 0, 1920, 1080) });
    saved.append({ QStringLiteral("dell|u27|hdmi-2"), 2, QStringLiteral("HDMI-2"), QRect(1920, 0, 1920, 1080) });

    const QHash<QString, QString> mapping = ScreenIdentity::rebind(saved, current);
    QCOMPARE(mapping.size(), 2);
    QCOMPARE(mapping.value(QStringLiteral("dell|u27|hdmi-1")), QStringLiteral("dell|u27|dp-1"));
    QCOMPARE(mapping.value(QStringLiteral("dell|u27|hdmi-2")), QStringLiteral("dell|u27|dp-2"));
}

void TestMultiScreen::localRectTranslation()
{
    const QRect screen(-1920, -200, 1920, 1080);
    QCOMPARE(localRectForScreen(QRect(-1920, -200, 1920, 1080), screen), QRect(0, 0, 1920, 1080));
    QCOMPARE(localRectForScreen(QRect(-1000, 100, 400, 300), screen), QRect(920, 300, 400, 300));
}

void TestMultiScreen::virtualDesktopWithNegativeCoords()
{
    const ScreenTopologySnapshot topo = threeScreensWithNegativeCoords();
    QCOMPARE(topo.virtualDesktop(), QRect(-1920, -1080, 4480, 2520));
    QCOMPARE(virtualDesktopRect(topo.screens), topo.virtualDesktop());
    QVERIFY(topo.primary() != nullptr);
    QCOMPARE(topo.primary()->key, QStringLiteral("a|b|main"));
    QCOMPARE(topo.keys().size(), 3);
}

void TestMultiScreen::copyModeAllScreens()
{
    PlannerInput in;
    in.topology = threeScreensWithNegativeCoords();
    in.mode = DisplayMode::Copy;
    in.defaultSource = QStringLiteral("/tmp/a.mp4");
    in.maxConcurrentVideoDecoders = 8;

    const QVector<DisplayPlan> plans = DisplayPlanner::plan(in);
    QCOMPARE(plans.size(), 3);
    for (const DisplayPlan &p : plans) {
        QCOMPARE(p.source, QStringLiteral("/tmp/a.mp4"));
        QCOMPARE(p.localViewport, QRect(0, 0, p.screenGeometry.width(), p.screenGeometry.height()));
        QCOMPARE(p.muted, !p.isPrimary);
        QVERIFY(!p.staticDegraded);
    }
}

void TestMultiScreen::extendModeSubRects()
{
    // L 形非矩形拓扑：虚拟桌面 -1920..2560 x -1080..1440
    PlannerInput in;
    in.topology = threeScreensWithNegativeCoords();
    in.mode = DisplayMode::Extend;
    in.defaultSource = QStringLiteral("/tmp/wall.jpg");
    const QVector<DisplayPlan> plans = DisplayPlanner::plan(in);

    QCOMPARE(plans.size(), 3);
    for (const DisplayPlan &p : plans) {
        QCOMPARE(p.source, QStringLiteral("/tmp/wall.jpg"));
        QCOMPARE(p.localViewport, QRect(0, 0, p.screenGeometry.width(), p.screenGeometry.height()));
        // sourceRect = 屏幕几何相对虚拟桌面左上角，无负坐标
        QCOMPARE(p.sourceRect, p.screenGeometry.translated(QPoint(1920, 1080)));
        QVERIFY(p.sourceRect.x() >= 0 && p.sourceRect.y() >= 0);
    }
    // 主屏在虚拟桌面坐标系中的偏移是 (1920, 1080)
    const DisplayPlan *main = nullptr;
    for (const DisplayPlan &p : plans)
        if (p.isPrimary) main = &p;
    QVERIFY(main);
    QCOMPARE(main->sourceRect, QRect(1920, 1080, 2560, 1440));
}

void TestMultiScreen::perScreenModeSources()
{
    PlannerInput in;
    in.topology = threeScreensWithNegativeCoords();
    in.mode = DisplayMode::PerScreen;
    in.defaultSource = QStringLiteral("/tmp/default.mp4");
    in.perScreenSources.insert(QStringLiteral("a|b|left"), QStringLiteral("/tmp/left.html"));
    in.perScreenSources.insert(QStringLiteral("a|b|main"), QStringLiteral("/tmp/main.mp4"));
    // top 未配置 -> 回退默认源
    const QVector<DisplayPlan> plans = DisplayPlanner::plan(in);
    QCOMPARE(plans.size(), 3);
    QHash<QString, QString> got;
    for (const DisplayPlan &p : plans)
        got.insert(p.screenKey, p.source);
    QCOMPARE(got.value(QStringLiteral("a|b|left")), QStringLiteral("/tmp/left.html"));
    QCOMPARE(got.value(QStringLiteral("a|b|main")), QStringLiteral("/tmp/main.mp4"));
    QCOMPARE(got.value(QStringLiteral("a|b|top")), QStringLiteral("/tmp/default.mp4"));
}

void TestMultiScreen::manualModeLocalRect()
{
    PlannerInput in;
    in.topology = threeScreensWithNegativeCoords();
    in.mode = DisplayMode::Manual;
    in.defaultSource = QStringLiteral("/tmp/manual.png");
    in.manualRect = QRect(200, 300, 800, 400);
    const QVector<DisplayPlan> plans = DisplayPlanner::plan(in);
    QCOMPARE(plans.size(), 3);
    int visible = 0;
    for (const DisplayPlan &p : plans) {
        if (p.visible) {
            ++visible;
            QVERIFY(p.isPrimary);
            QCOMPARE(p.localViewport, QRect(200, 300, 800, 400));
        }
    }
    QCOMPARE(visible, 1);
}

void TestMultiScreen::audioScreenSelection()
{
    const ScreenTopologySnapshot topo = threeScreensWithNegativeCoords();
    QCOMPARE(DisplayPlanner::resolveAudioScreenKey(topo, QStringLiteral("primary")),
             QStringLiteral("a|b|main"));
    QCOMPARE(DisplayPlanner::resolveAudioScreenKey(topo, QStringLiteral("a|b|left")),
             QStringLiteral("a|b|left"));
    // 不存在的键回退主屏
    QCOMPARE(DisplayPlanner::resolveAudioScreenKey(topo, QStringLiteral("missing")),
             QStringLiteral("a|b|main"));

    PlannerInput in;
    in.topology = topo;
    in.mode = DisplayMode::Copy;
    in.defaultSource = QStringLiteral("/tmp/a.mp4");
    in.audioScreenKey = QStringLiteral("a|b|top");
    const QVector<DisplayPlan> plans = DisplayPlanner::plan(in);
    for (const DisplayPlan &p : plans)
        QCOMPARE(p.muted, p.screenKey != QStringLiteral("a|b|top"));
}

void TestMultiScreen::decoderBudgetDegradesNonPrimaryFirst()
{
    PlannerInput in;
    in.topology = threeScreensWithNegativeCoords();
    in.mode = DisplayMode::Copy;
    in.defaultSource = QStringLiteral("/tmp/a.mp4");
    in.maxConcurrentVideoDecoders = 2;

    const QVector<DisplayPlan> plans = DisplayPlanner::plan(in);
    int active = 0, degraded = 0;
    for (const DisplayPlan &p : plans) {
        if (p.staticDegraded) ++degraded;
        else ++active;
        if (p.isPrimary)
            QVERIFY(!p.staticDegraded); // 主屏永不先降级
    }
    QCOMPARE(active, 2);
    QCOMPARE(degraded, 1);

    // 图片不占用视频解码预算
    in.defaultSource = QStringLiteral("/tmp/a.jpg");
    const QVector<DisplayPlan> imagePlans = DisplayPlanner::plan(in);
    for (const DisplayPlan &p : imagePlans)
        QVERIFY(!p.staticDegraded);
}

void TestMultiScreen::plannerSixScreens()
{
    QVector<ScreenDescriptor> screens;
    for (int i = 0; i < 6; ++i) {
        ScreenDescriptor d = makeScreen(QStringLiteral("vendor|model|s%1").arg(i),
                                        QRect(i * 1920, 0, 1920, 1080), i == 2,
                                        QStringLiteral("DP-%1").arg(i));
        screens.append(d);
    }
    ScreenTopologySnapshot topo;
    topo.screens = screens;
    PlannerInput in;
    in.topology = topo;
    in.mode = DisplayMode::PerScreen;
    in.defaultSource = QStringLiteral("/tmp/default.mp4");
    for (int i = 0; i < 6; ++i)
        in.perScreenSources.insert(screens[i].key, QStringLiteral("/tmp/s%1.mp4").arg(i));
    in.maxConcurrentVideoDecoders = 4;

    const QVector<DisplayPlan> plans = DisplayPlanner::plan(in);
    QCOMPARE(plans.size(), 6);
    int active = 0;
    for (int i = 0; i < 6; ++i) {
        QCOMPARE(plans[i].source, QStringLiteral("/tmp/s%1.mp4").arg(i));
        if (!plans[i].staticDegraded) ++active;
    }
    QCOMPARE(active, 4);
}

void TestMultiScreen::displayModeStringRoundTrip()
{
    const DisplayMode modes[] = { DisplayMode::Copy, DisplayMode::Extend,
                                  DisplayMode::PerScreen, DisplayMode::Manual };
    for (DisplayMode m : modes)
        QCOMPARE(displayModeFromString(displayModeToString(m)), m);
    QCOMPARE(displayModeFromString(QStringLiteral("bogus"), DisplayMode::Extend), DisplayMode::Extend);
    QCOMPARE(displayModeFromString(QString()), DisplayMode::Copy);
}

void TestMultiScreen::configRoundTrip()
{
    ScreenConfig cfg;
    cfg.mode = DisplayMode::PerScreen;
    cfg.defaultSource = QStringLiteral("/tmp/main.mp4");
    cfg.secondarySource = QStringLiteral("/tmp/second.mp4");
    cfg.audioScreen = QStringLiteral("vendor|model|main");
    cfg.maxConcurrentVideoDecoders = 3;
    ScreenProfile p;
    p.key = QStringLiteral("vendor|model|left");
    p.tier = 1;
    p.lastName = QStringLiteral("DP-1");
    p.lastGeometry = QRect(-1920, 0, 1920, 1080);
    p.source = QStringLiteral("/tmp/left.html");
    cfg.screens.append(p);

    const QByteArray json = ScreenConfigStore::serialize(cfg);
    ScreenConfig parsed;
    QString err;
    QVERIFY2(ScreenConfigStore::parse(json, &parsed, &err), qPrintable(err));
    QCOMPARE(parsed.version, 2);
    QCOMPARE(parsed.mode, DisplayMode::PerScreen);
    QCOMPARE(parsed.defaultSource, cfg.defaultSource);
    QCOMPARE(parsed.secondarySource, cfg.secondarySource);
    QCOMPARE(parsed.audioScreen, cfg.audioScreen);
    QCOMPARE(parsed.maxConcurrentVideoDecoders, 3);
    QCOMPARE(parsed.screens.size(), 1);
    QCOMPARE(parsed.screens[0].key, p.key);
    QCOMPARE(parsed.screens[0].lastGeometry, p.lastGeometry);
    QCOMPARE(parsed.screens[0].source, p.source);
}

void TestMultiScreen::configRejectsMalformedJson()
{
    ScreenConfig cfg;
    QString err;
    QVERIFY(!ScreenConfigStore::parse(QByteArray(), &cfg));
    QVERIFY(!ScreenConfigStore::parse("not json", &cfg));
    QVERIFY(!ScreenConfigStore::parse("{}", &cfg));
    QVERIFY(!ScreenConfigStore::parse("{\"version\":1}", &cfg));
    QVERIFY(!ScreenConfigStore::parse("{\"version\":2,\"mode\":\"Bogus\"}", &cfg));
    QVERIFY(!ScreenConfigStore::parse("{\"version\":2,\"screens\":{}}", &cfg));
    QVERIFY(!ScreenConfigStore::parse("{\"version\":2,\"defaultSource\":123}", &cfg));
    QVERIFY(!ScreenConfigStore::parse("{\"version\":2,\"maxConcurrentVideoDecoders\":99}", &cfg));
    QVERIFY(!ScreenConfigStore::parse("{\"version\":2,\"fullScreenPolicy\":\"bad\"}", &cfg));
    QVERIFY(!ScreenConfigStore::parse("{\"version\":2,\"screens\":[{\"key\":\"\"}]}", &cfg));
    QVERIFY(!ScreenConfigStore::parse("{\"version\":2,\"screens\":[{\"key\":\"k\",\"tier\":9}]}", &cfg));
    QVERIFY(!ScreenConfigStore::parse("{\"version\":2,\"screens\":[{\"key\":\"k\",\"source\":false}]}", &cfg));
}

void TestMultiScreen::configRejectsOversizedOrTooManyScreens()
{
    ScreenConfig cfg;
    // 超过 256KB
    QByteArray big = "{\"version\":2,\"defaultSource\":\"";
    big.append(QByteArray(300 * 1024, 'a'));
    big.append("\"}");
    QVERIFY(!ScreenConfigStore::parse(big, &cfg));

    // 超过 32 块屏幕
    QJsonArray arr;
    for (int i = 0; i < 33; ++i) {
        QJsonObject o;
        o.insert(QStringLiteral("key"), QStringLiteral("k%1").arg(i));
        arr.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("screens"), arr);
    QVERIFY(!ScreenConfigStore::parse(QJsonDocument(root).toJson(QJsonDocument::Compact), &cfg));
}

void TestMultiScreen::migrateLegacyMatrix()
{
    LegacyScreenSettings legacy;
    // 缺省
    ScreenConfig c = ScreenConfigStore::migrateLegacy(legacy);
    QCOMPARE(c.mode, DisplayMode::Copy);
    QVERIFY(c.defaultSource.isEmpty());
    QVERIFY(c.secondarySource.isEmpty());

    // Extend
    legacy.mode = QStringLiteral("Extend");
    legacy.currentPath = QStringLiteral("/tmp/a.mp4");
    c = ScreenConfigStore::migrateLegacy(legacy);
    QCOMPARE(c.mode, DisplayMode::Extend);
    QCOMPARE(c.defaultSource, QStringLiteral("/tmp/a.mp4"));

    // IsPath2 -> PerScreen + secondarySource
    legacy.isPath2 = true;
    legacy.currentPath2 = QStringLiteral("/tmp/b.mp4");
    c = ScreenConfigStore::migrateLegacy(legacy);
    QCOMPARE(c.mode, DisplayMode::PerScreen);
    QCOMPARE(c.defaultSource, QStringLiteral("/tmp/a.mp4"));
    QCOMPARE(c.secondarySource, QStringLiteral("/tmp/b.mp4"));

    // IsPath2=true 但副屏路径为空：不升级
    legacy.currentPath2.clear();
    c = ScreenConfigStore::migrateLegacy(legacy);
    QCOMPARE(c.mode, DisplayMode::Extend);

    // 当前路径为空时使用 defaultPath1
    legacy.currentPath.clear();
    legacy.defaultPath1 = QStringLiteral("/tmp/default1.mp4");
    c = ScreenConfigStore::migrateLegacy(legacy);
    QCOMPARE(c.defaultSource, QStringLiteral("/tmp/default1.mp4"));
}

void TestMultiScreen::legacyKeysDualWrite()
{
    ScreenConfig cfg;
    cfg.mode = DisplayMode::PerScreen;
    cfg.defaultSource = QStringLiteral("/tmp/a.mp4");
    cfg.secondarySource = QStringLiteral("/tmp/b.mp4");
    const QHash<QString, QVariant> keys = ScreenConfigStore::legacyKeys(cfg);
    QCOMPARE(keys.value(QStringLiteral("WallPaper/Mode")).toString(), QStringLiteral("PerScreen"));
    QCOMPARE(keys.value(QStringLiteral("WallPaper/CurrentPath")).toString(), QStringLiteral("/tmp/a.mp4"));
    QCOMPARE(keys.value(QStringLiteral("WallPaper/CurrentPath2")).toString(), QStringLiteral("/tmp/b.mp4"));
    QCOMPARE(keys.value(QStringLiteral("WallPaper/IsPath2")).toBool(), true);

    cfg.mode = DisplayMode::Copy;
    const QHash<QString, QVariant> copyKeys = ScreenConfigStore::legacyKeys(cfg);
    QCOMPARE(copyKeys.value(QStringLiteral("WallPaper/IsPath2")).toBool(), false);
    QCOMPARE(copyKeys.value(QStringLiteral("WallPaper/Mode")).toString(), QStringLiteral("Copy"));
}

void TestMultiScreen::rebindConfigAndSourcesFor()
{
    ScreenConfig cfg;
    cfg.defaultSource = QStringLiteral("/tmp/default.mp4");
    cfg.secondarySource = QStringLiteral("/tmp/second.mp4");
    ScreenProfile p;
    p.key = QStringLiteral("dell|u27|hdmi-1");
    p.tier = 2;
    p.lastName = QStringLiteral("HDMI-1");
    p.lastGeometry = QRect(0, 0, 1920, 1080);
    p.source = QStringLiteral("/tmp/left.mp4");
    cfg.screens.append(p);

    const ScreenTopologySnapshot topo = makeTopology({
        makeScreen(QStringLiteral("dell|u27|dp-1"), QRect(0, 0, 1920, 1080), true, "DP-1", 2),
        makeScreen(QStringLiteral("dell|u27|dp-2"), QRect(1920, 0, 1920, 1080), false, "DP-2", 2)
    });
    const ScreenConfig rebound = ScreenConfigStore::rebindConfig(cfg, topo);
    QCOMPARE(rebound.screens.size(), 1);
    QCOMPARE(rebound.screens[0].key, QStringLiteral("dell|u27|dp-1"));
    QCOMPARE(rebound.screens[0].lastName, QStringLiteral("DP-1"));

    const QHash<QString, QString> sources = ScreenConfigStore::sourcesFor(rebound, topo);
    QCOMPARE(sources.value(QStringLiteral("dell|u27|dp-1")), QStringLiteral("/tmp/left.mp4"));
    QCOMPARE(sources.value(QStringLiteral("dell|u27|dp-2")), QStringLiteral("/tmp/second.mp4"));
}

void TestMultiScreen::backupValueValidation()
{
    ScreenConfig cfg;
    cfg.defaultSource = QStringLiteral("/tmp/a.mp4");
    const QString valid = QString::fromUtf8(ScreenConfigStore::serialize(cfg));
    QVERIFY(ScreenConfigStore::validateBackupValue(QStringLiteral("WallPaper/ScreenProfiles"), valid));
    QVERIFY(ScreenConfigStore::validateBackupValue(QStringLiteral("WallPaper/Mode"), QStringLiteral("Copy")));
    QVERIFY(!ScreenConfigStore::validateBackupValue(QStringLiteral("WallPaper/ScreenProfiles"), "{bad"));

    QByteArray huge = "{\"version\":2,\"defaultSource\":\"";
    huge.append(QByteArray(300 * 1024, 'x'));
    huge.append("\"}");
    QVERIFY(!ScreenConfigStore::validateBackupValue(QStringLiteral("WallPaper/ScreenProfiles"),
                                                    QString::fromUtf8(huge)));
}

void TestMultiScreen::fanoutFansOutToAllScreens()
{
    ScreenPlaybackFanout fanout;
    FakeRenderer r1, r2, r3;
    fanout.addRenderer(QStringLiteral("s1"), &r1);
    fanout.addRenderer(QStringLiteral("s2"), &r2);
    fanout.addRenderer(QStringLiteral("s3"), &r3);
    QCOMPARE(fanout.count(), 3);

    fanout.play();
    QCOMPARE(r1.plays, 1); QCOMPARE(r2.plays, 1); QCOMPARE(r3.plays, 1);
    fanout.pause();
    QCOMPARE(r1.pauses, 1); QCOMPARE(r2.pauses, 1); QCOMPARE(r3.pauses, 1);
    QVERIFY(fanout.setFpsLimit(15));
    QCOMPARE(r1.lastFps, 15); QCOMPARE(r2.lastFps, 15); QCOMPARE(r3.lastFps, 15);
    r2.fpsOk = false;
    QVERIFY(!fanout.setFpsLimit(10));
    QVERIFY(fanout.seek(3.5));
    QCOMPARE(r1.seeks, 1); QCOMPARE(r2.seeks, 1); QCOMPARE(r3.seeks, 1);
    fanout.showStaticFallback(QStringLiteral("/tmp/a.jpg"));
    QCOMPARE(r1.fallbacks, 1); QCOMPARE(r2.fallbacks, 1); QCOMPARE(r3.fallbacks, 1);
    fanout.clearStaticFallback();
    QCOMPARE(r1.clearFallbacks, 1); QCOMPARE(r2.clearFallbacks, 1); QCOMPARE(r3.clearFallbacks, 1);
    fanout.stop();
    QCOMPARE(r1.stops, 1); QCOMPARE(r2.stops, 1); QCOMPARE(r3.stops, 1);
    fanout.clear();
    QCOMPARE(fanout.count(), 0);
}

void TestMultiScreen::fanoutDynamicScreenChanges()
{
    ScreenPlaybackFanout fanout;
    FakeRenderer r1, r2, r3;
    fanout.addRenderer(QStringLiteral("s1"), &r1);
    fanout.addRenderer(QStringLiteral("s2"), &r2);
    fanout.addRenderer(QStringLiteral("s3"), &r3);
    fanout.play();
    // 热拔 s2、热插 s4
    fanout.removeRenderer(QStringLiteral("s2"));
    FakeRenderer r4;
    fanout.addRenderer(QStringLiteral("s4"), &r4);
    QCOMPARE(fanout.count(), 3);
    fanout.pause();
    QCOMPARE(r1.pauses, 1);
    QCOMPARE(r2.pauses, 0); // 已移除
    QCOMPARE(r3.pauses, 1);
    QCOMPARE(r4.pauses, 1);
}

void TestMultiScreen::fanoutPositionPrefersPrimary()
{
    ScreenPlaybackFanout fanout;
    FakeRenderer r1, r2;
    r1.pos = 12.5;
    r2.pos = 99.0;
    fanout.addRenderer(QStringLiteral("s1"), &r1);
    fanout.addRenderer(QStringLiteral("s2"), &r2);
    fanout.setPrimaryScreenKey(QStringLiteral("s1"));
    QCOMPARE(fanout.position(), 12.5);
    // 主屏键未知时回退任意有效播放位置（QHash 遍历顺序不固定）
    fanout.setPrimaryScreenKey(QStringLiteral("missing"));
    QVERIFY(fanout.position() > 0.0);
    fanout.clear();
    QCOMPARE(fanout.position(), -1.0);
}

void TestMultiScreen::controllerWithFanoutAggregatesState()
{
    ScreenPlaybackFanout fanout;
    FakeRenderer r1, r2, r3;
    fanout.addRenderer(QStringLiteral("s1"), &r1);
    fanout.addRenderer(QStringLiteral("s2"), &r2);
    fanout.addRenderer(QStringLiteral("s3"), &r3);

    qint64 fakeNow = 1000;
    PlaybackController controller(&fanout);
    controller.setTimeSource([&fakeNow]() { return fakeNow; });
    controller.setFilePath(QStringLiteral("/tmp/a.mp4"));
    controller.requestPlay();
    controller.evaluateNow();
    QCOMPARE(r1.plays, 1);
    QCOMPARE(r2.plays, 1);
    QCOMPARE(r3.plays, 1);

    // 自动全屏暂停（进入防抖 400ms）-> 所有屏暂停
    fakeNow = 1000;
    controller.setFullscreen(true, QStringLiteral("mpv"));
    fakeNow = 1500;
    controller.evaluateNow();
    QCOMPARE(r1.pauses, 1);
    QCOMPARE(r2.pauses, 1);
    QCOMPARE(r3.pauses, 1);

    // 手动暂停优先于自动恢复
    controller.requestPause();
    controller.evaluateNow();
    fakeNow = 5000;
    controller.setFullscreen(false, QString());
    fakeNow = 6500;
    controller.evaluateNow();
    QCOMPARE(r1.plays, 1);
    QCOMPARE(r2.plays, 1);
    QCOMPARE(r3.plays, 1);

    // 手动播放恢复全部屏
    controller.requestPlay();
    controller.evaluateNow();
    QCOMPARE(r1.plays, 2);
    QCOMPARE(r2.plays, 2);
    QCOMPARE(r3.plays, 2);

    // 热插新屏后策略继续扇出
    FakeRenderer r4;
    fanout.addRenderer(QStringLiteral("s4"), &r4);
    controller.requestPause();
    controller.evaluateNow();
    QCOMPARE(r4.pauses, 1);
}

void TestMultiScreen::topologyMonitorStartsWithSnapshotAndEmitsRefresh()
{
    ScreenTopologyMonitor monitor;
    QVERIFY(monitor.snapshot().revision >= 1);
    monitor.setDebounceMs(10);
    QSignalSpy spy(&monitor, &ScreenTopologyMonitor::topologyChanged);
    monitor.refresh();
    QCOMPARE(spy.count(), 1);
    QVERIFY(spy.first().first().value<ScreenTopologySnapshot>().revision
            == monitor.snapshot().revision);
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    TestMultiScreen tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_multiscreen.moc"
