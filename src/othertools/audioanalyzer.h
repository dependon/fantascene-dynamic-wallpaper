#ifndef AUDIOANALYZER_H
#define AUDIOANALYZER_H

#include <QColor>
#include <QVector>
#include <complex>
#include <vector>

/**
 * 音频可视化纯算法：Hann 窗 + radix-2 FFT + 20Hz~16kHz 对数频段 + dB 归一化 +
 * 快攻慢放平滑；以及四种样式的自适应几何（柱宽/间距/线宽）与配色渐变。
 * 不依赖 QWidget / QProcess，便于单元测试。
 */
namespace AudioAnalyzer {

enum class VisualStyle {
    Bars = 0,
    Mirror = 1,
    Wave = 2,
    Ring = 3
};

enum class SmoothLevel {
    Soft = 0,
    Standard = 1,
    Sharp = 2
};

enum class Palette {
    Neon = 0,
    Rainbow = 1,
    Ice = 2,
    Sunset = 3,
    Custom = 4
};

constexpr int kFftSize = 1024;
constexpr int kSampleRate = 48000;
constexpr int kMinColumns = 16;
constexpr int kMaxColumns = 96;

/** 静音预检的 PCM 峰值阈值（int16，约 -66dBFS）：低于此值视为静音帧，跳过 FFT。 */
constexpr int kSilentPcmPeak = 16;

/** 迭代式 radix-2 FFT（原地，大小须为 2 的幂）。 */
void fft(std::vector<std::complex<double>> &data);

/** 输入 1024 样本（不足补 0、超出截断），去直流 + Hann 窗 + FFT，返回各频点幅值（长度 N/2，满幅正弦≈1.0）。 */
QVector<double> magnitudes(const QVector<qint16> &samples);

/** 对数频段能量：20Hz~16kHz 分 columns 段，dB 映射 [-70,-10] → [0,1]。 */
QVector<float> bandsFromMagnitudes(const QVector<double> &mag, int columns);

/** 一步完成：PCM 样本 → columns 个 0~1 频段能量。 */
QVector<float> spectrum(const QVector<qint16> &samples, int columns = 48);

/**
 * 与帧率无关的显示平滑系数（0~1）：按时间常数（0.039s）对 dt 秒做指数逼近。
 * 60fps（dt≈16.7ms）时≈0.35，与旧固定系数一致；静音降频到 15fps 时手感不变。
 */
float displayAlpha(double dtSeconds);

/** 时域静音预检：全部样本峰值低于 threshold 时返回 true（可跳过 FFT）。 */
bool isSilentFrame(const QVector<qint16> &samples, int threshold = kSilentPcmPeak);

/** 平滑器：上升按 attack、回落按 release 系数逐帧插值。 */
class Smoother
{
public:
    QVector<float> step(const QVector<float> &target, int smoothLevel);
    void reset();
    QVector<float> current() const { return m_cur; }

private:
    QVector<float> m_cur;
};

/** 柱状几何（频谱柱 / 镜像柱共用）：柱宽与间距均由绘图区宽和频段数自适应推导。 */
struct BarMetrics {
    double barWidth;
    double gap;
    double slot;

    // 显式构造函数，兼容 Qt5 下按 C++11 编译的测试工程
    BarMetrics() : barWidth(0.0), gap(0.0), slot(0.0) {}
    BarMetrics(double b, double g, double s) : barWidth(b), gap(g), slot(s) {}
};

BarMetrics barMetrics(double plotWidth, int columns,
                      double gapRatio = 0.28, double minGap = 0.5,
                      double maxGap = 4.0, double minBar = 0.75);

/** 律动波浪顶部描边宽度（px）：clamp(slot×0.35, 1, 3.5)。 */
double waveStrokeWidth(double slot);

/** 环形律动径向柱线宽（px）：clamp(2πR/columns×0.42, 1, 8)。 */
double ringStrokeWidth(double radius, int columns);

/** 调色板色标（Custom 用传入的起止色，其它忽略 a/b）。 */
QVector<QColor> paletteColors(Palette palette,
                              const QColor &a = QColor(0x22, 0xd3, 0xee),
                              const QColor &b = QColor(0xf4, 0x72, 0xb6));

/** 在调色板渐变上取 t∈[0,1] 处颜色（线性 RGB 插值）。 */
QColor paletteColorAt(Palette palette, double t,
                      const QColor &a = QColor(0x22, 0xd3, 0xee),
                      const QColor &b = QColor(0xf4, 0x72, 0xb6));

} // namespace AudioAnalyzer

#endif // AUDIOANALYZER_H
