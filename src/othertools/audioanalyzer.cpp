#include "audioanalyzer.h"

#include <QtGlobal>
#include <algorithm>
#include <cmath>

namespace AudioAnalyzer {

namespace {

constexpr double kMinFreq = 20.0;
constexpr double kMaxFreq = 16000.0;
constexpr double kDbFloor = -70.0;
constexpr double kDbCeil = -10.0;
constexpr double kPi = 3.14159265358979323846;

struct SmoothFactors {
    float attack;
    float release;
};

SmoothFactors factorsFor(int level)
{
    switch (static_cast<SmoothLevel>(level)) {
    case SmoothLevel::Soft:
        return { 0.35f, 0.08f };
    case SmoothLevel::Sharp:
        return { 0.80f, 0.30f };
    case SmoothLevel::Standard:
    default:
        return { 0.55f, 0.16f };
    }
}

} // namespace

void fft(std::vector<std::complex<double>> &data)
{
    const size_t n = data.size();
    if (n <= 1 || (n & (n - 1)) != 0)
        return;

    // 位反转置换
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(data[i], data[j]);
    }

    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * kPi / static_cast<double>(len);
        const std::complex<double> wlen(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k) {
                const std::complex<double> u = data[i + k];
                const std::complex<double> v = data[i + k + len / 2] * w;
                data[i + k] = u + v;
                data[i + k + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

QVector<double> magnitudes(const QVector<qint16> &samples)
{
    const int n = kFftSize;
    std::vector<std::complex<double>> buf(static_cast<size_t>(n), std::complex<double>(0.0, 0.0));

    const int count = qMin(samples.size(), n);
    for (int i = 0; i < count; ++i) {
        const double hann = 0.5 * (1.0 - std::cos(2.0 * kPi * i / (n - 1)));
        // PCM 归一化到 [-1,1]，使满幅正弦幅值≈1.0（dB 映射才有意义）。
        // 此处不能先扣直流均值：扣均值后再乘非均匀窗，会在近直流 bin
        // 留下窗形台阶（实测 0.48 归一化电平），使 20~100Hz 窄频段恒被点亮；
        // 直流由 bin0 承载，频段从 bin1 起取，不受影响。
        const double normalized = samples.at(i) / 32768.0;
        buf[static_cast<size_t>(i)] = std::complex<double>(normalized * hann, 0.0);
    }

    fft(buf);

    // Hann 相干增益 0.5：单边幅值 = 4*|X|/N，满幅正弦约为 1.0
    QVector<double> mag(n / 2, 0.0);
    for (int k = 0; k < n / 2; ++k)
        mag[k] = 4.0 * std::abs(buf[static_cast<size_t>(k)]) / static_cast<double>(n);
    return mag;
}

QVector<float> bandsFromMagnitudes(const QVector<double> &mag, int columns)
{
    const int n = kFftSize;
    const int cols = qBound(1, columns, 512);
    QVector<float> out(cols, 0.0f);
    if (mag.isEmpty())
        return out;

    const double ratio = kMaxFreq / kMinFreq;
    const int maxBin = mag.size() - 1;
    for (int c = 0; c < cols; ++c) {
        const double fLo = kMinFreq * std::pow(ratio, static_cast<double>(c) / cols);
        const double fHi = kMinFreq * std::pow(ratio, static_cast<double>(c + 1) / cols);
        int binLo = static_cast<int>(std::floor(fLo * n / kSampleRate));
        int binHi = static_cast<int>(std::ceil(fHi * n / kSampleRate));
        binLo = qBound(1, binLo, maxBin);
        binHi = qBound(binLo + 1, binHi, mag.size());
        double sum = 0.0;
        int cnt = 0;
        for (int b = binLo; b < binHi && b <= maxBin; ++b) {
            sum += mag.at(b) * mag.at(b);
            ++cnt;
        }
        const double rms = cnt > 0 ? std::sqrt(sum / cnt) : 0.0;
        const double db = 20.0 * std::log10(rms + 1e-9);
        const double norm = (db - kDbFloor) / (kDbCeil - kDbFloor);
        out[c] = static_cast<float>(qBound(0.0, norm, 1.0));
    }
    return out;
}

QVector<float> spectrum(const QVector<qint16> &samples, int columns)
{
    if (samples.isEmpty())
        return QVector<float>(qBound(1, columns, 512), 0.0f);
    return bandsFromMagnitudes(magnitudes(samples), columns);
}

QVector<float> Smoother::step(const QVector<float> &target, int smoothLevel)
{
    if (m_cur.size() != target.size())
        m_cur = target;
    const SmoothFactors f = factorsFor(smoothLevel);
    for (int i = 0; i < target.size(); ++i) {
        const float t = qBound(0.0f, target.at(i), 1.0f);
        const float cur = m_cur.at(i);
        const float k = (t > cur) ? f.attack : f.release;
        m_cur[i] = cur + (t - cur) * k;
    }
    return m_cur;
}

void Smoother::reset()
{
    m_cur.clear();
}

BarMetrics barMetrics(double plotWidth, int columns,
                      double gapRatio, double minGap, double maxGap, double minBar)
{
    const int n = qMax(2, columns);
    const double w = qMax(1.0, plotWidth);
    const double slot = w / n;
    const double gap = qBound(minGap, slot * gapRatio, maxGap);
    const double bar = qMax(minBar, slot - gap);
    return { bar, gap, slot };
}

double waveStrokeWidth(double slot)
{
    return qBound(1.0, slot * 0.35, 3.5);
}

double ringStrokeWidth(double radius, int columns)
{
    const int n = qMax(2, columns);
    const double arc = 2.0 * kPi * qMax(0.0, radius) / n;
    return qBound(1.0, arc * 0.42, 8.0);
}

QVector<QColor> paletteColors(Palette palette, const QColor &a, const QColor &b)
{
    switch (palette) {
    case Palette::Rainbow:
        return { QColor("#FF4D6D"), QColor("#FFB86B"), QColor("#FFE66D"),
                 QColor("#4ADE80"), QColor("#38BDF8"), QColor("#A78BFA") };
    case Palette::Ice:
        return { QColor("#7DD3FC"), QColor("#38BDF8"), QColor("#818CF8") };
    case Palette::Sunset:
        return { QColor("#FDE047"), QColor("#FB923C"), QColor("#F43F5E"), QColor("#C026D3") };
    case Palette::Custom:
        return { a.isValid() ? a : QColor(0x22, 0xd3, 0xee),
                 b.isValid() ? b : QColor(0xf4, 0x72, 0xb6) };
    case Palette::Neon:
    default:
        return { QColor("#22D3EE"), QColor("#6366F1"), QColor("#C084FC"), QColor("#F472B6") };
    }
}

QColor paletteColorAt(Palette palette, double t, const QColor &a, const QColor &b)
{
    const QVector<QColor> cs = paletteColors(palette, a, b);
    if (cs.isEmpty())
        return QColor(0x22, 0xd3, 0xee);
    if (cs.size() == 1)
        return cs.first();
    const double x = qBound(0.0, t, 1.0) * (cs.size() - 1);
    const int i = qMin(cs.size() - 2, static_cast<int>(std::floor(x)));
    const double f = x - i;
    const QColor c0 = cs.at(i);
    const QColor c1 = cs.at(i + 1);
    return QColor::fromRgbF(c0.redF() + (c1.redF() - c0.redF()) * f,
                            c0.greenF() + (c1.greenF() - c0.greenF()) * f,
                            c0.blueF() + (c1.blueF() - c0.blueF()) * f);
}

float displayAlpha(double dtSeconds)
{
    // 时间常数取 60fps 下旧系数 0.35 的等效值：0.01667 / -ln(1-0.35) ≈ 0.0388s
    const double dt = qBound(0.001, dtSeconds, 0.25);
    return static_cast<float>(1.0 - std::exp(-dt / 0.039));
}

bool isSilentFrame(const QVector<qint16> &samples, int threshold)
{
    const int limit = qMax(0, threshold);
    for (const qint16 v : samples) {
        if (qAbs(static_cast<int>(v)) >= limit)
            return false;
    }
    return true;
}

} // namespace AudioAnalyzer
