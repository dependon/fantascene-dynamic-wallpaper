/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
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
#include <QSet>

#include "multiscreen/screentopology.h"
#include "multiscreen/displayplanner.h"
#include "multiscreen/screenconfig.h"
#include "multiscreen/playbackfanout.h"
#include "runtime/playbackcontroller.h"
#include "runtime/backupcodec.h"
#include "ini/inimanager.h"

namespace {

ScreenDescriptor sd(const QString &key, const QRect &geom, bool primary,
                    const QString &name, int tier, qreal dpr = 1.0)
{
    ScreenDescriptor d;
    d.key = key;
    d.name = name;
    d.geometry = geom;
    d.availableGeometry = geom.adjusted(0, 0, 0, -40);
    d.isPrimary = primary;
    d.tier = tier;
    d.devicePixelRatio = dpr;
    return d;
}

ScreenTopologySnapshot topo3()
{
    ScreenTopologySnapshot s;
    s.screens = {
        sd(QStringLiteral("dell|u27|left"), QRect(-1920, 0, 1920, 1080), false, "DP-1", 1),
        sd(QStringLiteral("dell|u27|main"), QRect(0, 0, 2560, 1440), true, "DP-2", 1, 1.5),
        sd(QStringLiteral("dell|u27|top"), QRect(0, -1080, 1920, 1080), false, "HDMI-A-1", 1, 2.0)
    };
    s.revision = 1;
    return s;
}

ScreenTopologySnapshot topo4()
{
    ScreenTopologySnapshot s = topo3();
    s.screens.append(sd(QStringLiteral("lg|27gp|right"), QRect(2560, 0, 1920, 1080), false, "DP-3", 1));
    s.revision = 2;
    return s;
}

ScreenTopologySnapshot topo6()
{
    ScreenTopologySnapshot s;
    for (int i = 0; i < 6; ++i) {
        s.screens.append(sd(QStringLiteral("v|m|s%1").arg(i),
                            QRect(i * 1920, 0, 1920, 1080), i == 2,
                            QStringLiteral("DP-%1").arg(i), 1));
    }
    s.revision = 1;
    return s;
}

struct FakeRenderer : public PlaybackRenderer
{
    int plays = 0, pauses = 0, stops = 0, fpsCalls = 0, lastFps = -1;
    int reloads = 0, seeks = 0;
    double pos = -1.0;
    void play() override { ++plays; }
    void pause() override { ++pauses; }
    void stop() override { ++stops; }
    bool setFpsLimit(int fps) override { ++fpsCalls; lastFps = fps; return true; }
    double position() const override { return pos; }
    bool reload(bool) override { ++reloads; return true; }
    bool seek(double) override { ++seeks; return true; }
    void showStaticFallback(const QString &) override {}
    void clearStaticFallback() override {}
};

struct SimRuntime
{
    QString key;
    QString source;
    bool muted = true;
    bool visible = true;
    bool staticDegraded = false;
    FakeRenderer *renderer = nullptr;
};

/**
 * 3/4 屏仿真宿主：忠实镜像 Wallpaper 当前的多屏接入方式
 * （DisplayPlanner + ScreenConfigStore + ScreenPlaybackFanout + PlaybackController），
 * 用于验证多屏生命周期在逻辑与状态机层面是否具备、是否有缺陷。
 */
struct SimHost
{
    ScreenConfig config;
    ScreenTopologySnapshot topology;
    ScreenPlaybackFanout fanout;
    PlaybackController controller;
    QHash<QString, SimRuntime *> runtimes;
    qint64 fakeNow = 1000;

    SimHost() : controller(&fanout)
    {
        controller.setTimeSource([this]() { return fakeNow; });
        controller.setFilePath(QStringLiteral("/tmp/sim.mp4"));
    }
    ~SimHost()
    {
        fanout.clear();
        qDeleteAll(runtimes);
    }

    PlannerInput buildInput()
    {
        PlannerInput in;
        in.topology = topology;
        in.mode = config.mode;
        in.defaultSource = config.defaultSource;
        if (config.mode == DisplayMode::PerScreen)
            in.perScreenSources = ScreenConfigStore::sourcesFor(config, topology);
        in.audioScreenKey = config.audioScreen;
        in.maxConcurrentVideoDecoders = config.maxConcurrentVideoDecoders;
        return in;
    }

