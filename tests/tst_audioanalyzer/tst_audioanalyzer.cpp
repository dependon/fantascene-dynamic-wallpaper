/*
 * tst_audioanalyzer - 音频可视化纯算法与 PCM 切帧单元测试
 *
 * 覆盖：
 *   1. radix-2 FFT 与暴力 DFT 对照；
 *   2. 单音落在预期对数频段、静音全 0、频段边界与数值范围；
 *   3. 平滑攻击/释放系数方向；
 *   4. 四种样式自适应几何（柱宽/间距/波浪描边/环形径向线宽）；
 *   5. 调色板色标与渐变插值；
 *   6. PcmChunker 跨包拼接与字节序、大流量跨包切帧；
 *   7. 帧率无关的显示平滑系数、静音 PCM 预检、缺采集工具安装指引。
 */

#include <QtTest>
#include <cmath>
#include <complex>
#include <limits>
#include <vector>

#include "audioanalyzer.h"
#include "audiocapture.h"

using namespace AudioAnalyzer;

namespace {

QVector<qint16> makeTone(double hz, double amplitude = 0.5, int n = kFftSize)
{
    QVector<qint16> out(n);
    for (int i = 0; i < n; ++i) {
        const double v = amplitude * std::sin(2.0 * M_PI * hz * i / kSampleRate);
        out[i] = static_cast<qint16>(qRound(v * 32767.0));
    }
    return out;
}

QByteArray pcmBytes(std::initializer_list<qint16> vals)
{
    QByteArray bytes;
    for (qint16 v : vals) {
        bytes.append(static_cast<char>(v & 0xff));
        bytes.append(static_cast<char>((v >> 8) & 0xff));
    }
    return bytes;
}

} // namespace

class TstAudioAnalyzer : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void fftMatchesBruteDft();
    void spectrumTonePeakAndSilence();
    void bandMappingAndRange();
    void smootherAttackRelease();
    void barMetricsAdaptiveByColumns();
    void waveAndRingStrokeAdaptive();
    void paletteColorsAndInterpolation();
    void pcmChunkerSplitsFrames();
    void pcmChunkerLargeStream();
    void displayAlphaFrameRateIndependent();
    void silentFramePrecheck();
    void captureReportsMissingTools();
};

void TstAudioAnalyzer::fftMatchesBruteDft()
{
    const int n = 64;
    std::vector<std::complex<double>> sig(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        const double x = std::sin(0.37 * i) + 0.5 * std::cos(1.13 * i + 0.4);
        sig[static_cast<size_t>(i)] = std::complex<double>(x, 0.0);
    }
    std::vector<std::complex<double>> fast = sig;
    AudioAnalyzer::fft(fast);

    for (int k = 0; k < n; ++k) {
        std::complex<double> sum(0.0, 0.0);
        for (int t = 0; t < n; ++t) {
            const double ang = -2.0 * M_PI * k * t / n;
            sum += sig[static_cast<size_t>(t)] * std::complex<double>(std::cos(ang), std::sin(ang));
        }
        QVERIFY(std::abs(fast[static_cast<size_t>(k)] - sum) < 1e-6);
    }
}

