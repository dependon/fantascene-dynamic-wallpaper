#include "audiocapture.h"

#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QtEndian>

namespace {
constexpr int kFrameSamples = 1024;
constexpr int kSampleRate = 48000;

QString tailAppend(const QString &tail, const QByteArray &bytes)
{
    QString merged = tail + QString::fromUtf8(bytes);
    if (merged.size() > 512)
        merged = merged.right(512);
    return merged.trimmed();
}
}

PcmChunker::PcmChunker(int frameSamples)
{
    setFrameSamples(frameSamples);
}

void PcmChunker::setFrameSamples(int samples)
{
    m_frameSamples = qMax(1, samples);
}

void PcmChunker::reset()
{
    m_buffer.clear();
}

int PcmChunker::pendingSamples() const
{
    return m_buffer.size() / 2;
}

QVector<QVector<qint16>> PcmChunker::feed(const QByteArray &bytes)
{
    QVector<QVector<qint16>> frames;
    if (!bytes.isEmpty())
        m_buffer.append(bytes);
    const int frameBytes = m_frameSamples * 2;
    while (m_buffer.size() >= frameBytes) {
        QVector<qint16> frame(m_frameSamples);
        const char *raw = m_buffer.constData();
        for (int i = 0; i < m_frameSamples; ++i)
            frame[i] = static_cast<qint16>(qFromLittleEndian<qint16>(raw + i * 2));
        frames.append(frame);
        m_buffer.remove(0, frameBytes);
    }
    return frames;
}

AudioCapture::AudioCapture(QObject *parent)
    : QObject(parent)
    , m_chunker(kFrameSamples)
{
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &AudioCapture::onReadyRead);
    connect(m_process, &QProcess::started, this, [this]() {
        m_failCount = 0;
        m_stderrTail.clear();
        setError(QString());
        setState(State::Running);
        if (m_deviceTimer && !m_deviceTimer->isActive())
            m_deviceTimer->start();
    });
    connect(m_process, &QProcess::readyReadStandardError, this, [this]() {
        m_stderrTail = tailAppend(m_stderrTail, m_process->readAllStandardError());
    });
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int exitCode, QProcess::ExitStatus status) {
        onProcessFinished(exitCode, static_cast<int>(status));
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        onProcessError(static_cast<int>(e));
    });

    m_probe = new QProcess(this);
    connect(m_probe, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int, QProcess::ExitStatus) { onProbeFinished(); });
    connect(m_probe, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        m_sinkName.clear();
    });

    m_retryTimer = new QTimer(this);
    m_retryTimer->setSingleShot(true);
    connect(m_retryTimer, &QTimer::timeout, this, &AudioCapture::onRetryTimeout);

    m_deviceTimer = new QTimer(this);
    m_deviceTimer->setInterval(2000);
    connect(m_deviceTimer, &QTimer::timeout, this, &AudioCapture::probeDefaultSink);
}

AudioCapture::~AudioCapture()
{
    stop();
}

void AudioCapture::start()
{
    if (m_state == State::Running || m_state == State::Reconnecting)
        return;
    m_stopping = false;
    m_failCount = 0;
    m_stderrTail.clear();
    setState(State::Reconnecting);
    startProcess();
}

void AudioCapture::stop()
{
    m_stopping = true;
    if (m_retryTimer)
        m_retryTimer->stop();
    if (m_deviceTimer)
        m_deviceTimer->stop();
    if (m_probe && m_probe->state() != QProcess::NotRunning) {
        m_probe->kill();
        m_probe->waitForFinished(100);
    }
    stopProcess();
    m_chunker.reset();
    setState(State::Stopped);
}

void AudioCapture::stopProcess()
{
    if (!m_process)
        return;
    if (m_process->state() != QProcess::NotRunning) {
        m_process->terminate();
        if (!m_process->waitForFinished(300)) {
            m_process->kill();
            m_process->waitForFinished(150);
        }
    }
}

QString AudioCapture::resolveSinkName() const
{
    const QString pactl = QStandardPaths::findExecutable(QStringLiteral("pactl"));
    if (pactl.isEmpty())
        return QString();
    QProcess probe;
    probe.start(pactl, { QStringLiteral("get-default-sink") });
    if (!probe.waitForStarted(300))
        return QString();
    if (!probe.waitForFinished(800))
        return QString();
    return QString::fromUtf8(probe.readAllStandardOutput()).trimmed();
}