    void apply(const ScreenTopologySnapshot &nextTopology)
    {
        topology = nextTopology;
        config = ScreenConfigStore::rebindConfig(config, topology);
        IniManager::instance()->setValue(QStringLiteral("WallPaper/ScreenProfiles"),
                                          QString::fromUtf8(ScreenConfigStore::serialize(config)));
        const QVector<DisplayPlan> plans = DisplayPlanner::plan(buildInput());
        QSet<QString> active;
        const bool playingNow = (controller.state() == PlaybackState::Playing);
        for (const DisplayPlan &p : plans) {
            active.insert(p.screenKey);
            SimRuntime *rt = runtimes.value(p.screenKey);
            if (!rt) {
                rt = new SimRuntime;
                rt->key = p.screenKey;
                rt->renderer = new FakeRenderer;
                runtimes.insert(p.screenKey, rt);
                fanout.addRenderer(p.screenKey, rt->renderer);
                // 修复后：播放中热插的新屏立即起播，超预算降级屏不播
                if (playingNow && !p.staticDegraded)
                    rt->renderer->play();
            }
            rt->source = p.source;
            rt->muted = p.muted;
            rt->visible = p.visible;
            rt->staticDegraded = p.staticDegraded;
        }
        for (auto it = runtimes.begin(); it != runtimes.end();) {
            if (!active.contains(it.key())) {
                fanout.removeRenderer(it.key());
                delete it.value()->renderer;
                delete it.value();
                it = runtimes.erase(it);
            } else {
                ++it;
            }
        }
        fanout.setPrimaryScreenKey(DisplayPlanner::resolveAudioScreenKey(topology, config.audioScreen));
    }

    void setScreenFile(const QString &key, const QString &path)
    {
        const ScreenDescriptor *d = topology.findByKey(key);
        const ScreenDescriptor *primary = topology.primary();
        if (!d)
            return;
        if (d->isPrimary || (primary && d->key == primary->key)) {
            config.defaultSource = path;
        } else {
            config.mode = DisplayMode::PerScreen;
            config.secondarySource = path;
            bool found = false;
            for (ScreenProfile &p : config.screens) {
                if (p.key == key) { p.source = path; found = true; break; }
            }
            if (!found) {
                ScreenProfile p;
                p.key = key;
                p.tier = d->tier;
                p.lastName = d->name;
                p.lastGeometry = d->geometry;
                p.source = path;
                config.screens.append(p);
            }
        }
        apply(topology);
    }

    void advanceFullscreen(bool active, qint64 delayMs = 500)
    {
        controller.setFullscreen(active, active ? QStringLiteral("mpv") : QString());
        fakeNow += delayMs;
        controller.evaluateNow();
    }
};

} // namespace

class TestMultiScreenSim : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void threeScreenCopyStartupAndPlaybackPolicy();
    void fourScreenPerScreenMixedSources();
    void hotplugAddFourthScreenWhilePlaying();
    void hotplugRemoveAndReinsertThirdScreen();
    void primaryScreenSwitchRetargetsAudio();
    void extendNegativeCoordinatesFourScreens();
    void backupExportImportPreservesFourScreenBindings();
    void sixScreenDecoderBudget();
    void rapidHotplugSwarm();
};

void TestMultiScreenSim::threeScreenCopyStartupAndPlaybackPolicy()
{
    SimHost host;
    host.config.mode = DisplayMode::Copy;
    host.config.defaultSource = QStringLiteral("/tmp/a.mp4");
    host.apply(topo3());
    QCOMPARE(host.runtimes.size(), 3);
    QCOMPARE(host.fanout.count(), 3);

    host.controller.requestPlay();
    host.controller.evaluateNow();
    for (SimRuntime *rt : host.runtimes)
        QCOMPARE(rt->renderer->plays, 1);

    int audible = 0;
    for (SimRuntime *rt : host.runtimes)
        if (!rt->muted) ++audible;
    QCOMPARE(audible, 1);

    host.advanceFullscreen(true);
    for (SimRuntime *rt : host.runtimes)
        QCOMPARE(rt->renderer->pauses, 1);
    host.advanceFullscreen(false, 1400);
    for (SimRuntime *rt : host.runtimes)
        QCOMPARE(rt->renderer->plays, 2);
}

