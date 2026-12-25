/*
 * tst_monitorwidgets - 桌面四控件真实渲染与数据层集成测试（offscreen Qt Test）
 *
 * 验证：
 *  - 四个控件卡片模式绘制圆角半透明背景，切换无卡片后背景像素透明、文字仍有像素；
 *  - 卡片背景默认关闭、按组件独立配置，alpha=0 等同不绘制，信号互不串扰；
 *  - setSize / setMove / setCardEnabled 槽函数生效且默认尺寸回退正确；
 *  - CPU / 内存 / 网速数据槽更新后曲线渲染确实变化，背景颜色真正作用于卡片底色；
 *  - SystemMonitor 内存口径统一、getMemoryInfo 不再污染历史数组、队列长度固定为 61。
 */

#include <QtTest>
#include <QSignalSpy>
#include <QImage>
#include <QPixmap>
#include <QVector>

#include "inimanager.h"
#include "systemmonitor.h"
#include "monitorformat.h"
#include "application.h"
#include "monitorpaint.h"
#include "timedisplaywidget.h"
#include "networkmonitorwidget.h"
#include "cpumonitorwidget.h"
#include "memorymonitorwidget.h"

namespace {
int nonTransparentPixels(const QImage &img)
{
    int count = 0;
    for (int y = 0; y < img.height(); ++y) {
        for (int x = 0; x < img.width(); ++x) {
            if (img.pixelColor(x, y).alpha() > 0) ++count;
        }
    }
    return count;
}

int differentPixels(const QImage &a, const QImage &b)
{
    if (a.size() != b.size()) return -1;
    int count = 0;
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            if (a.pixel(x, y) != b.pixel(x, y)) ++count;
        }
    }
    return count;
}
}

class TstMonitorWidgets : public QObject
{
    Q_OBJECT

private:
    void checkCardSwitch(QWidget &w, const QPoint &bgSamplePoint)
    {
        // 开启卡片模式：采样点（卡片内部非文字区）应有较高不透明度背景
        QMetaObject::invokeMethod(&w, "setCardEnabled", Qt::DirectConnection, Q_ARG(bool, true));
        QTest::qWait(20);
        const QImage cardImg = w.grab().toImage().convertToFormat(QImage::Format_ARGB32);
        QVERIFY2(cardImg.width() == w.width() && cardImg.height() == w.height(), "grab size mismatch");
        const int cardAlpha = cardImg.pixelColor(bgSamplePoint).alpha();
        QVERIFY2(cardAlpha > 100, qPrintable(QStringLiteral("card background alpha too low: %1").arg(cardAlpha)));

        // 关闭卡片模式：同一背景采样点应完全透明，但文字/图形像素仍然存在
        QMetaObject::invokeMethod(&w, "setCardEnabled", Qt::DirectConnection, Q_ARG(bool, false));
        QTest::qWait(20);
        const QImage pureImg = w.grab().toImage().convertToFormat(QImage::Format_ARGB32);
        const int pureBgAlpha = pureImg.pixelColor(bgSamplePoint).alpha();
        QVERIFY2(pureBgAlpha < cardAlpha / 4,
                 qPrintable(QStringLiteral("pure mode bg not transparent: card=%1 pure=%2").arg(cardAlpha).arg(pureBgAlpha)));
        const int pureInk = nonTransparentPixels(pureImg);
        QVERIFY2(pureInk > 80, qPrintable(QStringLiteral("pure mode has no visible ink: %1").arg(pureInk)));
        QVERIFY2(differentPixels(cardImg, pureImg) > 100, "card switch did not change rendering");

        // 恢复卡片模式供后续测试使用
        QMetaObject::invokeMethod(&w, "setCardEnabled", Qt::DirectConnection, Q_ARG(bool, true));
        QTest::qWait(20);
    }

private Q_SLOTS:
    void initTestCase();
    void defaultSizesAndSetSize();
    void timeCardModesAndCustomFormat();
    void cpuRenderAndDataUpdate();
    void memoryRenderAndDataUpdate();
    void networkRenderAndDataUpdate();
    void monitorMemoryAndQueueHygiene();
    void systemMonitorSignalPipeline();
    void timeIniSizeAndFontScale();
    void componentCardDefaultsAndAlphaRule();
};