void TstAudioAnalyzer::spectrumTonePeakAndSilence()
{
    const QVector<float> bands = AudioAnalyzer::spectrum(makeTone(1000.0), 48);
    QCOMPARE(bands.size(), 48);

    int peak = 0;
    for (int i = 1; i < bands.size(); ++i) {
        if (bands.at(i) > bands.at(peak))
            peak = i;
    }
    // 1000Hz → log 位置约 28 段
    QVERIFY2(peak >= 27 && peak <= 29, qPrintable(QStringLiteral("peak=%1").arg(peak)));
    QVERIFY2(bands.at(peak) > 0.5f, qPrintable(QString::number(bands.at(peak))));

    // 归一化须按满幅校准：非峰值频段应接近基线，不能全带饱和
    int quietBands = 0;
    for (int i = 0; i < bands.size(); ++i) {
        if (i != peak && bands.at(i) < 0.2f)
            ++quietBands;
    }
    QVERIFY2(quietBands >= 40, qPrintable(QStringLiteral("quiet=%1 peak=%2")
                                          .arg(quietBands).arg(double(bands.at(peak)))));
    // 近直流低频段不得因“先扣均值再乘窗”的台阶被整体点亮
    for (int i = 0; i < 10; ++i)
        QVERIFY2(bands.at(i) < 0.05f, qPrintable(QStringLiteral("low band %1=%2")
                                                 .arg(i).arg(double(bands.at(i)))));

    // 幅度减半（-6dB）后峰值仍应是全场最大，但数值低于满幅
    QVector<float> half = AudioAnalyzer::spectrum(makeTone(1000.0, 0.25), 48);
    int halfPeak = 0;
    for (int i = 1; i < half.size(); ++i)
        if (half.at(i) > half.at(halfPeak)) halfPeak = i;
    QVERIFY(halfPeak >= 27 && halfPeak <= 29);
    QVERIFY2(half.at(halfPeak) < bands.at(peak) + 1e-5f, "half should not exceed full");

    const QVector<float> silent = AudioAnalyzer::spectrum(QVector<qint16>(kFftSize, 0), 48);
    QCOMPARE(silent.size(), 48);
    for (float v : silent)
        QCOMPARE(v, 0.0f);
}

void TstAudioAnalyzer::bandMappingAndRange()
{
    // 高频纯音能量应位于更高频段
    const QVector<float> low = AudioAnalyzer::spectrum(makeTone(200.0), 48);
    const QVector<float> high = AudioAnalyzer::spectrum(makeTone(4000.0), 48);
    auto peakOf = [](const QVector<float> &b) {
        int idx = 0;
        for (int i = 1; i < b.size(); ++i)
            if (b.at(i) > b.at(idx)) idx = i;
        return idx;
    };
    QVERIFY(peakOf(low) < peakOf(high));

    for (float v : high) {
        QVERIFY(v >= 0.0f && v <= 1.0f);
    }

    // 非法列数保护：1 段仍返回 1 个值，0/负数退回至少 1 段
    QCOMPARE(AudioAnalyzer::spectrum(makeTone(1000.0), 1).size(), 1);
    QCOMPARE(AudioAnalyzer::spectrum(makeTone(1000.0), 0).size(), 1);
    QCOMPARE(AudioAnalyzer::spectrum(QVector<qint16>(), 48).size(), 48);

    // magnitudes 长度固定 N/2
    QCOMPARE(AudioAnalyzer::magnitudes(makeTone(1000.0)).size(), kFftSize / 2);
}

void TstAudioAnalyzer::smootherAttackRelease()
{
    Smoother s;
    QVector<float> target(3, 0.0f);
    target[0] = 1.0f;

    // 首帧直接对齐
    QVector<float> cur = s.step(target, static_cast<int>(SmoothLevel::Standard));
    QCOMPARE(cur.at(0), 1.0f);

    // 上升按 attack 0.55
    s.reset();
    QVector<float> start(3, 0.0f);
    QCOMPARE(s.step(start, static_cast<int>(SmoothLevel::Standard)).at(0), 0.0f);
    QVERIFY(qAbs(s.step(target, static_cast<int>(SmoothLevel::Standard)).at(0) - 0.55f) < 1e-5f);

    // 下降按 release 0.16
    QVector<float> zero(3, 0.0f);
    const float afterDrop = s.step(zero, static_cast<int>(SmoothLevel::Standard)).at(0);
    QVERIFY(qAbs(afterDrop - 0.55f * (1.0f - 0.16f)) < 1e-5f);

    // 柔和档上升更慢
    Smoother soft;
    soft.step(start, static_cast<int>(SmoothLevel::Standard));
    const float softStep = soft.step(target, static_cast<int>(SmoothLevel::Soft)).at(0);
    QVERIFY(qAbs(softStep - 0.35f) < 1e-5f);
}

