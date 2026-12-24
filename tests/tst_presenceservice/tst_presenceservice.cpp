#include <QtTest>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "presenceparse.h"

using namespace PresenceParse;

class TestPresenceService : public QObject
{
    Q_OBJECT

private:
    static void writeFile(const QString &path, const QByteArray &content)
    {
        QFile f(path);
        QVERIFY2(f.open(QIODevice::WriteOnly | QIODevice::Text), qPrintable(path));
        f.write(content);
        f.close();
    }

    static QByteArray psDir(const QString &root, const QString &name)
    {
        return (root + QLatin1Char('/') + name).toUtf8();
    }

    static void makeBattery(const QString &root, const QString &name,
                            const QByteArray &status, const QByteArray &capacity,
                            const QByteArray &scope = QByteArray(),
                            const QByteArray &type = QByteArray("Battery"))
    {
        const QString dir = root + QLatin1Char('/') + name;
        QVERIFY(QDir().mkpath(dir));
        if (!type.isEmpty())
            writeFile(dir + "/type", type);
        if (!scope.isEmpty())
            writeFile(dir + "/scope", scope);
        if (!status.isEmpty())
            writeFile(dir + "/status", status);
        if (!capacity.isEmpty())
            writeFile(dir + "/capacity", capacity);
    }

private slots:
    void fullscreenStateDetection()
    {
        QVERIFY(hasFullscreenState({ "_NET_WM_STATE_FULLSCREEN" }));
        QVERIFY(hasFullscreenState({ "_NET_WM_STATE_ABOVE", "_NET_WM_STATE_FULLSCREEN" }));
        QVERIFY(!hasFullscreenState({ "_NET_WM_STATE_MAXIMIZED_VERT" }));
        QVERIFY(!hasFullscreenState(QStringList()));
        // 仅完整原子名匹配
        QVERIFY(!hasFullscreenState({ "_NET_WM_STATE_FULLSCREEN_FAKE" }));
    }

    void excludedWindowTypes()
    {
        QVERIFY(isExcludedWindowType({ "_NET_WM_WINDOW_TYPE_DESKTOP" }));
        QVERIFY(isExcludedWindowType({ "_NET_WM_WINDOW_TYPE_DOCK" }));
        QVERIFY(isExcludedWindowType({ "_NET_WM_WINDOW_TYPE_NORMAL", "_NET_WM_WINDOW_TYPE_DESKTOP" }));
        QVERIFY(!isExcludedWindowType({ "_NET_WM_WINDOW_TYPE_NORMAL" }));
        QVERIFY(!isExcludedWindowType(QStringList()));
    }

    void evaluateFullscreenWindowRules()
    {
        FullscreenWindowInfo info = evaluateFullscreenWindow(true, false, { "_NET_WM_WINDOW_TYPE_NORMAL" }, "Steam");
        QVERIFY(info.fullscreen);
        QVERIFY(!info.own);
        QVERIFY(!info.excluded);
        QCOMPARE(info.appName, QStringLiteral("Steam"));

        // 非全屏
        QVERIFY(!evaluateFullscreenWindow(false, false, {}, "Steam").fullscreen);
        // 本程序自己的窗口（桌面层）即使带全屏标记也不触发
        QVERIFY(!evaluateFullscreenWindow(true, true, {}, "fantascene").fullscreen);
        QVERIFY(evaluateFullscreenWindow(true, true, {}, "fantascene").own);
        // 桌面/停靠窗口排除
        QVERIFY(!evaluateFullscreenWindow(true, false, { "_NET_WM_WINDOW_TYPE_DESKTOP" }, "desktop").fullscreen);
        QVERIFY(!evaluateFullscreenWindow(true, false, { "_NET_WM_WINDOW_TYPE_DOCK" }, "panel").fullscreen);
    }

    void appDisplayName()
    {
        QCOMPARE(displayNameForApp("Steam", "steam"), QStringLiteral("Steam"));
        QCOMPARE(displayNameForApp("  ", "  mpv  "), QStringLiteral("mpv"));
        QCOMPARE(displayNameForApp("org.telegram.desktop", "telegram"), QStringLiteral("org.telegram"));
        QCOMPARE(displayNameForApp(QString::fromLatin1("instance\0class", 14), "x"), QStringLiteral("instance"));
        QCOMPARE(displayNameForApp("", ""), QString());
    }

