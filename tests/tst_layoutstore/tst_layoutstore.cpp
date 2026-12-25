/*
 * tst_layoutstore - 布局配置读写（锚点模型 + 旧 X/Y 迁移）单元测试
 */
#include <QtTest>
#include "runtime/layoutgeometry.h"
#include "runtime/layoutstore.h"
#include "ini/inimanager.h"

using namespace LayoutGeometry;

class TstLayoutStore : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void prefixAndDisplayName();
    void defaultSettingsAndRoundTrip();
    void legacyMigration();
    void invalidAnchorFallsBackToLegacy();
    void savePlaceRoundTripAndLegacyKeys();
    void offsetClampedOnLoad();
    void storedSizeDefaultsAndOverrides();
    void storedVisibleDefault();
    void resolveOnScreenUsesAnchorAndMargin();
};

void TstLayoutStore::init()
{
    IniManager::instance()->clear();
    IniManager::instance()->sync();
}

void TstLayoutStore::prefixAndDisplayName()
{
    QCOMPARE(LayoutStore::prefixFor(WidgetKind::Time), QStringLiteral("TimeDisplay"));
    QCOMPARE(LayoutStore::prefixFor(WidgetKind::Cpu), QStringLiteral("CpuDisplay"));
    QCOMPARE(LayoutStore::prefixFor(WidgetKind::Memory), QStringLiteral("MemoryDisplay"));
    QCOMPARE(LayoutStore::prefixFor(WidgetKind::Network), QStringLiteral("NetworkDisplay"));
    QCOMPARE(LayoutStore::prefixFor(WidgetKind::AudioVisualizer), QStringLiteral("AudioDisplay"));
    QCOMPARE(LayoutStore::displayName(WidgetKind::Time), QStringLiteral("时间"));
    QCOMPARE(LayoutStore::displayName(WidgetKind::Cpu), QStringLiteral("CPU"));
    QCOMPARE(LayoutStore::displayName(WidgetKind::Memory), QStringLiteral("内存"));
    QCOMPARE(LayoutStore::displayName(WidgetKind::Network), QStringLiteral("网速"));
    QCOMPARE(LayoutStore::displayName(WidgetKind::AudioVisualizer), QStringLiteral("音频"));
}

void TstLayoutStore::defaultSettingsAndRoundTrip()
{
    LayoutSettings s = LayoutStore::loadSettings();
    QVERIFY(s.snapToGrid);
    QCOMPARE(s.gridSize, 8);
    QCOMPARE(s.safeMargin, 24);

    LayoutSettings custom;
    custom.snapToGrid = false;
    custom.gridSize = 16;
    custom.safeMargin = 200;
    LayoutStore::saveSettings(custom);

    IniManager *ini = IniManager::instance();
    QCOMPARE(ini->value("Layout/Version").toInt(), 2);
    QCOMPARE(ini->value("Layout/SnapToGrid").toBool(), false);
    QCOMPARE(ini->value("Layout/GridSize").toInt(), 16);
    QCOMPARE(ini->value("Layout/SafeMargin").toInt(), 200);

    s = LayoutStore::loadSettings();
    QVERIFY(!s.snapToGrid);
    QCOMPARE(s.gridSize, 16);
    QCOMPARE(s.safeMargin, 200);

    // 非法网格尺寸归一为 8，安全边距限制在 0–200
    custom.gridSize = 7;
    custom.safeMargin = 999;
    LayoutStore::saveSettings(custom);
    s = LayoutStore::loadSettings();
    QCOMPARE(s.gridSize, 8);
    QCOMPARE(s.safeMargin, 200);
    QCOMPARE(ini->value("Layout/GridSize").toInt(), 8);
    QCOMPARE(ini->value("Layout/SafeMargin").toInt(), 200);
}

void TstLayoutStore::legacyMigration()
{
    IniManager *ini = IniManager::instance();

    // 无配置：各控件默认布局
    QCOMPARE(LayoutStore::loadPlace(WidgetKind::Time), defaultPlace(WidgetKind::Time));
    QCOMPARE(LayoutStore::loadPlace(WidgetKind::Cpu), defaultPlace(WidgetKind::Cpu));
    QCOMPARE(LayoutStore::loadPlace(WidgetKind::Memory), defaultPlace(WidgetKind::Memory));
    QCOMPARE(LayoutStore::loadPlace(WidgetKind::Network), defaultPlace(WidgetKind::Network));

    // 旧配置 X/Y 非零：迁移成左上锚点 + 旧值
    ini->setValue("TimeDisplay/X", 111);
    ini->setValue("TimeDisplay/Y", 222);
    const Place p = LayoutStore::loadPlace(WidgetKind::Time);
    QCOMPARE(p.anchor, Anchor::TopLeft);
    QCOMPARE(p.offsetX, 111);
    QCOMPARE(p.offsetY, 222);

    // 旧配置 0,0 哨兵：迁移成默认布局
    ini->setValue("CpuDisplay/X", 0);
    ini->setValue("CpuDisplay/Y", 0);
    QCOMPARE(LayoutStore::loadPlace(WidgetKind::Cpu), defaultPlace(WidgetKind::Cpu));
}

void TstLayoutStore::invalidAnchorFallsBackToLegacy()
{
    IniManager *ini = IniManager::instance();
    ini->setValue("NetworkDisplay/Anchor", QStringLiteral("nope"));
    ini->setValue("NetworkDisplay/X", 130);
    ini->setValue("NetworkDisplay/Y", 260);
    const Place p = LayoutStore::loadPlace(WidgetKind::Network);
    QCOMPARE(p.anchor, Anchor::TopLeft);
    QCOMPARE(p.offsetX, 130);
    QCOMPARE(p.offsetY, 260);
}

