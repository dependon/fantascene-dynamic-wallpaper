#include "monitorformat.h"
#include "qtcompat.h"

#include <QStringList>
#include <QRegularExpression>
#include <QtMath>

namespace MonitorFormat {

SpeedText formatSpeed(double kbs)
{
    SpeedText out;
    if (kbs < 0.0 || !qIsFinite(kbs)) {
        kbs = 0.0;
    }
    constexpr double kMb = 1024.0;
    constexpr double kGb = 1024.0 * 1024.0;
    if (kbs >= kGb) {
        out.number = QString::number(kbs / kGb, 'f', 2);
        out.unit = QStringLiteral("GB/s");
    } else if (kbs >= kMb) {
        out.number = QString::number(kbs / kMb, 'f', 2);
        out.unit = QStringLiteral("MB/s");
    } else if (kbs >= 100.0) {
        out.number = QString::number(kbs, 'f', 0);
        out.unit = QStringLiteral("KB/s");
    } else {
        out.number = QString::number(kbs, 'f', 1);
        out.unit = QStringLiteral("KB/s");
    }
    return out;
}

QString formatSpeedText(double kbs)
{
    const SpeedText s = formatSpeed(kbs);
    return s.number + QStringLiteral(" ") + s.unit;
}

double networkDeltaKbps(qint64 curBytes, qint64 prevBytes)
{
    if (curBytes <= prevBytes) {
        return 0.0;
    }
    return static_cast<double>(curBytes - prevBytes) / 1024.0;
}

bool isLoopbackInterface(const QString &ifaceName)
{
    const QString name = ifaceName.trimmed();
    return name == QLatin1String("lo") || name == QLatin1String("lo0");
}

bool addNetDevLine(const QString &line, qint64 &rxBytes, qint64 &txBytes)
{
    const int colon = line.indexOf(QLatin1Char(':'));
    if (colon <= 0) {
        return false;
    }
    const QString iface = line.left(colon).trimmed();
    if (isLoopbackInterface(iface)) {
        return false;
    }
    const QStringList parts = line.mid(colon + 1).simplified().split(QLatin1Char(' '), FS_SKIP_EMPTY_PARTS);
    // /proc/net/dev 每个网卡 16 个字段：前 8 个为接收，索引 8 起为发送（索引 8 是发送字节数）
    if (parts.size() < 10) {
        return false;
    }
    bool okRx = false, okTx = false;
    const qint64 rx = parts.at(0).toLongLong(&okRx);
    const qint64 tx = parts.at(8).toLongLong(&okTx);
    if (!okRx || !okTx || rx < 0 || tx < 0) {
        return false;
    }
    rxBytes += rx;
    txBytes += tx;
    return true;
}

MemoryStats computeMemoryStats(qint64 totalKb, qint64 availKb)
{
    MemoryStats s;
    if (totalKb <= 0) {
        return s;
    }
    // 可用内存夹在 [0, total] 之间，避免异常数据导致负数已用或超过 100%
    const qint64 avail = qBound<qint64>(0, availKb, totalKb);
    const double usedKb = static_cast<double>(totalKb - avail);
    s.percent = usedKb / static_cast<double>(totalKb) * 100.0;
    s.usedGb = usedKb / (1024.0 * 1024.0);
    s.availGb = static_cast<double>(avail) / (1024.0 * 1024.0);
    s.totalGb = static_cast<double>(totalKb) / (1024.0 * 1024.0);
    return s;
}

QString memoryInfoString(const MemoryStats &stats)
{
    return QStringLiteral("%1GB/%2GB")
            .arg(stats.usedGb, 0, 'f', 1)
            .arg(stats.totalGb, 0, 'f', 1);
}

QString weekdayText(int dayOfWeek)
{
    static const char *const kNames[] = {
        "", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六", "星期日"
    };
    if (dayOfWeek < 1 || dayOfWeek > 7) {
        return QString();
    }
    return QString::fromUtf8(kNames[dayOfWeek]);
}

TimeText formatTime(const QDateTime &dt, const QString &format)
{
    TimeText t;
    const QString fmt = format.trimmed();
    const QString effective = fmt.isEmpty() ? QStringLiteral("HH:mm:ss") : fmt;
    // 默认时间格式（含旧版默认 yyyy-MM-dd HH:mm:ss）使用智能分栏：所有字段都在，只是层次更清楚
    if (effective == QLatin1String("HH:mm:ss") ||
        effective == QLatin1String("yyyy-MM-dd HH:mm:ss") ||
        effective == QLatin1String("HH:mm") ||
        effective == QLatin1String("yyyy-MM-dd HH:mm")) {
        t.split = true;
        t.showSeconds = effective.contains(QLatin1Char('s'));
        t.clock = dt.toString(QStringLiteral("HH:mm"));
        t.seconds = t.showSeconds ? dt.toString(QStringLiteral(":ss")) : QString();
        t.date = QStringLiteral("%1年%2月%3日")
                .arg(dt.date().year())
                .arg(dt.date().month())
                .arg(dt.date().day());
        t.weekday = weekdayText(dt.date().dayOfWeek());
        t.full = dt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    } else {
        t.split = false;
        t.showSeconds = false;
        t.full = dt.toString(effective);
    }
    return t;
}

QString shortCpuModel(const QString &rawModel)
{
    QString s = rawModel;
    s.remove(QRegularExpression(QStringLiteral("\\(R\\)|\\(TM\\)"), QRegularExpression::CaseInsensitiveOption));
    s.remove(QStringLiteral("Intel"), Qt::CaseInsensitive);
    // AMD Ryzen 7 5800X 8-Core Processor -> AMD Ryzen 7 5800X 8-Core Processor 中的 AMD 保留会重复? 不，去掉 AMD 前缀更简洁统一
    s.remove(QRegularExpression(QStringLiteral("\\bAMD\\b"), QRegularExpression::CaseInsensitiveOption));
    s.remove(QRegularExpression(QStringLiteral("\\bCPU\\b"), QRegularExpression::CaseInsensitiveOption));
    // 去掉 @ 3.80GHz 频率后缀
    const int atPos = s.indexOf(QLatin1Char('@'));
    if (atPos > 0) {
        s = s.left(atPos);
    }
    // 去掉 Xeon 型号中常见的 Core Processor 等收尾
    s.remove(QRegularExpression(QStringLiteral("\\bProcessor\\b"), QRegularExpression::CaseInsensitiveOption));
    s.remove(QRegularExpression(QStringLiteral("\\b\\d+-Core\\b"), QRegularExpression::CaseInsensitiveOption));
    s = s.simplified();
    if (s.isEmpty()) {
        return QStringLiteral("CPU");
    }
    return s;
}

double relativeLuminance(const QColor &color)
{
    const auto channel = [](double v) {
        return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(color.redF())
         + 0.7152 * channel(color.greenF())
         + 0.0722 * channel(color.blueF());
}

static double contrastRatio(const QColor &a, const QColor &b)
{
    const double la = relativeLuminance(a);
    const double lb = relativeLuminance(b);
    const double hi = qMax(la, lb);
    const double lo = qMin(la, lb);
    return (hi + 0.05) / (lo + 0.05);
}

QColor readableTextColor(const QColor &desired, const QColor &bgColor, bool onCard)
{
    if (!onCard) {
        return desired;
    }
    if (contrastRatio(desired, bgColor) >= 2.2) {
        return desired;
    }
    // 背景偏亮则用深 slate 字，偏暗则用亮白字
    return relativeLuminance(bgColor) > 0.35 ? QColor(15, 23, 42) : QColor(248, 250, 252);
}

} // namespace MonitorFormat