    void autoPauseAppList()
    {
        QVERIFY(defaultAutoPauseKeywords().contains("zoom"));
        QVERIFY(defaultAutoPauseKeywords().contains("wemeet"));
        QVERIFY(defaultAutoPauseKeywords().contains("steam"));

        QVERIFY(appMatchesAutoPauseList("wemeet"));
        QVERIFY(appMatchesAutoPauseList("腾讯会议"));
        QVERIFY(appMatchesAutoPauseList("Zoom"));
        QVERIFY(appMatchesAutoPauseList("zoom"));
        QVERIFY(appMatchesAutoPauseList("Feishu"));
        QVERIFY(appMatchesAutoPauseList("Lark"));
        QVERIFY(appMatchesAutoPauseList("Microsoft Teams"));
        QVERIFY(appMatchesAutoPauseList("obs"));
        QVERIFY(appMatchesAutoPauseList("Steam"));
        QVERIFY(!appMatchesAutoPauseList("firefox"));
        QVERIFY(!appMatchesAutoPauseList(""));
        QVERIFY(!appMatchesAutoPauseList("   "));
        // 用户额外列表
        QVERIFY(appMatchesAutoPauseList("MyGame", { "mygame" }));
        QVERIFY(!appMatchesAutoPauseList("MyGame", { "othergame" }));
    }

    void parsePowerSupplyMissingDir()
    {
        const BatteryReadings r = parsePowerSupplyDir("/definitely/not/existing/power_supply_dir");
        QVERIFY(!r.found);
        QCOMPARE(r.percent, -1);
    }

