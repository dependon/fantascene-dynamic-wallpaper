/*
 * tst_monitorformat - 桌面四控件格式化与数据层纯逻辑单元测试
 *
 * 覆盖：速度单位换算(含 GB/s)、型号精简、网络回环过滤与负差值钳制、
 *       内存 MemAvailable 同口径统计、时间智能分栏与自定义格式、
 *       星期文本、卡片文字对比度保护。
 */

#include <QtTest>
#include "monitorformat.h"
#include "monitorpaint.h"

class TstMonitorFormat : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void speedFormat_data();
    void speedFormat();
    void cpuModelShorten_data();
    void cpuModelShorten();
    void networkDeltaAndLoopback();
    void netDevLineParsing();
    void memoryStatsConsistent();
    void timeFormatSplitAndCustom_data();
    void timeFormatSplitAndCustom();
    void weekdayNames();
    void readableTextOnCard();
    void smoothPathGeometry();
    void accentColorForBackground();
};

void TstMonitorFormat::speedFormat_data()
{
    QTest::addColumn<double>("kbs");
    QTest::addColumn<QString>("number");
    QTest::addColumn<QString>("unit");

    QTest::newRow("zero") << 0.0 << QStringLiteral("0.0") << QStringLiteral("KB/s");
    QTest::newRow("negative-clamped") << -120.0 << QStringLiteral("0.0") << QStringLiteral("KB/s");
    QTest::newRow("small-kb") << 8.64 << QStringLiteral("8.6") << QStringLiteral("KB/s");
    QTest::newRow("large-kb-no-decimal") << 512.0 << QStringLiteral("512") << QStringLiteral("KB/s");
    QTest::newRow("one-mb-boundary") << 1024.0 << QStringLiteral("1.00") << QStringLiteral("MB/s");
    QTest::newRow("mid-mb") << 8.64 * 1024.0 << QStringLiteral("8.64") << QStringLiteral("MB/s");
    QTest::newRow("one-gb-boundary") << 1048576.0 << QStringLiteral("1.00") << QStringLiteral("GB/s");
    QTest::newRow("multi-gb") << 2.5 * 1048576.0 << QStringLiteral("2.50") << QStringLiteral("GB/s");
}

void TstMonitorFormat::speedFormat()
{
    QFETCH(double, kbs);
    QFETCH(QString, number);
    QFETCH(QString, unit);
    const MonitorFormat::SpeedText s = MonitorFormat::formatSpeed(kbs);
    QCOMPARE(s.number, number);
    QCOMPARE(s.unit, unit);
    QCOMPARE(MonitorFormat::formatSpeedText(kbs), number + QStringLiteral(" ") + unit);
}

void TstMonitorFormat::cpuModelShorten_data()
{
    QTest::addColumn<QString>("raw");
    QTest::addColumn<QString>("expected");
    QTest::newRow("intel-i7") << QStringLiteral("Intel(R) Core(TM) i7-10700K CPU @ 3.80GHz") << QStringLiteral("Core i7-10700K");
    QTest::newRow("intel-ryzen-free-i5") << QStringLiteral("Intel(R) Core(TM) i5-1240P") << QStringLiteral("Core i5-1240P");
    QTest::newRow("amd-ryzen") << QStringLiteral("AMD Ryzen 7 5800X 8-Core Processor") << QStringLiteral("Ryzen 7 5800X");
    QTest::newRow("xeon") << QStringLiteral("Intel(R) Xeon(R) Gold 6230R CPU @ 2.10GHz") << QStringLiteral("Xeon Gold 6230R");
    QTest::newRow("arm") << QStringLiteral("Cortex-A72") << QStringLiteral("Cortex-A72");
    QTest::newRow("empty") << QString() << QStringLiteral("CPU");
    QTest::newRow("blank") << QStringLiteral("   ") << QStringLiteral("CPU");
}

void TstMonitorFormat::cpuModelShorten()
{
    QFETCH(QString, raw);
    QFETCH(QString, expected);
    QCOMPARE(MonitorFormat::shortCpuModel(raw), expected);
}

void TstMonitorFormat::networkDeltaAndLoopback()
{
    QCOMPARE(MonitorFormat::networkDeltaKbps(11264, 10240), 1.0);
    QCOMPARE(MonitorFormat::networkDeltaKbps(10240, 10240), 0.0);
    QCOMPARE(MonitorFormat::networkDeltaKbps(100, 999999), 0.0); // 计数器重置回退
    QVERIFY(MonitorFormat::isLoopbackInterface(QStringLiteral("lo")));
    QVERIFY(MonitorFormat::isLoopbackInterface(QStringLiteral("lo0")));
    QVERIFY(MonitorFormat::isLoopbackInterface(QStringLiteral(" lo ")));
    QVERIFY(!MonitorFormat::isLoopbackInterface(QStringLiteral("eth0")));
    QVERIFY(!MonitorFormat::isLoopbackInterface(QStringLiteral("wlan0")));
}