void TstMonitorWidgets::initTestCase()
{
    // 隔离临时 HOME 下清空配置，保证走新默认参数
    IniManager::instance()->clear();
    IniManager::instance()->sync();
}

void TstMonitorWidgets::defaultSizesAndSetSize()
{
    CpuMonitorWidget cpu;
    MemoryMonitorWidget mem;
    NetworkMonitorWidget net;
    TimeDisplayWidget tim;

    QCOMPARE(cpu.size(), QSize(224, 144));
    QCOMPARE(mem.size(), QSize(224, 144));
    QCOMPARE(net.size(), QSize(460, 112));
    QCOMPARE(tim.size(), QSize(460, 108));

    // 非法尺寸回退到各自新默认值
    cpu.setSize(0, 0);
    mem.setSize(-5, 0);
    net.setSize(0, 10);
    QCOMPARE(cpu.size(), QSize(224, 144));
    QCOMPARE(mem.size(), QSize(224, 144));
    QCOMPARE(net.size(), QSize(460, 112));

    // 自定义尺寸生效
    cpu.setSize(300, 180);
    QCOMPARE(cpu.size(), QSize(300, 180));

    // 默认位置（0,0 哨兵）组成右上不重叠栅格
    if (!qApp->screens().isEmpty()) {
        const int sw = qApp->screens().at(0)->geometry().width();
        tim.setTimeMove(0, 0);
        cpu.setMove(0, 0);
        mem.setMove(0, 0);
        net.setMove(0, 0);
        QCOMPARE(tim.pos().x(), sw - 460 - 48);
        QCOMPARE(cpu.pos(), QPoint(sw - 460 - 48, 160));
        QCOMPARE(mem.pos(), QPoint(sw - 224 - 48, 160));
        QCOMPARE(net.pos(), QPoint(sw - 460 - 48, 316));
        QVERIFY(cpu.pos().y() >= tim.geometry().bottom() + 1);
    }
}

void TstMonitorWidgets::timeCardModesAndCustomFormat()
{
    TimeDisplayWidget tim;
    tim.setTimeFormat(QStringLiteral("HH:mm:ss"));
    tim.resize(460, 108);
    checkCardSwitch(tim, QPoint(4, 40));

    // 自定义格式整行显示也能正常渲染且有文字像素
    tim.setTimeFormat(QStringLiteral("yyyy-MM-dd"));
    QTest::qWait(20);
    const QImage img = tim.grab().toImage().convertToFormat(QImage::Format_ARGB32);
    QVERIFY(nonTransparentPixels(img) > 500);

    // 透明度 alpha 写入颜色后作用于整体绘制透明度：对比同位置像素平均 alpha 明显下降
    const auto meanAlpha = [](const QImage &im) {
        qint64 sum = 0;
        for (int y = 0; y < im.height(); ++y)
            for (int x = 0; x < im.width(); ++x)
                sum += im.pixelColor(x, y).alpha();
        return double(sum) / (im.width() * im.height());
    };
    tim.setFontColor(QColor(243, 247, 253, 255));
    QTest::qWait(20);
    const double fullAlpha = meanAlpha(tim.grab().toImage());
    tim.setFontColor(QColor(243, 247, 253, 64));
    QTest::qWait(20);
    const double quarterAlpha = meanAlpha(tim.grab().toImage());
    QVERIFY2(quarterAlpha < fullAlpha * 0.5,
             qPrintable(QStringLiteral("opacity slider alpha not applied: full=%1 quarter=%2").arg(fullAlpha).arg(quarterAlpha)));
}