    void parsePowerSupplyOnlyAcAdapter()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();
        QVERIFY(QDir().mkpath(root + "/AC"));
        writeFile(root + "/AC/type", "Mains");
        writeFile(root + "/AC/online", "1");
        const BatteryReadings r = parsePowerSupplyDir(root);
        QVERIFY(!r.found);
    }

    void parsePowerSupplyDischarging()
    {
        QTemporaryDir tmp;
        const QString root = tmp.path();
        makeBattery(root, "BAT0", "Discharging", "38");
        const BatteryReadings r = parsePowerSupplyDir(root);
        QVERIFY(r.found);
        QVERIFY(r.onBattery);
        QVERIFY(!r.charging);
        QCOMPARE(r.percent, 38);
    }

    void parsePowerSupplyChargingAndFull()
    {
        QTemporaryDir tmp;
        const QString root = tmp.path();
        makeBattery(root, "BAT0", "Charging", "80");
        BatteryReadings r = parsePowerSupplyDir(root);
        QVERIFY(r.found);
        QVERIFY(!r.onBattery);
        QVERIFY(r.charging);
        QCOMPARE(r.percent, 80);

        QDir(root + "/BAT0").removeRecursively();
        makeBattery(root, "BAT0", "Full", "100");
        r = parsePowerSupplyDir(root);
        QVERIFY(r.found);
        QVERIFY(!r.onBattery);
        QVERIFY(r.charging);
        QCOMPARE(r.percent, 100);
    }

    void parsePowerSupplyMultipleBatteries()
    {
        QTemporaryDir tmp;
        const QString root = tmp.path();
        makeBattery(root, "BAT0", "Discharging", "60");
        makeBattery(root, "BAT1", "Discharging", "40");
        makeBattery(root, "BAT2", "Discharging", "abc"); // 无效容量不参与平均
        BatteryReadings r = parsePowerSupplyDir(root);
        QVERIFY(r.found);
        QVERIFY(r.onBattery);
        QCOMPARE(r.percent, 50);

        // 一块放电一块充电 → 视为使用电池
        makeBattery(root, "BAT2", "Charging", "100");
        r = parsePowerSupplyDir(root);
        QVERIFY(r.found);
        QVERIFY(r.onBattery);
        QCOMPARE(r.percent, 67); // (60+40+100)/3 = 66.67 → 67
    }

    void parsePowerSupplySkipsPeripheralBattery()
    {
        QTemporaryDir tmp;
        const QString root = tmp.path();
        // 外设电池（scope=Device）必须跳过，否则鼠标电量会污染系统电池
        makeBattery(root, "BAT0", "Discharging", "70");
        makeBattery(root, "BAT1", "Discharging", "10", "Device");
        makeBattery(root, "battery_mouse", "Discharging", "5", "Device");
        const BatteryReadings r = parsePowerSupplyDir(root);
        QVERIFY(r.found);
        QVERIFY(r.onBattery);
        QCOMPARE(r.percent, 70);

        // 只有外设电池 → 视为无电池
        QTemporaryDir tmp2;
        makeBattery(tmp2.path(), "BAT1", "Discharging", "10", "Device");
        QVERIFY(!parsePowerSupplyDir(tmp2.path()).found);
    }

    void parsePowerSupplyBadCapacityOnly()
    {
        QTemporaryDir tmp;
        makeBattery(tmp.path(), "BAT0", "Discharging", "not-a-number");
        const BatteryReadings r = parsePowerSupplyDir(tmp.path());
        QVERIFY(r.found);
        QVERIFY(r.onBattery);
        QCOMPARE(r.percent, -1);
    }

    void parsePowerSupplyClampsCapacity()
    {
        QTemporaryDir tmp;
        makeBattery(tmp.path(), "BAT0", "Discharging", "150");
        QCOMPARE(parsePowerSupplyDir(tmp.path()).percent, 100);
        QDir(tmp.path() + "/BAT0").removeRecursively();
        makeBattery(tmp.path(), "BAT0", "Discharging", "-5");
        QCOMPARE(parsePowerSupplyDir(tmp.path()).percent, 0);
    }

    void parsePowerSupplyIgnoresNonBatteryType()
    {
        QTemporaryDir tmp;
        // 名字像 BAT 但 type 是 Mains 的目录不应当作电池
        makeBattery(tmp.path(), "BAT9", "Discharging", "55", QByteArray(), "Mains");
        QVERIFY(!parsePowerSupplyDir(tmp.path()).found);
    }

    void parseUPowerDisplayValues()
    {
        BatteryReadings r = parseUPowerDisplay(false, true, 38.0, 2);
        QVERIFY(!r.found);
        QCOMPARE(r.percent, -1);

        r = parseUPowerDisplay(true, true, 38.4, 2);
        QVERIFY(r.found);
        QVERIFY(r.onBattery);
        QVERIFY(!r.charging);
        QCOMPARE(r.percent, 38);

        QCOMPARE(parseUPowerDisplay(true, true, 38.6, 2).percent, 39);
        QVERIFY(parseUPowerDisplay(true, false, 80.0, 1).charging);
        QVERIFY(!parseUPowerDisplay(true, false, 100.0, 4).charging);
        QCOMPARE(parseUPowerDisplay(true, false, -1.0, 4).percent, -1);
        QCOMPARE(parseUPowerDisplay(true, false, 200.0, 2).percent, 100);
    }

    void parseLockedPropertyValues()
    {
        QVERIFY(parseLockedProperty({ { "Locked", true } }, false));
        QVERIFY(!parseLockedProperty({ { "Locked", false } }, true));
        QVERIFY(parseLockedProperty({ { "Other", 1 } }, true));
        QVERIFY(!parseLockedProperty({}, false));
    }

    void backendSelection()
    {
        // 114 实测：X11 会话 + xcb 平台
        QCOMPARE(chooseFullscreenBackend("x11", "xcb", true, false, "ubuntu"),
                 FullscreenBackend::X11);
        QCOMPARE(chooseFullscreenBackend("", "xcb", false, false, ""),
                 FullscreenBackend::X11);
        QCOMPARE(chooseFullscreenBackend("x11", "wayland", false, false, ""),
                 FullscreenBackend::X11);
        // Wayland：无 KWin 脚本时明确不支持（不静默假装生效）
        QCOMPARE(chooseFullscreenBackend("wayland", "wayland", false, false, "KDE"),
                 FullscreenBackend::Unsupported);
        QCOMPARE(chooseFullscreenBackend("wayland", "wayland", true, false, "GNOME"),
                 FullscreenBackend::Unsupported);
        QCOMPARE(chooseFullscreenBackend("wayland", "wayland", true, true, "GNOME"),
                 FullscreenBackend::Unsupported);
        QCOMPARE(chooseFullscreenBackend("wayland", "wayland", true, true, "KDE"),
                 FullscreenBackend::KWinScript);
        QCOMPARE(chooseFullscreenBackend("wayland", "wayland", true, true, "Deepin"),
                 FullscreenBackend::KWinScript);
        // 无显示环境（纯 tty / 测试）
        QCOMPARE(chooseFullscreenBackend("tty", "offscreen", false, false, ""),
                 FullscreenBackend::Unsupported);
    }

    void backendDisplayNames()
    {
        QCOMPARE(backendDisplayName(FullscreenBackend::X11), QStringLiteral("X11"));
        QCOMPARE(backendDisplayName(FullscreenBackend::KWinScript), QStringLiteral("KWin"));
        QCOMPARE(backendDisplayName(FullscreenBackend::Unsupported), QStringLiteral("Unsupported"));
    }

    void batteryReadingsEquality()
    {
        BatteryReadings a;
        BatteryReadings b;
        QVERIFY(a == b);
        b.found = true;
        QVERIFY(a != b);
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    TestPresenceService tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_presenceservice.moc"