void TstAudioAnalyzer::barMetricsAdaptiveByColumns()
{
    // 默认 560 CSS px，左右内边距各 22 → 绘图区 516
    const double plotW = 560.0 - 44.0;
    const BarMetrics m48 = AudioAnalyzer::barMetrics(plotW, 48);
    QVERIFY(std::abs(m48.slot - 516.0 / 48.0) < 1e-9);
    QVERIFY(std::abs(m48.barWidth - 7.74) < 0.2);

    const BarMetrics m96 = AudioAnalyzer::barMetrics(plotW, 96);
    QVERIFY(m96.barWidth < m48.barWidth);
    QVERIFY(m96.gap < m48.gap);
    QVERIFY(m96.barWidth > 0.0);

    const BarMetrics m16 = AudioAnalyzer::barMetrics(plotW, 16);
    QVERIFY(m16.barWidth > m48.barWidth);

    // 槽位铺满绘图区：n*slot=plotW，柱+间距=槽宽（极端窄控件由 minBar 兜底）；
    // 实际占用 = n*bar+(n-1)*gap = plotW-gap（末槽右侧留一个间距）
    for (int cols : { 16, 48, 96 }) {
        const BarMetrics m = AudioAnalyzer::barMetrics(plotW, cols);
        QVERIFY(std::abs(cols * m.slot - plotW) < 1e-9);
        QVERIFY(m.gap >= 0.5 && m.gap <= 4.0);
        QVERIFY2(std::abs((m.barWidth + m.gap) - m.slot) < 1e-9,
                 qPrintable(QString::number(m.barWidth + m.gap)));
        const double total = cols * m.barWidth + (cols - 1) * m.gap;
        QVERIFY2(std::abs(total - (plotW - m.gap)) < 1e-9, qPrintable(QString::number(total)));
    }

    // 极端窄控件仍为正且不低于最小柱宽
    const BarMetrics tiny = AudioAnalyzer::barMetrics(1.0, 96);
    QVERIFY(tiny.barWidth >= 0.75);
    QVERIFY(tiny.gap >= 0.5);
    QCOMPARE(AudioAnalyzer::barMetrics(plotW, 0).slot, AudioAnalyzer::barMetrics(plotW, 2).slot);
}

void TstAudioAnalyzer::waveAndRingStrokeAdaptive()
{
    // 560 宽 / 48 段 → slot 10.75 → *0.35=3.76 → 钳制 3.5
    QVERIFY(qAbs(AudioAnalyzer::waveStrokeWidth(516.0 / 48.0) - 3.5) < 1e-9);
    // 96 段 → slot 5.375 → 1.88
    QVERIFY(qAbs(AudioAnalyzer::waveStrokeWidth(516.0 / 96.0) - 1.88125) < 1e-6);
    // 下限 1
    QCOMPARE(AudioAnalyzer::waveStrokeWidth(0.5), 1.0);

    // 环形：R=32 / 48 段 → 2π*32/48*0.42 ≈ 1.759
    QVERIFY(qAbs(AudioAnalyzer::ringStrokeWidth(32.0, 48) - 1.759) < 0.01);
    // 16 段更粗
    QVERIFY(qAbs(AudioAnalyzer::ringStrokeWidth(32.0, 16) - 5.278) < 0.01);
    // 96 段钳到 1
    QCOMPARE(AudioAnalyzer::ringStrokeWidth(32.0, 96), 1.0);
    // 大半径钳到 8
    QCOMPARE(AudioAnalyzer::ringStrokeWidth(500.0, 4), 8.0);
}