void TstMonitorWidgets::cpuRenderAndDataUpdate()
{
    CpuMonitorWidget cpu;
    cpu.resize(224, 144);
    QVector<double> low(61, 8.0);
    QVector<double> high(61, 82.0);
    for (int i = 0; i < 20; ++i) high[i] = 10.0;
    cpu.updateCpuUsage(low);
    QTest::qWait(20);
    checkCardSwitch(cpu, QPoint(4, 40));
    const QImage a = cpu.grab().toImage();

    cpu.updateCpuUsage(high);
    QTest::qWait(20);
    const QImage b = cpu.grab().toImage();
    QVERIFY2(differentPixels(a, b) > 200, "cpu curve did not change after data update");

    // 背景颜色设置真正作用于卡片底色（偏红背景 -> 背景采样点 R 明显高于 B）
    cpu.setBackgroundColor(QColor(120, 20, 40, 255));
    cpu.setFontColor(QColor(255, 255, 255, 255));
    QTest::qWait(20);
    const QImage redCard = cpu.grab().toImage();
    QVERIFY(redCard.pixelColor(QPoint(4, 40)).red() > redCard.pixelColor(QPoint(4, 40)).blue());
}

void TstMonitorWidgets::memoryRenderAndDataUpdate()
{
    MemoryMonitorWidget mem;
    mem.resize(224, 144);
    QVector<double> v1(61, 10.0), v2(61, 88.0);
    mem.updateMemoryUsage(v1);
    QTest::qWait(20);
    checkCardSwitch(mem, QPoint(4, 40));
    const QImage a = mem.grab().toImage();

    mem.updateMemoryUsage(v2);
    QTest::qWait(20);
    const QImage b = mem.grab().toImage();
    QVERIFY2(differentPixels(a, b) > 200, "memory ring did not change after usage update");
}

void TstMonitorWidgets::networkRenderAndDataUpdate()
{
    NetworkMonitorWidget net;
    net.resize(460, 112);
    QVector<double> slow(61, 64.0), fast(61, 2048.0);
    net.updateDownloadSpeed(slow);
    net.updateUploadSpeed(slow);
    QTest::qWait(20);
    checkCardSwitch(net, QPoint(4, 56));
    const QImage a = net.grab().toImage();

    net.updateDownloadSpeed(fast);
    QTest::qWait(20);
    const QImage b = net.grab().toImage();
    QVERIFY2(differentPixels(a, b) > 150, "network speed text/curve did not change");

    // 上下行颜色独立设置：改下行颜色后重新 grab 渲染不崩溃且画面变化
    net.setFontDownColor(QColor(250, 100, 60, 255));
    net.setFontUpColor(QColor(60, 220, 160, 255));
    QTest::qWait(20);
    const QImage colored = net.grab().toImage();
    QVERIFY(differentPixels(b, colored) > 50);
}

void TstMonitorWidgets::monitorMemoryAndQueueHygiene()
{
    SystemMonitor *mon = SystemMonitor::getInstance();
    const QVector<double> before = mon->memoryUsageData;
    const QString info = mon->getMemoryInfo();
    QCOMPARE(mon->memoryUsageData, before); // 修复前此处会因副作用改变数组长度/内容
    mon->getMemoryUsage();
    QCOMPARE(mon->memoryUsageData, before);
    const MonitorFormat::MemoryStats s = mon->getMemoryStats();
    QCOMPARE(info, MonitorFormat::memoryInfoString(s));
#ifdef Q_OS_LINUX
    // 回归测试：procfs size==0 时若误用 atEnd() 会读出 0 GB，这里确保真实读到内存总量
    QVERIFY2(s.totalGb > 0.1, qPrintable(QStringLiteral("procfs /proc/meminfo not read: %1").arg(s.totalGb)));
#endif

    // 采样队列恒定为 61，不会无限增长或越界 removeFirst
    mon->updateNetworkSpeed();
    mon->updateNetworkSpeed();
    QCOMPARE(mon->uploadSpeedData.size(), 61);
    QCOMPARE(mon->downloadSpeedData.size(), 61);
    QVERIFY(mon->cpuUsageData.size() <= 61);
}