void TestMultiScreenSim::fourScreenPerScreenMixedSources()
{
    SimHost host;
    host.config.mode = DisplayMode::PerScreen;
    host.config.defaultSource = QStringLiteral("/tmp/main.mp4");
    host.apply(topo4());
    host.setScreenFile(QStringLiteral("dell|u27|left"), QStringLiteral("/tmp/left.html"));
    host.setScreenFile(QStringLiteral("dell|u27|top"), QStringLiteral("/tmp/top.jpg"));
    host.setScreenFile(QStringLiteral("lg|27gp|right"), QStringLiteral("/tmp/right.mp4"));

    QCOMPARE(host.runtimes.size(), 4);
    QHash<QString, QString> sources;
    for (SimRuntime *rt : host.runtimes)
        sources.insert(rt->key, rt->source);
    QCOMPARE(sources.value(QStringLiteral("dell|u27|left")), QStringLiteral("/tmp/left.html"));
    QCOMPARE(sources.value(QStringLiteral("dell|u27|main")), QStringLiteral("/tmp/main.mp4"));
    QCOMPARE(sources.value(QStringLiteral("dell|u27|top")), QStringLiteral("/tmp/top.jpg"));
    QCOMPARE(sources.value(QStringLiteral("lg|27gp|right")), QStringLiteral("/tmp/right.mp4"));

    // 主屏单独换壁纸，不影响其他三屏
    host.setScreenFile(QStringLiteral("dell|u27|main"), QStringLiteral("/tmp/newmain.mp4"));
    sources.clear();
    for (SimRuntime *rt : host.runtimes)
        sources.insert(rt->key, rt->source);
    QCOMPARE(sources.value(QStringLiteral("dell|u27|main")), QStringLiteral("/tmp/newmain.mp4"));
    QCOMPARE(sources.value(QStringLiteral("dell|u27|left")), QStringLiteral("/tmp/left.html"));
    QCOMPARE(sources.value(QStringLiteral("dell|u27|top")), QStringLiteral("/tmp/top.jpg"));
    QCOMPARE(sources.value(QStringLiteral("lg|27gp|right")), QStringLiteral("/tmp/right.mp4"));
}

void TestMultiScreenSim::hotplugAddFourthScreenWhilePlaying()
{
    SimHost host;
    host.config.mode = DisplayMode::PerScreen;
    host.config.defaultSource = QStringLiteral("/tmp/main.mp4");
    host.config.secondarySource = QStringLiteral("/tmp/second.mp4");
    host.apply(topo3());
    host.controller.requestPlay();
    host.controller.evaluateNow();

    // 播放中插入第 4 块屏：新屏应立即进入播放，而不是等到下次策略切换
    host.apply(topo4());
    QCOMPARE(host.runtimes.size(), 4);
    QCOMPARE(host.fanout.count(), 4);
    SimRuntime *added = host.runtimes.value(QStringLiteral("lg|27gp|right"));
    QVERIFY(added);
    QCOMPARE(added->renderer->plays, 1);
    QCOMPARE(added->source, QStringLiteral("/tmp/second.mp4"));
}

void TestMultiScreenSim::hotplugRemoveAndReinsertThirdScreen()
{
    SimHost host;
    host.config.mode = DisplayMode::PerScreen;
    host.config.defaultSource = QStringLiteral("/tmp/main.mp4");
    host.apply(topo4());
    host.setScreenFile(QStringLiteral("dell|u27|top"), QStringLiteral("/tmp/top.mp4"));

    // 拔掉第 3 屏
    ScreenTopologySnapshot withoutTop;
    withoutTop.revision = 3;
    for (const ScreenDescriptor &d : topo4().screens)
        if (d.key != QStringLiteral("dell|u27|top"))
            withoutTop.screens.append(d);
    host.apply(withoutTop);
    QCOMPARE(host.runtimes.size(), 3);
    QCOMPARE(host.fanout.count(), 3);
    QVERIFY(!host.runtimes.contains(QStringLiteral("dell|u27|top")));

    // 插回第 3 屏：绑定壁纸自动恢复
    host.apply(topo4());
    QCOMPARE(host.runtimes.size(), 4);
    QCOMPARE(host.runtimes.value(QStringLiteral("dell|u27|top"))->source,
             QStringLiteral("/tmp/top.mp4"));
}

void TestMultiScreenSim::primaryScreenSwitchRetargetsAudio()
{
    SimHost host;
    host.config.mode = DisplayMode::Copy;
    host.config.defaultSource = QStringLiteral("/tmp/a.mp4");
    host.apply(topo4());
    QCOMPARE(host.fanout.primaryScreenKey(), QStringLiteral("dell|u27|main"));

    ScreenTopologySnapshot switched = topo4();
    for (ScreenDescriptor &d : switched.screens)
        d.isPrimary = (d.key == QStringLiteral("lg|27gp|right"));
    host.apply(switched);
    QCOMPARE(host.fanout.primaryScreenKey(), QStringLiteral("lg|27gp|right"));
    for (SimRuntime *rt : host.runtimes)
        QCOMPARE(rt->muted, rt->key != QStringLiteral("lg|27gp|right"));
}