void AudioCapture::startProcess()
{
    if (m_stopping || m_state == State::Stopped)
        return;
    if (m_process->state() != QProcess::NotRunning)
        return;

    const QString parec = QStandardPaths::findExecutable(QStringLiteral("parec"));
    const QString pwcat = QStandardPaths::findExecutable(QStringLiteral("pw-cat"));
    const bool havePactl = !QStandardPaths::findExecutable(QStringLiteral("pactl")).isEmpty();

    QString sink = resolveSinkName();
    if (!sink.isEmpty())
        m_sinkName = sink;
    else
        sink = m_sinkName;

    if (!parec.isEmpty()) {
        QString device = QStringLiteral("@DEFAULT_MONITOR@");
        if (!sink.isEmpty())
            device = sink + QStringLiteral(".monitor");
        m_stderrTail.clear();
        m_process->start(parec, {
            QStringLiteral("--device=") + device,
            QStringLiteral("--format=s16le"),
            QStringLiteral("--rate=%1").arg(kSampleRate),
            QStringLiteral("--channels=1"),
            QStringLiteral("--latency-msec=20")
        });
        return;
    }

    if (!pwcat.isEmpty() && !sink.isEmpty()) {
        m_stderrTail.clear();
        m_process->start(pwcat, {
            QStringLiteral("--record"),
            QStringLiteral("--target=") + sink + QStringLiteral(".monitor"),
            QStringLiteral("--rate=%1").arg(kSampleRate),
            QStringLiteral("--channels=1"),
            QStringLiteral("--format=s16")
        });
        return;
    }

    // 区分“缺少采集工具”与“有工具但无输出设备”：前者直接给出安装指引
    const bool missingTools = parec.isEmpty() && (pwcat.isEmpty() || !havePactl);
    if (missingTools)
        setError(QObject::tr("未找到音频采集工具 · 请安装 pulseaudio-utils 或 pipewire-bin"));
    else
        setError(QObject::tr("未检测到音频输出 · 等待 PulseAudio / PipeWire"));
    setState(State::Unavailable);
    scheduleRestart(5000);
}

void AudioCapture::restartProcess()
{
    m_restarting = true;
    stopProcess();
    m_restarting = false;
    m_chunker.reset();
    if (m_deviceTimer)
        m_deviceTimer->stop();
    if (m_stopping || m_state == State::Stopped)
        return;
    setState(State::Reconnecting);
    startProcess();
}

void AudioCapture::scheduleRestart(int delayMs)
{
    if (m_stopping)
        return;
    m_retryTimer->start(qMax(1, delayMs));
}

void AudioCapture::setState(State s)
{
    if (m_state == s)
        return;
    m_state = s;
    Q_EMIT stateChanged(s);
}

void AudioCapture::setError(const QString &text)
{
    if (m_lastError == text)
        return;
    m_lastError = text;
    Q_EMIT errorTextChanged(text);
}

void AudioCapture::onReadyRead()
{
    const QByteArray data = m_process->readAllStandardOutput();
    if (data.isEmpty())
        return;
    const QVector<QVector<qint16>> frames = m_chunker.feed(data);
    for (const QVector<qint16> &frame : frames)
        Q_EMIT pcmFrame(frame);
}

void AudioCapture::onProcessError(int error)
{
    if (m_stopping || m_state == State::Stopped)
        return;
    if (static_cast<QProcess::ProcessError>(error) != QProcess::FailedToStart)
        return;
    if (m_deviceTimer)
        m_deviceTimer->stop();
    ++m_failCount;
    if (m_failCount >= 3) {
        setError(QObject::tr("未检测到音频输出 · 等待 PulseAudio / PipeWire"));
        setState(State::Unavailable);
        scheduleRestart(5000);
    } else {
        setState(State::Reconnecting);
        scheduleRestart(1000);
    }
}

void AudioCapture::onProcessFinished(int exitCode, int exitStatus)
{
    if (m_stopping || m_restarting || m_state == State::Stopped)
        return;
    if (m_deviceTimer)
        m_deviceTimer->stop();
    ++m_failCount;
    const QString detail = m_stderrTail.isEmpty()
            ? QObject::tr("音频采集进程已退出（%1）").arg(exitCode)
            : m_stderrTail;
    Q_UNUSED(exitStatus);
    if (m_failCount >= 3) {
        setError(QObject::tr("未检测到音频输出 · 等待 PulseAudio / PipeWire"));
        setState(State::Unavailable);
        scheduleRestart(5000);
    } else {
        setError(detail);
        setState(State::Reconnecting);
        scheduleRestart(1000);
    }
}

void AudioCapture::onRetryTimeout()
{
    if (m_stopping || m_state == State::Stopped || m_state == State::Running)
        return;
    startProcess();
}

void AudioCapture::probeDefaultSink()
{
    if (m_stopping || m_state != State::Running)
        return;
    if (m_probe->state() != QProcess::NotRunning)
        return;
    const QString pactl = QStandardPaths::findExecutable(QStringLiteral("pactl"));
    if (pactl.isEmpty())
        return;
    m_probe->start(pactl, { QStringLiteral("get-default-sink") });
}

void AudioCapture::onProbeFinished()
{
    if (m_stopping)
        return;
    const QString sink = QString::fromUtf8(m_probe->readAllStandardOutput()).trimmed();
    if (sink.isEmpty())
        return;
    if (sink != m_sinkName) {
        m_sinkName = sink;
        if (m_state == State::Running)
            restartProcess();
    }
}