void TstMonitorWidgets::systemMonitorSignalPipeline()
{
    SystemMonitor *mon = SystemMonitor::getInstance();
    mon->m_readCpu = true;
    mon->m_readMemory = true;
    mon->m_readNetwork = true;

    QSignalSpy spyCpu(mon, &SystemMonitor::cpuUsageChanged);
    QSignalSpy spyMem(mon, &SystemMonitor::memoryUsageChanged);
    QSignalSpy spyUp(mon, &SystemMonitor::uploadSpeedChanged);
    QSignalSpy spyDown(mon, &SystemMonitor::downloadSpeedChanged);

    QVERIFY(QMetaObject::invokeMethod(mon, "updateUsage", Qt::DirectConnection));
    QCOMPARE(spyCpu.count(), 1);
    QCOMPARE(spyMem.count(), 1);
    QCOMPARE(spyUp.count(), 1);
    QCOMPARE(spyDown.count(), 1);

    // 信号携带的内存历史数组最新值与 SystemMonitor 当前内存统计百分比一致
    const QVector<double> memArr = spyMem.at(0).at(0).value<QVector<double> >();
    QVERIFY(memArr.size() >= 1 && memArr.size() <= 61);
    QVERIFY(qAbs(memArr.last() - mon->getMemoryStats().percent) < 1e-6);

    const QVector<double> upArr = spyUp.at(0).at(0).value<QVector<double> >();
    QCOMPARE(upArr.size(), 61);
    QVERIFY(upArr.last() >= 0.0);
}

void TstMonitorWidgets::timeIniSizeAndFontScale()
{
    IniManager *ini = IniManager::instance();
    ini->clear(); ini->sync();

    {
        TimeDisplayWidget tim;
        QCOMPARE(tim.size(), QSize(460, 108));
    }
    ini->setValue("TimeDisplay/FontSize", 50);
    {
        TimeDisplayWidget tim;
        QCOMPARE(tim.size(), QSize(920, 216));
    }
    ini->setValue("TimeDisplay/Width", 520);
    ini->setValue("TimeDisplay/Height", 130);
    ini->setValue("TimeDisplay/X", 111);
    ini->setValue("TimeDisplay/Y", 222);
    {
        TimeDisplayWidget tim;
        QCOMPARE(tim.size(), QSize(520, 130));
        QCOMPARE(tim.pos(), QPoint(111, 222));
        // 已显式配置宽高，改字号不再覆盖尺寸
        tim.setFontPointSize(40);
        QCOMPARE(tim.size(), QSize(520, 130));
    }
    ini->remove("TimeDisplay/Width");
    ini->remove("TimeDisplay/Height");
    {
        TimeDisplayWidget tim;
        QCOMPARE(tim.size(), QSize(920, 216));
        tim.setFontPointSize(40); // scale 1.6
        QCOMPARE(tim.size(), QSize(736, 173));
    }
    ini->clear(); ini->sync();
}