void TstMonitorFormat::netDevLineParsing()
{
    // 模拟 /proc/net/dev：每行冒号后 16 个字段，rx bytes 在第 0 位，tx bytes 在第 8 位
    const QString loLine = QStringLiteral("    lo: 9999999 1000 0 0 0 0 0 0 9999999 1000 0 0 0 0 0 0");
    const QString ethLine = QStringLiteral("  eth0: 102400 500 0 0 0 0 0 0 204800 600 0 0 0 0 0 0");
    const QString wlanLine = QStringLiteral("  wlan0: 1024 10 0 0 0 0 0 0 2048 10 0 0 0 0 0 0");
    qint64 rx = 0, tx = 0;
    QVERIFY(!MonitorFormat::addNetDevLine(loLine, rx, tx)); // lo 跳过
    QCOMPARE(rx, 0);
    QCOMPARE(tx, 0);
    QVERIFY(MonitorFormat::addNetDevLine(ethLine, rx, tx));
    QVERIFY(MonitorFormat::addNetDevLine(wlanLine, rx, tx));
    QCOMPARE(rx, 102400 + 1024);
    QCOMPARE(tx, 204800 + 2048);

    // 畸形/残缺行不污染累计
    QVERIFY(!MonitorFormat::addNetDevLine(QStringLiteral("garbage"), rx, tx));
    QVERIFY(!MonitorFormat::addNetDevLine(QStringLiteral("  eth1: 1 2 3"), rx, tx));
    QCOMPARE(rx, 102400 + 1024);
}

void TstMonitorFormat::memoryStatsConsistent()
{
    // 16 GiB 总内存，可用 10 GiB -> 已用 6 GiB / 37.5%，GB 字符串与百分比同源
    const qint64 totalKb = 16LL * 1024 * 1024;
    const qint64 availKb = 10LL * 1024 * 1024;
    const MonitorFormat::MemoryStats s = MonitorFormat::computeMemoryStats(totalKb, availKb);
    QCOMPARE(s.percent, 37.5);
    QCOMPARE(s.usedGb, 6.0);
    QCOMPARE(s.availGb, 10.0);
    QCOMPARE(s.totalGb, 16.0);
    QCOMPARE(MonitorFormat::memoryInfoString(s), QStringLiteral("6.0GB/16.0GB"));

    // 异常数据：可用大于总量时夹紧到 100% 总量，不出现负已用
    const MonitorFormat::MemoryStats bad = MonitorFormat::computeMemoryStats(totalKb, totalKb * 2);
    QCOMPARE(bad.percent, 0.0);
    QCOMPARE(bad.usedGb, 0.0);
    // 可用为负时按 0 可用处理 -> 100%
    const MonitorFormat::MemoryStats neg = MonitorFormat::computeMemoryStats(totalKb, -5);
    QCOMPARE(neg.percent, 100.0);
    // 总量为 0 时安全归零
    QCOMPARE(MonitorFormat::computeMemoryStats(0, 100).percent, 0.0);
}

void TstMonitorFormat::timeFormatSplitAndCustom_data()
{
    QTest::addColumn<QString>("fmt");
    QTest::addColumn<bool>("split");
    QTest::addColumn<bool>("hasSec");
    QTest::addColumn<QString>("clock");
    QTest::addColumn<QString>("sec");
    QTest::addColumn<QString>("full");

    // 2026-12-24 是星期四
    QTest::newRow("default-legacy") << QStringLiteral("yyyy-MM-dd HH:mm:ss") << true << true
        << QStringLiteral("20:13") << QStringLiteral(":42") << QStringLiteral("2026-12-24 20:13:42");
    QTest::newRow("new-default") << QStringLiteral("HH:mm:ss") << true << true
        << QStringLiteral("20:13") << QStringLiteral(":42") << QStringLiteral("2026-12-24 20:13:42");
    QTest::newRow("empty-default") << QString() << true << true
        << QStringLiteral("20:13") << QStringLiteral(":42") << QStringLiteral("2026-12-24 20:13:42");
    QTest::newRow("hm-with-date") << QStringLiteral("yyyy-MM-dd HH:mm") << true << false
        << QStringLiteral("20:13") << QString() << QStringLiteral("2026-12-24 20:13:42");
    QTest::newRow("custom-date-only") << QStringLiteral("yyyy-MM-dd") << false << false
        << QString() << QString() << QStringLiteral("2026-12-24");
}

