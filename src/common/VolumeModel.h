#pragma once

#include <QObject>
#include <QProcess>
#include "AsyncProcess.h"
#include <QStandardPaths>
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
        m_available = !QStandardPaths::findExecutable(QStringLiteral("wpctl")).isEmpty();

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
        if (!m_available || m_devicesBusy) return;
        m_devicesBusy = true;
        tde::run(this, QStringLiteral("wpctl"), {QStringLiteral("status"), QStringLiteral("-n")},
                 [this](bool ok, const QString &output) {
                     m_devicesBusy = false;
                     if (ok) parseDevices(output);
                 });
    }

    Q_INVOKABLE void setDefaultOutput(const QString &id)
    {
        if (!m_available || id.isEmpty()) return;
        tde::run(this, QStringLiteral("wpctl"), {QStringLiteral("set-default"), id}, [this](bool ok, const QString &) { if (ok) refreshDevices(); });
    }
    Q_INVOKABLE void setDefaultInput(const QString &id)
    {
        if (!m_available || id.isEmpty()) return;
        tde::run(this, QStringLiteral("wpctl"), {QStringLiteral("set-default"), id}, [this](bool ok, const QString &) { if (ok) refreshDevices(); });
    }

    Q_INVOKABLE void setInputVolumePercent(int percent)
    {
        if (!m_available) return;
        const QString fraction = QString::number(qBound(0, percent, 100) / 100.0, 'f', 2);
        m_inputVolumePercent = qBound(0, percent, 100);
        emit changed();
        tde::run(this, QStringLiteral("wpctl"), {QStringLiteral("set-volume"), QStringLiteral("@DEFAULT_AUDIO_SOURCE@"), fraction},
                 [this](bool, const QString &) { refresh(); });
    }

    Q_INVOKABLE void setInputMuted(bool muted)
    {
        if (!m_available) return;
        m_inputMuted = muted;
        emit changed();
        tde::run(this, QStringLiteral("wpctl"), {QStringLiteral("set-mute"), QStringLiteral("@DEFAULT_AUDIO_SOURCE@"), muted ? QStringLiteral("1") : QStringLiteral("0")},
                 [this](bool, const QString &) { refresh(); });
    }

    Q_INVOKABLE void setApplicationVolume(const QString &id, int percent)
    {
        if (!m_available || id.isEmpty()) return;
        const QString fraction = QString::number(qBound(0, percent, 150) / 100.0, 'f', 2);
        tde::run(this, QStringLiteral("wpctl"), {QStringLiteral("set-volume"), id, fraction},
                 [this](bool, const QString &) { refreshDevices(); });
    }

    Q_INVOKABLE void setApplicationMuted(const QString &id, bool muted)
    {
        if (!m_available || id.isEmpty()) return;
        tde::run(this, QStringLiteral("wpctl"), {QStringLiteral("set-mute"), id, muted ? QStringLiteral("1") : QStringLiteral("0")},
                 [this](bool, const QString &) { refreshDevices(); });
    }

    void setVolumePercent(int percent)
    {
        if (!m_available) {
            return;
        }
        // Optimistic: the slider/tile updates at once; commands are
        // coalesced so a drag keeps at most one wpctl process in flight.
        const int clamped = qBound(0, percent, 100);
        if (clamped != m_volumePercent) { m_volumePercent = clamped; emit changed(); }
        m_wantVolume = clamped;
        pumpVolume();
    }

    void setMuted(bool muted)
    {
        if (!m_available) {
            return;
        }
        m_muted = muted;
        emit changed();
        tde::run(this, QStringLiteral("wpctl"),
                 {QStringLiteral("set-mute"), QStringLiteral("@DEFAULT_AUDIO_SINK@"),
                  muted ? QStringLiteral("1") : QStringLiteral("0")},
                 [this](bool, const QString &) { refresh(); });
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
    void parseDevices(const QString &output)
    {
        QVariantList outputs;
        QVariantList inputs;
        QVariantList streams;
        QString section;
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

    void pumpVolume()
    {
        if (m_volumeBusy || m_wantVolume < 0) return;
        const QString fraction = QString::number(m_wantVolume / 100.0, 'f', 2);
        m_wantVolume = -1;
        m_volumeBusy = true;
        tde::run(this, QStringLiteral("wpctl"),
                 {QStringLiteral("set-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@"), fraction},
                 [this](bool, const QString &) {
                     m_volumeBusy = false;
                     if (m_wantVolume >= 0) pumpVolume(); else refresh();
                 });
    }

    void refresh()
    {
        if (m_refreshing) return;
        m_refreshing = true;
        tde::run(this, QStringLiteral("wpctl"),
                 {QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@")},
                 [this](bool ok, const QString &output) {
            // Output looks like: "Volume: 0.45" or "Volume: 0.45 [MUTED]"
            static const QRegularExpression re(QStringLiteral("Volume:\\s*([0-9.]+)"));
            bool changedAny = false;
            // Skip applying while a user change is in flight, or the
            // slider would briefly jump back to the old value.
            if (ok && !m_volumeBusy && m_wantVolume < 0) {
                const auto match = re.match(output);
                if (match.hasMatch()) {
                    const int newPercent = qRound(match.captured(1).toDouble() * 100.0);
                    if (newPercent != m_volumePercent) { m_volumePercent = newPercent; changedAny = true; }
                }
                const bool newMuted = output.contains(QStringLiteral("[MUTED]"));
                if (newMuted != m_muted) { m_muted = newMuted; changedAny = true; }
            }
            tde::run(this, QStringLiteral("wpctl"),
                     {QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SOURCE@")},
                     [this, changedAny](bool ok2, const QString &inputOutput) {
                bool changed2 = changedAny;
                if (ok2) {
                    const auto inputMatch = re.match(inputOutput);
                    if (inputMatch.hasMatch()) {
                        const int nextInput = qRound(inputMatch.captured(1).toDouble() * 100.0);
                        if (nextInput != m_inputVolumePercent) { m_inputVolumePercent = nextInput; changed2 = true; }
                    }
                    const bool nextInputMuted = inputOutput.contains(QStringLiteral("[MUTED]"));
                    if (nextInputMuted != m_inputMuted) { m_inputMuted = nextInputMuted; changed2 = true; }
                }
                m_refreshing = false;
                if (changed2) emit changed();
            }, 1500);
        }, 1500);
    }

    bool m_available = false;
    bool m_refreshing = false;
    bool m_devicesBusy = false;
    bool m_volumeBusy = false;
    int m_wantVolume = -1;
    int m_volumePercent = 0;
    bool m_muted = false;
    int m_inputVolumePercent = 0;
    bool m_inputMuted = false;
    QTimer m_pollTimer;
    QVariantList m_outputDevices;
    QVariantList m_inputDevices;
    QVariantList m_appStreams;
};