void TstAudioAnalyzer::paletteColorsAndInterpolation()
{
    QCOMPARE(AudioAnalyzer::paletteColors(Palette::Neon).size(), 4);
    QCOMPARE(AudioAnalyzer::paletteColors(Palette::Rainbow).size(), 6);
    QCOMPARE(AudioAnalyzer::paletteColors(Palette::Ice).size(), 3);
    QCOMPARE(AudioAnalyzer::paletteColors(Palette::Sunset).size(), 4);
    QCOMPARE(AudioAnalyzer::paletteColors(Palette::Custom, QColor("#112233"), QColor("#445566")).size(), 2);

    const QColor c0 = AudioAnalyzer::paletteColorAt(Palette::Neon, 0.0);
    const QColor c1 = AudioAnalyzer::paletteColorAt(Palette::Neon, 1.0);
    QCOMPARE(c0.name().toLower(), QStringLiteral("#22d3ee"));
    QCOMPARE(c1.name().toLower(), QStringLiteral("#f472b6"));

    const QColor custom = AudioAnalyzer::paletteColorAt(Palette::Custom, 0.5, QColor("#000000"), QColor("#ffffff"));
    QVERIFY(qAbs(custom.red() - 128) <= 1 && qAbs(custom.green() - 128) <= 1 && qAbs(custom.blue() - 128) <= 1);
}

void TstAudioAnalyzer::pcmChunkerSplitsFrames()
{
    PcmChunker chunker(4);
    const QByteArray stream = pcmBytes({ 1, -2, 3, -4, 5, -6, 7, -8, 9, 10, 11, 12 });
    // 24 字节 = 12 样本；先喂 5 字节（2 样本 + 1 字节残留）
    QVector<QVector<qint16>> frames = chunker.feed(stream.left(5));
    QCOMPARE(frames.size(), 0);
    QCOMPARE(chunker.pendingSamples(), 2);

    // 再喂 10 字节 → 缓冲 15 字节 → 凑出 1 帧（样本 1..4），剩 7 字节
    frames = chunker.feed(stream.mid(5, 10));
    QCOMPARE(frames.size(), 1);
    QCOMPARE(frames.at(0).size(), 4);
    QCOMPARE(frames.at(0).at(0), qint16(1));
    QCOMPARE(frames.at(0).at(1), qint16(-2));
    QCOMPARE(frames.at(0).at(2), qint16(3));
    QCOMPARE(frames.at(0).at(3), qint16(-4));
    QCOMPARE(chunker.pendingSamples(), 3);

    // 剩余 9 字节 → 缓冲 16 字节 → 2 帧（样本 5..8、9..12）
    frames = chunker.feed(stream.mid(15));
    QCOMPARE(frames.size(), 2);
    QCOMPARE(frames.at(0).at(0), qint16(5));
    QCOMPARE(frames.at(0).at(3), qint16(-8));
    QCOMPARE(frames.at(1).at(0), qint16(9));
    QCOMPARE(frames.at(1).at(3), qint16(12));
    QCOMPARE(chunker.pendingSamples(), 0);

    chunker.reset();
    QCOMPARE(chunker.pendingSamples(), 0);
}

void TstAudioAnalyzer::pcmChunkerLargeStream()
{
    // 大流量跨包输入：帧内容与顺序正确（单次移除已消费字节，不再逐帧 remove）
    PcmChunker chunker(1024);
    QVector<qint16> expected(1024 * 20);
    for (int i = 0; i < expected.size(); ++i)
        expected[i] = static_cast<qint16>((i * 37) % 30000 - 15000);
    QByteArray bytes;
    bytes.reserve(expected.size() * 2);
    for (qint16 v : expected) {
        bytes.append(static_cast<char>(v & 0xff));
        bytes.append(static_cast<char>((v >> 8) & 0xff));
    }
    QVector<QVector<qint16>> frames;
    int pos = 0;
    while (pos < bytes.size()) {
        const int n = qMin(3333, bytes.size() - pos);
        frames += chunker.feed(bytes.mid(pos, n));
        pos += n;
    }
    QCOMPARE(frames.size(), 20);
    for (int f = 0; f < 20; ++f) {
        QCOMPARE(frames.at(f).size(), 1024);
        for (int i = 0; i < 1024; i += 97)
            QCOMPARE(frames.at(f).at(i), expected.at(f * 1024 + i));
    }
    QCOMPARE(chunker.pendingSamples(), 0);

    // 一次喂入多帧数据一次性全部切出
    PcmChunker bulk(4);
    const auto got = bulk.feed(pcmBytes({ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 }));
    QCOMPARE(got.size(), 3);
    QCOMPARE(got.at(2).at(3), qint16(12));
    QCOMPARE(bulk.pendingSamples(), 0);
}

