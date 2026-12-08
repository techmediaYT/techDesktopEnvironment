#pragma once

#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QRegularExpression>
#include <QDebug>
#include <QVariantList>
#include <QVariantMap>

// Real system volume/mute state via `wpctl` (WirePlumber's CLI, part of
// PipeWire) -- PipeWire has replaced PulseAudio as the default audio
// server on effectively every mainstream distro this project targets
// (Fedora, Arch, Ubuntu 22.10+), and wpctl ships with it, so this needs
// no extra runtime dependency beyond what the audio stack already
// provides.
//
// There's no D-Bus interface for this (PipeWire's own IPC isn't D-Bus,
// and the old PulseAudio D-Bus module isn't loaded by default anywhere)
// -- process invocation is the actual standard way desktop shells talk
// to it without linking libpipewire directly, which would be a much
// heavier dependency for a quick-settings volume icon.
//
// Registered as a QML singleton (see topbar/main.cpp).
class VolumeModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(int volumePercent READ volumePercent WRITE setVolumePercent NOTIFY changed)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY changed)
    Q_PROPERTY(QVariantList outputDevices READ outputDevices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList inputDevices READ inputDevices NOTIFY devicesChanged)
    Q_PROPERTY(int inputVolumePercent READ inputVolumePercent NOTIFY changed)
    Q_PROPERTY(bool inputMuted READ inputMuted NOTIFY changed)
    Q_PROPERTY(QVariantList appStreams READ appStreams NOTIFY devicesChanged)

public:
    explicit VolumeModel(QObject *parent = nullptr) : QObject(parent)
    {
        // Confirm wpctl actually exists before relying on it -- a
        // missing binary makes every QProcess call below fail
        // individually anyway, but checking once up front lets
        // `available` reflect that cleanly instead of guessing from
        // repeated process-start failures.
        QProcess which;
        which.start(QStringLiteral("which"), {QStringLiteral("wpctl")});
        which.waitForFinished(1000);
        m_available = (which.exitCode() == 0);

        if (!m_available) {
            qWarning() << "VolumeModel: wpctl not found on PATH -- volume tile will show as unavailable";
            return;
        }

        refresh();
        refreshDevices();

        // wpctl has no push/subscribe mode -- poll instead. 1s is
        // frequent enough that external changes (media keys, another
        // app adjusting volume) show up promptly without meaningfully
        // taxing anything.
        m_pollTimer.setInterval(1000);
        connect(&m_pollTimer, &QTimer::timeout, this, &VolumeModel::refresh);
        m_pollTimer.start();
    }

    bool available() const { return m_available; }
    int volumePercent() const { return m_volumePercent; }
    bool muted() const { return m_muted; }
    QVariantList outputDevices() const { return m_outputDevices; }
    QVariantList inputDevices() const { return m_inputDevices; }
    int inputVolumePercent() const { return m_inputVolumePercent; }
    bool inputMuted() const { return m_inputMuted; }
    QVariantList appStreams() const { return m_appStreams; }

    Q_INVOKABLE void refreshDevices()
    {
        if (!m_available) return;
        QProcess process;
        process.start(QStringLiteral("wpctl"), {QStringLiteral("status"), QStringLiteral("-n")});
        if (!process.waitForFinished(1800) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) return;
        QVariantList outputs;
        QVariantList inputs;
        QVariantList streams;
        QString section;
        const QString output = QString::fromUtf8(process.readAllStandardOutput());
        const QRegularExpression rowRe(QStringLiteral("^\\s*[*]?\\s*(\\d+)\\.\\s+(.+?)(?:\\s+\\[vol:.*)?$"));
        for (const QString &line : output.split(QLatin1Char('\n'))) {
            if (line.contains(QStringLiteral("Sinks:"))) { section = QStringLiteral("sink"); continue; }
            if (line.contains(QStringLiteral("Sources:"))) { section = QStringLiteral("source"); continue; }
            if (line.contains(QStringLiteral("Streams:"))) { section = QStringLiteral("stream"); continue; }
            if (line.contains(QStringLiteral("Filters:"))) { section.clear(); continue; }
            if (section.isEmpty()) continue;
            QString normalized = line;
            normalized.remove(QRegularExpression(QStringLiteral("[│├└─]")));
            const auto match = rowRe.match(normalized);
            if (!match.hasMatch()) continue;
            QVariantMap item;
            item.insert(QStringLiteral("id"), match.captured(1));
            item.insert(QStringLiteral("name"), match.captured(2).trimmed());
            item.insert(QStringLiteral("isDefault"), line.contains(QLatin1Char('*')));
            if (section == QStringLiteral("stream")) {
                const QRegularExpression volumeRe(QStringLiteral("\\[vol:\\s*([0-9.]+)"));
                const auto volumeMatch = volumeRe.match(line);
                item.insert(QStringLiteral("volumePercent"), volumeMatch.hasMatch() ? qRound(volumeMatch.captured(1).toDouble() * 100.0) : 100);
                item.insert(QStringLiteral("isMuted"), line.contains(QStringLiteral("[MUTED]")));
            }
            if (section == QStringLiteral("sink")) outputs.append(item);
            else if (section == QStringLiteral("source")) inputs.append(item);
            else streams.append(item);
        }
        if (outputs != m_outputDevices || inputs != m_inputDevices || streams != m_appStreams) {
            m_outputDevices = outputs;
            m_inputDevices = inputs;
            m_appStreams = streams;
            emit devicesChanged();
        }
    }

    Q_INVOKABLE void setDefaultOutput(const QString &id)
    {
        if (!m_available || id.isEmpty()) return;
        if (QProcess::execute(QStringLiteral("wpctl"), {QStringLiteral("set-default"), id}) == 0) refreshDevices();
    }
    Q_INVOKABLE void setDefaultInput(const QString &id)
    {
        if (!m_available || id.isEmpty()) return;
        if (QProcess::execute(QStringLiteral("wpctl"), {QStringLiteral("set-default"), id}) == 0) refreshDevices();
    }

    Q_INVOKABLE void setInputVolumePercent(int percent)
    {
        if (!m_available) return;
        const QString fraction = QString::number(qBound(0, percent, 100) / 100.0, 'f', 2);
        QProcess::execute(QStringLiteral("wpctl"), {QStringLiteral("set-volume"), QStringLiteral("@DEFAULT_AUDIO_SOURCE@"), fraction});
        refresh();
    }

    Q_INVOKABLE void setInputMuted(bool muted)
    {
        if (!m_available) return;
        QProcess::execute(QStringLiteral("wpctl"), {QStringLiteral("set-mute"), QStringLiteral("@DEFAULT_AUDIO_SOURCE@"), muted ? QStringLiteral("1") : QStringLiteral("0")});
        refresh();
    }

    Q_INVOKABLE void setApplicationVolume(const QString &id, int percent)
    {
        if (!m_available || id.isEmpty()) return;
        const QString fraction = QString::number(qBound(0, percent, 150) / 100.0, 'f', 2);
        QProcess::execute(QStringLiteral("wpctl"), {QStringLiteral("set-volume"), id, fraction});
        refreshDevices();
    }

    Q_INVOKABLE void setApplicationMuted(const QString &id, bool muted)
    {
        if (!m_available || id.isEmpty()) return;
        QProcess::execute(QStringLiteral("wpctl"), {QStringLiteral("set-mute"), id, muted ? QStringLiteral("1") : QStringLiteral("0")});
        refreshDevices();
    }

    void setVolumePercent(int percent)
    {
        if (!m_available) {
            return;
        }
        const int clamped = qBound(0, percent, 100);
        // wpctl takes a 0.0-1.0 fraction, not a percent, for
        // set-volume.
        const QString fraction = QString::number(clamped / 100.0, 'f', 2);
        QProcess::execute(QStringLiteral("wpctl"),
                           {QStringLiteral("set-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@"), fraction});
        refresh();
    }

    void setMuted(bool muted)
    {
        if (!m_available) {
            return;
        }
        QProcess::execute(QStringLiteral("wpctl"),
                           {QStringLiteral("set-mute"), QStringLiteral("@DEFAULT_AUDIO_SINK@"),
                            muted ? QStringLiteral("1") : QStringLiteral("0")});
        refresh();
    }

