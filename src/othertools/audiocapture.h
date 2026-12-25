#ifndef AUDIOCAPTURE_H
#define AUDIOCAPTURE_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QVector>

class QProcess;
class QTimer;

/**
 * 定长 PCM 切帧器：把 parec 管道输出的字节流切成 1024 样本/帧（s16le 单声道）。
 * 纯逻辑，不依赖 QProcess，可单元测试。
 */
class PcmChunker
{
public:
    explicit PcmChunker(int frameSamples = 1024);

    /** 追加字节并返回本次凑齐的完整帧（小端 int16）。 */
    QVector<QVector<qint16>> feed(const QByteArray &bytes);
    void reset();
    int pendingSamples() const;
    void setFrameSamples(int samples);

private:
    QByteArray m_buffer;
    int m_frameSamples{1024};
};

/**
 * 系统音频输出回环采集：pactl 解析默认输出的 monitor 源 → parec 子进程输出
 * 48kHz / 单声道 / s16le PCM → 定长切帧发出 pcmFrame。
 * 无工具或无音频服务时进入 Unavailable 并每 5s 自动重试；默认设备变化时自动重启。
 */
class AudioCapture : public QObject
{
    Q_OBJECT
public:
    enum class State {
        Stopped = 0,
        Running = 1,
        Reconnecting = 2,
        Unavailable = 3
    };
    Q_ENUM(State)

    explicit AudioCapture(QObject *parent = nullptr);
    ~AudioCapture() override;

    State state() const { return m_state; }
    QString lastError() const { return m_lastError; }
    QString sinkName() const { return m_sinkName; }

public Q_SLOTS:
    void start();
    void stop();

Q_SIGNALS:
    void pcmFrame(const QVector<qint16> &samples);
    void stateChanged(AudioCapture::State state);
    void errorTextChanged(const QString &text);

private Q_SLOTS:
    void onReadyRead();
    void onProcessFinished(int exitCode, int exitStatus);
    void onProcessError(int error);
    void onRetryTimeout();
    void onProbeFinished();

private:
    void startProcess();
    void restartProcess();
    void stopProcess();
    void scheduleRestart(int delayMs);
    void probeDefaultSink();
    void setState(State s);
    void setError(const QString &text);
    QString resolveSinkName() const;

    State m_state{State::Stopped};
    QString m_lastError;
    QString m_sinkName;
    QString m_stderrTail;
    int m_failCount{0};
    bool m_stopping{false};
    bool m_restarting{false};

    QProcess *m_process{nullptr};
    QProcess *m_probe{nullptr};
    QTimer *m_retryTimer{nullptr};
    QTimer *m_deviceTimer{nullptr};
    PcmChunker m_chunker;
};

#endif // AUDIOCAPTURE_H