void TstAudioAnalyzer::displayAlphaFrameRateIndependent()
{
    // 60fps 系数应≈旧固定系数 0.35；15fps 更大；上限 1
    const float a60 = AudioAnalyzer::displayAlpha(1.0 / 60.0);
    const float a15 = AudioAnalyzer::displayAlpha(1.0 / 15.0);
    QVERIFY2(qAbs(a60 - 0.35f) < 0.01f, qPrintable(QString::number(a60)));
    QVERIFY2(a15 > 0.7f && a15 <= 1.0f, qPrintable(QString::number(a15)));
    QVERIFY(a15 > a60);
    QVERIFY(AudioAnalyzer::displayAlpha(0.0) > 0.0f);
    QVERIFY(AudioAnalyzer::displayAlpha(10.0) <= 1.0f);

    // 指数衰减可组合：两段 20ms ≈ 一段 40ms
    const float one = AudioAnalyzer::displayAlpha(0.04);
    const float half = AudioAnalyzer::displayAlpha(0.02);
    const float two = 1.0f - (1.0f - half) * (1.0f - half);
    QVERIFY2(qAbs(one - two) < 1e-4f, qPrintable(QString::number(one - two)));
}

void TstAudioAnalyzer::silentFramePrecheck()
{
    QVERIFY(AudioAnalyzer::isSilentFrame(QVector<qint16>()));
    QVERIFY(AudioAnalyzer::isSilentFrame(QVector<qint16>(1024, 0)));

    QVector<qint16> quiet(1024, 0);
    quiet[100] = -15;
    quiet[101] = 15;
    QVERIFY(AudioAnalyzer::isSilentFrame(quiet));
    QVERIFY(!AudioAnalyzer::isSilentFrame(quiet, 8));

    QVector<qint16> loud(1024, 0);
    loud[500] = 16;
    QVERIFY(!AudioAnalyzer::isSilentFrame(loud));

    QVector<qint16> minInt16(1024, 0);
    minInt16[7] = std::numeric_limits<qint16>::min();
    QVERIFY(!AudioAnalyzer::isSilentFrame(minInt16));

    // 正常幅度单音不得被误判为静音
    QVERIFY(!AudioAnalyzer::isSilentFrame(makeTone(1000.0, 0.5)));
    QVERIFY(!AudioAnalyzer::isSilentFrame(makeTone(1000.0, 0.002)));
}

void TstAudioAnalyzer::captureReportsMissingTools()
{
    // 把 PATH 指向空目录，模拟系统未安装 parec/pactl/pw-cat：应立即给出安装指引
    const QByteArray oldPath = qgetenv("PATH");
    qputenv("PATH", QByteArray("/nonexistent-path-for-audio-test"));

    AudioCapture capture;
    QSignalSpy errorSpy(&capture, &AudioCapture::errorTextChanged);
    capture.start();

    const bool ok = capture.state() == AudioCapture::State::Unavailable
            && capture.lastError().contains(QStringLiteral("pulseaudio-utils"))
            && capture.lastError().contains(QStringLiteral("pipewire-bin"))
            && errorSpy.count() >= 1;
    const QString detail = capture.lastError();
    capture.stop();

    if (oldPath.isEmpty())
        qunsetenv("PATH");
    else
        qputenv("PATH", oldPath);

    QVERIFY2(ok, qPrintable(detail));
}

QTEST_GUILESS_MAIN(TstAudioAnalyzer)
#include "tst_audioanalyzer.moc"