void TstMonitorWidgets::componentCardDefaultsAndAlphaRule()
{
    IniManager *ini = IniManager::instance();
    ini->clear();
    ini->sync();

    // 纯逻辑：开关关闭或背景 alpha=0 均视为不绘制卡片
    QVERIFY(!MonitorPaint::effectiveCardEnabled(false, QColor(15, 22, 36, 170)));
    QVERIFY(!MonitorPaint::effectiveCardEnabled(true, QColor(15, 22, 36, 0)));
    QVERIFY(!MonitorPaint::effectiveCardEnabled(true, QColor()));
    QVERIFY(MonitorPaint::effectiveCardEnabled(true, QColor(15, 22, 36, 170)));

    const auto bgAlpha = [](QWidget &w, const QPoint &pt) {
        return w.grab().toImage().convertToFormat(QImage::Format_ARGB32).pixelColor(pt).alpha();
    };
    const auto inkCount = [](QWidget &w) {
        return nonTransparentPixels(w.grab().toImage().convertToFormat(QImage::Format_ARGB32));
    };

    // 默认（无任何 CardEnabled 键）：四控件全部无卡片，仅剩文字/图形
    {
        TimeDisplayWidget tim;
        CpuMonitorWidget cpu;
        MemoryMonitorWidget mem;
        NetworkMonitorWidget net;
        QVERIFY2(bgAlpha(tim, QPoint(4, 40)) < 10, "time default card should be off");
        QVERIFY2(bgAlpha(cpu, QPoint(4, 40)) < 10, "cpu default card should be off");
        QVERIFY2(bgAlpha(mem, QPoint(4, 40)) < 10, "memory default card should be off");
        QVERIFY2(bgAlpha(net, QPoint(4, 56)) < 10, "network default card should be off");
        QVERIFY2(inkCount(tim) > 80, "time pure text should still render");
        QVERIFY2(inkCount(cpu) > 80, "cpu pure graphic should still render");
        QVERIFY2(inkCount(mem) > 80, "memory pure graphic should still render");
        QVERIFY2(inkCount(net) > 80, "network pure text should still render");
    }

    // 只给 CPU 写 CardEnabled=true：仅 CPU 出现卡片，其余三控件仍纯文字/图形
    ini->setValue("CpuDisplay/CardEnabled", true);
    ini->sync();
    {
        TimeDisplayWidget tim;
        CpuMonitorWidget cpu;
        MemoryMonitorWidget mem;
        NetworkMonitorWidget net;
        QVERIFY2(bgAlpha(cpu, QPoint(4, 40)) > 100, "cpu key should enable its own card");
        QVERIFY2(bgAlpha(tim, QPoint(4, 40)) < 10, "time must not follow cpu key");
        QVERIFY2(bgAlpha(mem, QPoint(4, 40)) < 10, "memory must not follow cpu key");
        QVERIFY2(bgAlpha(net, QPoint(4, 56)) < 10, "network must not follow cpu key");
    }
    ini->clear();
    ini->sync();

    // 运行期按组件信号广播：只切自己，不串扰其它控件
    if (qobject_cast<Application *>(QCoreApplication::instance())) {
        TimeDisplayWidget tim;
        CpuMonitorWidget cpu;
        QVERIFY(bgAlpha(tim, QPoint(4, 40)) < 10);
        QVERIFY(bgAlpha(cpu, QPoint(4, 40)) < 10);
        dApp->setTimeCardEnabled(true);
        QTest::qWait(20);
        QVERIFY2(bgAlpha(tim, QPoint(4, 40)) > 100, "time signal should enable time card");
        QVERIFY2(bgAlpha(cpu, QPoint(4, 40)) < 10, "time signal must not enable cpu card");
        dApp->setCpuCardEnabled(true);
        QTest::qWait(20);
        QVERIFY2(bgAlpha(cpu, QPoint(4, 40)) > 100, "cpu signal should enable cpu card");
        dApp->setTimeCardEnabled(false);
        QTest::qWait(20);
        QVERIFY2(bgAlpha(tim, QPoint(4, 40)) < 10, "time signal off should remove time card");
        QVERIFY2(bgAlpha(cpu, QPoint(4, 40)) > 100, "time off must not affect cpu card");
    }

    // 开关开启但背景 alpha=0：等同不绘制；恢复 alpha 后卡片出现
    ini->clear();
    ini->setValue("CpuDisplay/CardEnabled", true);
    ini->setValue("CpuDisplay/Color_Background", QColor(15, 22, 36, 0));
    ini->sync();
    {
        CpuMonitorWidget cpu;
        QVERIFY2(bgAlpha(cpu, QPoint(4, 40)) < 10, "alpha 0 card should not be painted");
        QVERIFY2(inkCount(cpu) > 80, "alpha 0 card should still render text/graphic");
        cpu.setBackgroundColor(QColor(15, 22, 36, 170));
        QTest::qWait(20);
        QVERIFY2(bgAlpha(cpu, QPoint(4, 40)) > 100, "non-zero alpha should paint card");
    }

    ini->clear();
    ini->sync();
}

int main(int argc, char **argv)
{
    Application app(argc, argv);
    TstMonitorWidgets tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "tst_monitorwidgets.moc"