public slots:
    Q_INVOKABLE void toggleMute() { setMuted(!m_muted); }
    // +/-5 steps match the increment most desktops bind to media keys,
    // so a click on the volume tile's step buttons feels familiar.
    Q_INVOKABLE void increaseVolume() { setVolumePercent(m_volumePercent + 5); }
    Q_INVOKABLE void decreaseVolume() { setVolumePercent(m_volumePercent - 5); }

signals:
    void changed();
    void devicesChanged();

private:
    void refresh()
    {
        QProcess getVolume;
        getVolume.start(QStringLiteral("wpctl"),
                         {QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@")});
        if (!getVolume.waitForFinished(1000)) {
            return;
        }
        // Output looks like: "Volume: 0.45" or "Volume: 0.45 [MUTED]"
        const QString output = QString::fromUtf8(getVolume.readAllStandardOutput());
        const QRegularExpression re(QStringLiteral("Volume:\\s*([0-9.]+)"));
        const QRegularExpressionMatch match = re.match(output);

        bool changedAny = false;

        if (match.hasMatch()) {
            const double fraction = match.captured(1).toDouble();
            const int newPercent = qRound(fraction * 100.0);
            if (newPercent != m_volumePercent) { m_volumePercent = newPercent; changedAny = true; }
        }

        QProcess getInput;
        getInput.start(QStringLiteral("wpctl"), {QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SOURCE@")});
        if (getInput.waitForFinished(1000) && getInput.exitStatus() == QProcess::NormalExit && getInput.exitCode() == 0) {
            const QString inputOutput = QString::fromUtf8(getInput.readAllStandardOutput());
            const auto inputMatch = re.match(inputOutput);
            if (inputMatch.hasMatch()) {
                const int nextInput = qRound(inputMatch.captured(1).toDouble() * 100.0);
                if (nextInput != m_inputVolumePercent) { m_inputVolumePercent = nextInput; changedAny = true; }
            }
            const bool nextInputMuted = inputOutput.contains(QStringLiteral("[MUTED]"));
            if (nextInputMuted != m_inputMuted) { m_inputMuted = nextInputMuted; changedAny = true; }
        }
        const bool newMuted = output.contains(QStringLiteral("[MUTED]"));
        if (newMuted != m_muted) { m_muted = newMuted; changedAny = true; }

        if (changedAny) {
            emit changed();
        }
    }

    bool m_available = false;
    int m_volumePercent = 0;
    bool m_muted = false;
    int m_inputVolumePercent = 0;
    bool m_inputMuted = false;
    QTimer m_pollTimer;
    QVariantList m_outputDevices;
    QVariantList m_inputDevices;
    QVariantList m_appStreams;
};