void TestMultiScreenSim::extendNegativeCoordinatesFourScreens()
{
    SimHost host;
    host.config.mode = DisplayMode::Extend;
    host.config.defaultSource = QStringLiteral("/tmp/big.jpg");
    host.apply(topo4());

    const QRect u = host.topology.virtualDesktop();
    QCOMPARE(u, QRect(-1920, -1080, 6400, 2520));
    QVector<QRect> rects; // Qt5 没有 qHash(QRect)，用 QVector 线性去重
    for (SimRuntime *rt : host.runtimes) {
        const ScreenDescriptor *d = host.topology.findByKey(rt->key);
        QVERIFY(d);
        QCOMPARE(rt->source, QStringLiteral("/tmp/big.jpg"));
        const QRect sr = d->geometry.translated(-u.topLeft());
        QVERIFY(sr.x() >= 0 && sr.y() >= 0);
        QVERIFY(!rects.contains(sr)); // 4 屏拼接无重叠
        rects.append(sr);
    }
    QCOMPARE(rects.size(), 4);
}

void TestMultiScreenSim::backupExportImportPreservesFourScreenBindings()
{
    SimHost host;
    host.config.mode = DisplayMode::PerScreen;
    host.config.defaultSource = QStringLiteral("/tmp/main.mp4");
    host.apply(topo4());
    host.setScreenFile(QStringLiteral("dell|u27|left"), QStringLiteral("/tmp/left.html"));
    host.setScreenFile(QStringLiteral("dell|u27|top"), QStringLiteral("/tmp/top.jpg"));
    host.setScreenFile(QStringLiteral("lg|27gp|right"), QStringLiteral("/tmp/right.mp4"));

    const QString saved = QString::fromUtf8(ScreenConfigStore::serialize(host.config));
    QVERIFY(BackupCodec::sanitizeValue(QStringLiteral("WallPaper/ScreenProfiles"), saved)
            .contains(QLatin1String("\"version\":2")));

    // 模拟清空配置后从备份恢复
    SimHost restored;
    restored.config = ScreenConfigStore::migrateLegacy({});
    restored.apply(topo4());
    QMap<QString, QString> incoming;
    incoming.insert(QStringLiteral("WallPaper/ScreenProfiles"), saved);
    const BackupCodec::ApplyResult result =
        BackupCodec::applyIncoming({}, incoming, BackupCodec::GroupAll, false);
    ScreenConfig parsed;
    QVERIFY(ScreenConfigStore::parse(result.settings.value(QStringLiteral("WallPaper/ScreenProfiles")).toUtf8(), &parsed));
    restored.config = ScreenConfigStore::rebindConfig(parsed, topo4());
    restored.apply(topo4());

    const QHash<QString, QString> sources = ScreenConfigStore::sourcesFor(restored.config, topo4());
    QCOMPARE(sources.value(QStringLiteral("dell|u27|left")), QStringLiteral("/tmp/left.html"));
    QCOMPARE(sources.value(QStringLiteral("dell|u27|main")), QStringLiteral("/tmp/main.mp4"));
    QCOMPARE(sources.value(QStringLiteral("dell|u27|top")), QStringLiteral("/tmp/top.jpg"));
    QCOMPARE(sources.value(QStringLiteral("lg|27gp|right")), QStringLiteral("/tmp/right.mp4"));
}

void TestMultiScreenSim::sixScreenDecoderBudget()
{
    SimHost host;
    host.config.mode = DisplayMode::Copy;
    host.config.defaultSource = QStringLiteral("/tmp/4k.mp4");
    host.config.maxConcurrentVideoDecoders = 4;
    host.apply(topo6());
    QCOMPARE(host.runtimes.size(), 6);

    int active = 0, degraded = 0;
    for (SimRuntime *rt : host.runtimes) {
        if (rt->staticDegraded) ++degraded;
        else ++active;
        if (rt->key == QStringLiteral("v|m|s2"))
            QVERIFY(!rt->staticDegraded); // 主屏绝不降级
    }
    QCOMPARE(active, 4);
    QCOMPARE(degraded, 2);
}

void TestMultiScreenSim::rapidHotplugSwarm()
{
    SimHost host;
    host.config.mode = DisplayMode::PerScreen;
    host.config.defaultSource = QStringLiteral("/tmp/main.mp4");
    host.config.secondarySource = QStringLiteral("/tmp/second.mp4");
    host.apply(topo3());
    host.controller.requestPlay();
    host.controller.evaluateNow();

    for (int i = 0; i < 50; ++i) {
        const bool four = (i % 2 == 0);
        host.apply(four ? topo4() : topo3());
        QCOMPARE(host.runtimes.size(), four ? 4 : 3);
        QCOMPARE(host.fanout.count(), four ? 4 : 3);
    }
    QCOMPARE(host.controller.state(), PlaybackState::Playing);
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    TestMultiScreenSim tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_multiscreensim.moc"