void TstMonitorFormat::timeFormatSplitAndCustom()
{
    QFETCH(QString, fmt);
    QFETCH(bool, split);
    QFETCH(bool, hasSec);
    QFETCH(QString, clock);
    QFETCH(QString, sec);
    QFETCH(QString, full);

    const QDateTime dt(QDate(2026, 12, 24), QTime(20, 13, 42));
    const MonitorFormat::TimeText t = MonitorFormat::formatTime(dt, fmt);
    QCOMPARE(t.split, split);
    QCOMPARE(t.showSeconds, hasSec);
    QCOMPARE(t.clock, clock);
    QCOMPARE(t.seconds, sec);
    QCOMPARE(t.full, full);
    if (split) {
        QCOMPARE(t.date, QStringLiteral("2026年12月24日"));
        QCOMPARE(t.weekday, QStringLiteral("星期四"));
    }
}

void TstMonitorFormat::weekdayNames()
{
    QCOMPARE(MonitorFormat::weekdayText(1), QStringLiteral("星期一"));
    QCOMPARE(MonitorFormat::weekdayText(7), QStringLiteral("星期日"));
    QCOMPARE(MonitorFormat::weekdayText(0), QString());
    QCOMPARE(MonitorFormat::weekdayText(8), QString());
}

void TstMonitorFormat::readableTextOnCard()
{
    const QColor white(255, 255, 255);
    const QColor darkCard(15, 22, 36);
    const QColor whiteCard(255, 255, 255);
    // 深色卡片白字对比充足，保持原色
    QCOMPARE(MonitorFormat::readableTextColor(white, darkCard, true), white);
    // 白色背景卡片配白字会看不见 -> 自动回退深色字
    const QColor fixed = MonitorFormat::readableTextColor(white, whiteCard, true);
    QVERIFY(fixed != white);
    QVERIFY(MonitorFormat::relativeLuminance(fixed) < 0.05);
    // 无卡片模式不强制替换（由文字光晕负责可读性）
    QCOMPARE(MonitorFormat::readableTextColor(white, whiteCard, false), white);
}

void TstMonitorFormat::smoothPathGeometry()
{
    // 空输入与单点输入安全处理
    QVERIFY(MonitorPaint::smoothLinePath(QVector<QPointF>()).isEmpty());
    QVector<QPointF> one{ QPointF(10, 20) };
    const QPainterPath singlePath = MonitorPaint::smoothLinePath(one);
    QCOMPARE(singlePath.elementCount(), 1);

    // 多点平滑路径：起点/终点精确经过首尾采样点，横向包围盒不越界
    QVector<QPointF> pts;
    for (int i = 0; i < 12; ++i) {
        pts.append(QPointF(i * 20.0, 10.0 + (i % 3) * 15.0));
    }
    const QPainterPath path = MonitorPaint::smoothLinePath(pts);
    QVERIFY(!path.isEmpty());
    QVERIFY(path.elementCount() >= pts.size()); // moveTo + 每段 cubicTo 4 个元素
    const QPainterPath::Element first = path.elementAt(0);
    const QPainterPath::Element last = path.elementAt(path.elementCount() - 1);
    QCOMPARE(first.x, pts.first().x());
    QCOMPARE(first.y, pts.first().y());
    QCOMPARE(last.x, pts.last().x());
    QCOMPARE(last.y, pts.last().y());
    const QRectF br = path.boundingRect();
    QVERIFY(br.left() >= pts.first().x() - 0.01);
    QVERIFY(br.right() <= pts.last().x() + 0.01);
    QVERIFY(br.top() >= -0.01 && br.bottom() <= 60.0);
}

void TstMonitorFormat::accentColorForBackground()
{
    // 深色底上的过暗颜色需要提亮，且 alpha 归一化为 255
    QColor darkAccent(10, 30, 40, 120);
    const QColor onDark = MonitorPaint::accentForBg(darkAccent, true);
    QCOMPARE(onDark.alpha(), 255);
    QVERIFY(MonitorFormat::relativeLuminance(onDark) >= MonitorFormat::relativeLuminance(QColor(10, 30, 40)));

    // 浅底上的过亮青色需要压暗，避免浅卡上曲线看不清
    QColor brightCyan(170, 255, 255, 200);
    const QColor onLight = MonitorPaint::accentForBg(brightCyan, false);
    QCOMPARE(onLight.alpha(), 255);
    QVERIFY(MonitorFormat::relativeLuminance(onLight) < MonitorFormat::relativeLuminance(QColor(170, 255, 255)));

    // isDarkBg 对深色卡片与白色卡片判断正确
    QVERIFY(MonitorPaint::isDarkBg(QColor(15, 22, 36)));
    QVERIFY(!MonitorPaint::isDarkBg(QColor(255, 255, 255)));
}

QTEST_MAIN(TstMonitorFormat)
#include "tst_monitorformat.moc"