void TstLayoutStore::savePlaceRoundTripAndLegacyKeys()
{
    IniManager *ini = IniManager::instance();
    LayoutStore::savePlace(WidgetKind::Cpu, Place{ Anchor::TopRight, 10, 20 }, QPoint(700, 30));

    QCOMPARE(ini->value("CpuDisplay/Anchor").toString(), QStringLiteral("tr"));
    QCOMPARE(ini->value("CpuDisplay/OffsetX").toInt(), 10);
    QCOMPARE(ini->value("CpuDisplay/OffsetY").toInt(), 20);
    QCOMPARE(ini->value("CpuDisplay/X").toInt(), 700);
    QCOMPARE(ini->value("CpuDisplay/Y").toInt(), 30);
    QCOMPARE(ini->value("Layout/Version").toInt(), 2);

    const Place loaded = LayoutStore::loadPlace(WidgetKind::Cpu);
    QCOMPARE(loaded.anchor, Anchor::TopRight);
    QCOMPARE(loaded.offsetX, 10);
    QCOMPARE(loaded.offsetY, 20);

    // 中锚点允许负偏移
    LayoutStore::savePlace(WidgetKind::Time, Place{ Anchor::MiddleCenter, -5, 6 }, QPoint(1, 2));
    QCOMPARE(ini->value("TimeDisplay/Anchor").toString(), QStringLiteral("mc"));
    QCOMPARE(ini->value("TimeDisplay/OffsetX").toInt(), -5);
    QCOMPARE(ini->value("TimeDisplay/OffsetY").toInt(), 6);
    const Place t = LayoutStore::loadPlace(WidgetKind::Time);
    QCOMPARE(t.anchor, Anchor::MiddleCenter);
    QCOMPARE(t.offsetX, -5);
    QCOMPARE(t.offsetY, 6);
}

void TstLayoutStore::offsetClampedOnLoad()
{
    IniManager *ini = IniManager::instance();
    ini->setValue("MemoryDisplay/Anchor", QStringLiteral("br"));
    ini->setValue("MemoryDisplay/OffsetX", 999999);
    ini->setValue("MemoryDisplay/OffsetY", -999999);
    const Place p = LayoutStore::loadPlace(WidgetKind::Memory);
    QCOMPARE(p.anchor, Anchor::BottomRight);
    QCOMPARE(p.offsetX, 10000);
    QCOMPARE(p.offsetY, -10000);
}

void TstLayoutStore::storedSizeDefaultsAndOverrides()
{
    IniManager *ini = IniManager::instance();
    QCOMPARE(LayoutStore::storedSize(WidgetKind::Time), QSize(460, 108));
    QCOMPARE(LayoutStore::storedSize(WidgetKind::Cpu), QSize(224, 144));
    QCOMPARE(LayoutStore::storedSize(WidgetKind::Memory), QSize(224, 144));
    QCOMPARE(LayoutStore::storedSize(WidgetKind::Network), QSize(460, 112));
    QCOMPARE(LayoutStore::storedSize(WidgetKind::AudioVisualizer), QSize(560, 160));
    QCOMPARE(LayoutStore::storedSize(WidgetKind::AudioVisualizer), LayoutStore::defaultSize(WidgetKind::AudioVisualizer));

    // 音频控件显式宽高覆盖默认
    ini->setValue("AudioDisplay/Width", 640);
    ini->setValue("AudioDisplay/Height", 180);
    QCOMPARE(LayoutStore::storedSize(WidgetKind::AudioVisualizer), QSize(640, 180));

    // 时间卡按字号缩放
    ini->setValue("TimeDisplay/FontSize", 50);
    QCOMPARE(LayoutStore::storedSize(WidgetKind::Time), QSize(920, 216));

    // 显式宽高优先
    ini->setValue("TimeDisplay/Width", 520);
    ini->setValue("TimeDisplay/Height", 130);
    QCOMPARE(LayoutStore::storedSize(WidgetKind::Time), QSize(520, 130));

    ini->setValue("CpuDisplay/Width", 300);
    ini->setValue("CpuDisplay/Height", 180);
    QCOMPARE(LayoutStore::storedSize(WidgetKind::Cpu), QSize(300, 180));
}

void TstLayoutStore::storedVisibleDefault()
{
    IniManager *ini = IniManager::instance();
    QVERIFY(!LayoutStore::storedVisible(WidgetKind::Time));
    ini->setValue("TimeDisplay/Visible", true);
    QVERIFY(LayoutStore::storedVisible(WidgetKind::Time));
    QVERIFY(!LayoutStore::storedVisible(WidgetKind::Cpu));
}

void TstLayoutStore::resolveOnScreenUsesAnchorAndMargin()
{
    IniManager *ini = IniManager::instance();
    const QRect screen(0, 0, 1920, 1080);
    LayoutStore::savePlace(WidgetKind::Time, Place{ Anchor::BottomRight, 50, 100 }, QPoint(0, 0));
    ini->setValue("TimeDisplay/Width", 460);
    ini->setValue("TimeDisplay/Height", 108);
    QCOMPARE(LayoutStore::resolveOnScreen(WidgetKind::Time, QSize(460, 108), screen),
             QRect(1920 - 460 - 50, 1080 - 108 - 100, 460, 108));

    // 超大偏移被安全边距钳制在屏幕内
    LayoutStore::savePlace(WidgetKind::Time, Place{ Anchor::BottomRight, 2000, 2000 }, QPoint(0, 0));
    const QRect clamped = LayoutStore::resolveOnScreen(WidgetKind::Time, QSize(460, 108), screen);
    QCOMPARE(clamped.topLeft(), QPoint(24, 24));
}

QTEST_GUILESS_MAIN(TstLayoutStore)
#include "tst_layoutstore.moc"
