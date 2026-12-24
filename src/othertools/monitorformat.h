#ifndef MONITORFORMAT_H
#define MONITORFORMAT_H

#include <QString>
#include <QColor>
#include <QDateTime>
#include <QtGlobal>

/**
 * @brief 桌面四控件（时间/网速/CPU/内存）纯数据与格式化逻辑。
 * 不依赖 QWidget、Application 或 IniManager，便于单元测试直接链接验证。
 */
namespace MonitorFormat {

// 速度格式化后的数值与单位拆分（KB/s 输入）
struct SpeedText {
    QString number;
    QString unit;
};

SpeedText formatSpeed(double kbs);
QString formatSpeedText(double kbs);

// 网络计数器差值换算 KB/s：计数器重置/回退（cur <= prev）时返回 0，避免负数与首采尖峰
double networkDeltaKbps(qint64 curBytes, qint64 prevBytes);

// 判断是否为回环网卡（lo / lo0），回环流量不应计入上网网速
bool isLoopbackInterface(const QString &ifaceName);

// 解析 /proc/net/dev 的单行，非回环且字段合法时累加 rx/tx 并返回 true，否则返回 false
bool addNetDevLine(const QString &line, qint64 &rxBytes, qint64 &txBytes);

// 内存统计（百分比、已用/可用/总量 GB 统一由 totalKb 与 availKb 计算，保证口径一致）
struct MemoryStats {
    double percent{0.0};
    double usedGb{0.0};
    double availGb{0.0};
    double totalGb{0.0};
};

MemoryStats computeMemoryStats(qint64 totalKb, qint64 availKb);
QString memoryInfoString(const MemoryStats &stats);

// 1=星期一 ... 7=星期日（确定性的中文星期，不受测试环境 locale 影响）
QString weekdayText(int dayOfWeek);

// 时间控件展示数据：split=true 表示大号时分(+秒)+日期星期的智能分栏排版，否则按自定义格式整行显示
struct TimeText {
    bool split{true};
    bool showSeconds{true};
    QString clock;
    QString seconds;
    QString date;
    QString weekday;
    QString full;
};

TimeText formatTime(const QDateTime &dt, const QString &format);

// CPU 型号精简展示（去掉 Intel(R)/Core(TM)/CPU/@ GHz/Processor 等冗余词）
QString shortCpuModel(const QString &rawModel);

// 颜色对比度辅助：onCard 为 true 且字体颜色与卡片底色对比度不足时，自动回退为深色/浅色可读字色
double relativeLuminance(const QColor &color);
QColor readableTextColor(const QColor &desired, const QColor &bgColor, bool onCard);

} // namespace MonitorFormat

#endif // MONITORFORMAT_H
