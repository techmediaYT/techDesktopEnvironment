#pragma once

#include <QObject>
#include <QProcess>
#include <QFile>
#include "AsyncProcess.h"
#include <QStandardPaths>
#include <QRegularExpression>
#include <QVariantList>
#include <QVariantMap>
#include <QStringList>
#include <QSettings>

// Display configuration through wlr-randr. This is the standard output
// configuration utility for wlroots-based Wayland compositors (including
// Sway and labwc). Unsupported compositors report a clear unavailable
// state instead of exposing controls that cannot work.
class DisplaySettingsModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString backend READ backend NOTIFY changed)
    Q_PROPERTY(bool brightnessAvailable READ brightnessAvailable NOTIFY changed)
    Q_PROPERTY(int brightnessPercent READ brightnessPercent NOTIFY changed)
    Q_PROPERTY(bool nightLightAvailable READ nightLightAvailable NOTIFY changed)
    Q_PROPERTY(bool nightLightEnabled READ nightLightEnabled NOTIFY changed)
    Q_PROPERTY(int nightLightTemperature READ nightLightTemperature NOTIFY changed)

public:
    explicit DisplaySettingsModel(QObject *parent = nullptr) : QObject(parent)
    {
        refresh();
        m_brightnessAvailable = !QStandardPaths::findExecutable(QStringLiteral("brightnessctl")).isEmpty();
        if (m_brightnessAvailable) refreshBrightness();
        m_nightLightAvailable = !QStandardPaths::findExecutable(QStringLiteral("gammastep")).isEmpty();
        QSettings settings(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        m_nightLightEnabled = settings.value(QStringLiteral("display/nightLightEnabled"), false).toBool();
        m_nightLightTemperature = qBound(2700, settings.value(QStringLiteral("display/nightLightTemperature"), 4500).toInt(), 6500);
        if (m_nightLightAvailable && m_nightLightEnabled) applyNightLight();
    }

    bool available() const { return m_available; }
    QVariantList outputs() const { return m_outputs; }
    QString message() const { return m_message; }
    QString backend() const { return m_backend; }
    bool brightnessAvailable() const { return m_brightnessAvailable; }
    int brightnessPercent() const { return m_brightnessPercent; }
    bool nightLightAvailable() const { return m_nightLightAvailable; }
    bool nightLightEnabled() const { return m_nightLightEnabled; }
    int nightLightTemperature() const { return m_nightLightTemperature; }

    Q_INVOKABLE void setNightLightEnabled(bool enabled)
    {
        if (!m_nightLightAvailable) return;
        if (enabled) {
            if (!applyNightLight()) { m_message = QStringLiteral("Could not start gammastep. Check compositor gamma-control support."); emit changed(); return; }
        } else {
            stopNightLight();
        }
        m_nightLightEnabled = enabled;
        QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue(QStringLiteral("display/nightLightEnabled"), enabled);
        emit changed();
    }

    Q_INVOKABLE void setNightLightTemperature(int temperature)
    {
        m_nightLightTemperature = qBound(2700, temperature, 6500);
        QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue(QStringLiteral("display/nightLightTemperature"), m_nightLightTemperature);
        if (m_nightLightEnabled) applyNightLight();
        emit changed();
    }

    Q_INVOKABLE void refreshBrightness()
    {
        if (!m_brightnessAvailable) return;
        tde::run(this, QStringLiteral("brightnessctl"), {QStringLiteral("-m")}, [this](bool ok, const QString &output) {
            const QStringList fields = output.trimmed().split(QLatin1Char(','));
            if (!ok || fields.size() < 5) {
                if (m_brightnessAvailable) { m_brightnessAvailable = false; emit changed(); }
                return;
            }
            QString percentage = fields.at(4).trimmed();
            percentage.remove(QLatin1Char('%'));
            bool conv = false;
            const int value = percentage.toInt(&conv);
            if (conv && value != m_brightnessPercent) { m_brightnessPercent = qBound(0, value, 100); emit changed(); }
        });
    }

    Q_INVOKABLE void setBrightnessPercent(int percent)
    {
        if (!m_brightnessAvailable) return;
        const int value = qBound(1, percent, 100);
        if (value != m_brightnessPercent) { m_brightnessPercent = value; emit changed(); } // optimistic
        m_wantBrightness = value;
        pumpBrightness();
    }

    Q_INVOKABLE void refresh()
    {
        if (m_refreshing) { m_refreshAgain = true; return; }
        m_refreshing = true;
        tde::run(this, QStringLiteral("wlr-randr"), {}, [this](bool ok, const QString &output) {
            if (ok) { parseWlr(output); finishRefresh(); return; }
            tde::run(this, QStringLiteral("kscreen-doctor"), {QStringLiteral("-o")}, [this](bool kok, const QString &kdeText) {
                if (kok) {
                    parseKscreen(kdeText);
                } else {
                    m_available = false;
                    m_outputs.clear();
                    m_message = QStringLiteral("No supported display backend found. Install wlr-randr (wlroots) or kscreen-doctor (KDE Plasma).");
                    emit changed();
                }
                finishRefresh();
            }, 6000);
        }, 6000);
    }

    Q_INVOKABLE void setScale(const QString &output, const QString &scale)
    {
        if (!m_available || output.isEmpty()) return;
        bool ok = false;
        const double value = scale.toDouble(&ok);
        if (!ok || value < 0.5 || value > 3.0) return;
        if (m_backend == QStringLiteral("kscreen"))
            apply(QStringLiteral("kscreen-doctor"), {QStringLiteral("output.") + output + QStringLiteral(".scale.") + QString::number(value, 'f', 2)},
                  QStringLiteral("Display scale updated"), QStringLiteral("Could not change display scale"));
        else
            apply(QStringLiteral("wlr-randr"), {QStringLiteral("--output"), output, QStringLiteral("--scale"), QString::number(value, 'f', 2)},
                  QStringLiteral("Display scale updated"), QStringLiteral("Could not change display scale"));
    }

    Q_INVOKABLE void setTransform(const QString &output, const QString &transform)
    {
        const QStringList allowed{QStringLiteral("normal"), QStringLiteral("90"), QStringLiteral("180"), QStringLiteral("270"), QStringLiteral("flipped"), QStringLiteral("flipped-90"), QStringLiteral("flipped-180"), QStringLiteral("flipped-270")};
        if (!m_available || output.isEmpty() || !allowed.contains(transform)) return;
        if (m_backend == QStringLiteral("kscreen")) {
            const QString rotation = transform == QStringLiteral("90") ? QStringLiteral("4") :
                transform == QStringLiteral("180") ? QStringLiteral("3") :
                transform == QStringLiteral("270") ? QStringLiteral("2") : QStringLiteral("1");
            apply(QStringLiteral("kscreen-doctor"), {QStringLiteral("output.") + output + QStringLiteral(".rotation.") + rotation},
                  QStringLiteral("Display orientation updated"), QStringLiteral("Could not change display orientation"));
        } else {
            apply(QStringLiteral("wlr-randr"), {QStringLiteral("--output"), output, QStringLiteral("--transform"), transform},
                  QStringLiteral("Display orientation updated"), QStringLiteral("Could not change display orientation"));
        }
    }

    Q_INVOKABLE void setOutputEnabled(const QString &output, bool enabled)
    {
        if (!m_available || output.isEmpty()) return;
        const QString okMsg = enabled ? QStringLiteral("Display output enabled") : QStringLiteral("Display output disabled");
        if (m_backend == QStringLiteral("kscreen"))
            apply(QStringLiteral("kscreen-doctor"), {QStringLiteral("output.") + output + (enabled ? QStringLiteral(".enable") : QStringLiteral(".disable"))},
                  okMsg, QStringLiteral("Could not change output state"));
        else
            apply(QStringLiteral("wlr-randr"), {QStringLiteral("--output"), output, enabled ? QStringLiteral("--on") : QStringLiteral("--off")},
                  okMsg, QStringLiteral("Could not change output state"));
    }

    Q_INVOKABLE void setMode(const QString &output, const QString &mode)
    {
        if (!m_available || output.isEmpty() || mode.isEmpty()) return;
        const int at = mode.indexOf(QLatin1Char('@'));
        const int hz = mode.lastIndexOf(QStringLiteral("Hz"));
        if (at <= 0 || hz <= at) return;
        const QString resolution = mode.left(at);
        const QString rate = mode.mid(at + 1, hz - at - 1);
        const QString failMsg = QStringLiteral("Could not change the mode for %1").arg(output);
        if (m_backend == QStringLiteral("kscreen"))
            apply(QStringLiteral("kscreen-doctor"), {QStringLiteral("output.") + output + QStringLiteral(".mode.") + resolution + QStringLiteral("@") + rate},
                  QStringLiteral("Display mode updated"), failMsg);
        else
            apply(QStringLiteral("wlr-randr"), {QStringLiteral("--output"), output,
                  QStringLiteral("--mode"), resolution + QStringLiteral("@") + rate + QStringLiteral("Hz")},
                  QStringLiteral("Display mode updated"), failMsg);
    }

signals:
    void changed();

private:
    void finishRefresh()
    {
        m_refreshing = false;
        if (m_refreshAgain) { m_refreshAgain = false; refresh(); }
    }

    void parseKscreen(const QString &kdeText)
    {
        QVariantList kdeOutputs;
            QVariantMap currentOutput;
            QStringList kdeModes;
            const QRegularExpression headerRe(QStringLiteral("^Output:\\s+(\\d+)\\s+(\\S+)\\s+(enabled|disabled)\\s+(connected|disconnected)"));
            const QRegularExpression kdeModeRe(QStringLiteral("(\\d+x\\d+@[0-9.]+)(\\*)?"));
            auto commitKdeOutput = [&]() {
                if (currentOutput.isEmpty()) return;
                currentOutput.insert(QStringLiteral("modes"), kdeModes);
                kdeOutputs.append(currentOutput);
                currentOutput.clear();
                kdeModes.clear();
            };
            for (const QString &line : kdeText.split(QLatin1Char('\n'))) {
                const auto header = headerRe.match(line);
                if (header.hasMatch()) {
                    commitKdeOutput();
                    currentOutput.insert(QStringLiteral("id"), header.captured(1));
                    currentOutput.insert(QStringLiteral("name"), header.captured(2));
                    currentOutput.insert(QStringLiteral("enabled"), header.captured(3) == QStringLiteral("enabled"));
                    currentOutput.insert(QStringLiteral("currentMode"), QString());
                    currentOutput.insert(QStringLiteral("scale"), QStringLiteral("1"));
                    currentOutput.insert(QStringLiteral("transform"), QStringLiteral("normal"));
                    continue;
                }
                if (currentOutput.isEmpty()) continue;
                if (line.trimmed().startsWith(QStringLiteral("Scale:")))
                    currentOutput.insert(QStringLiteral("scale"), line.section(QLatin1Char(':'), 1).trimmed());
                if (line.trimmed().startsWith(QStringLiteral("Rotation:"))) {
                    const QString rotation = line.section(QLatin1Char(':'), 1).trimmed();
                    currentOutput.insert(QStringLiteral("transform"), rotation == QStringLiteral("2") ? QStringLiteral("90") :
                        rotation == QStringLiteral("3") ? QStringLiteral("180") :
                        rotation == QStringLiteral("4") ? QStringLiteral("270") : QStringLiteral("normal"));
                }
                auto it = kdeModeRe.globalMatch(line);
                while (it.hasNext()) {
                    const auto match = it.next();
                    const QString mode = match.captured(1) + QStringLiteral("Hz");
                    kdeModes.append(mode);
                    if (!match.captured(2).isEmpty()) currentOutput.insert(QStringLiteral("currentMode"), mode);
                }
            }
            commitKdeOutput();
            m_outputs = kdeOutputs;
            m_backend = QStringLiteral("kscreen");
            m_available = !kdeOutputs.isEmpty();
            m_message = m_available ? QStringLiteral("%1 display output(s) detected through KDE KScreen").arg(kdeOutputs.size())
                                    : QStringLiteral("KScreen did not report any display outputs.");
            emit changed();
    }

    void parseWlr(const QString &output)
    {
        m_backend = QStringLiteral("wlr-randr");
        QVariantList result;
        QVariantMap current;
        QStringList modes;
        const QStringList lines = output.split(QLatin1Char('\n'));
        const QRegularExpression modeRe(QStringLiteral("^\\s+(\\d+x\\d+) px,\\s*([0-9.]+) Hz(.*)$"));
        auto commitOutput = [&]() {
            if (current.isEmpty()) return;
            current.insert(QStringLiteral("modes"), modes);
            result.append(current);
            current.clear();
            modes.clear();
        };

        for (const QString &line : lines) {
            if (line.isEmpty()) continue;
            if (!line.startsWith(QLatin1Char(' ')) && !line.startsWith(QLatin1Char('\t'))) {
                commitOutput();
                const int space = line.indexOf(QLatin1Char(' '));
                const QString name = space < 0 ? line.trimmed() : line.left(space);
                current.insert(QStringLiteral("id"), name);
                current.insert(QStringLiteral("name"), name);
                current.insert(QStringLiteral("enabled"), false);
                current.insert(QStringLiteral("currentMode"), QString());
            current.insert(QStringLiteral("scale"), QStringLiteral("1"));
            current.insert(QStringLiteral("transform"), QStringLiteral("normal"));
                continue;
            }
            if (line.contains(QStringLiteral("Enabled: yes"))) current.insert(QStringLiteral("enabled"), true);
            if (line.trimmed().startsWith(QStringLiteral("Scale:"))) current.insert(QStringLiteral("scale"), line.section(QLatin1Char(':'), 1).trimmed());
            if (line.trimmed().startsWith(QStringLiteral("Transform:"))) current.insert(QStringLiteral("transform"), line.section(QLatin1Char(':'), 1).trimmed());
            const auto match = modeRe.match(line);
            if (match.hasMatch()) {
                const QString mode = QStringLiteral("%1@%2Hz").arg(match.captured(1), QString::number(match.captured(2).toDouble(), 'f', 2));
                modes.append(mode);
                if (match.captured(3).contains(QStringLiteral("current"))) current.insert(QStringLiteral("currentMode"), mode);
            }
        }
        commitOutput();

        m_outputs = result;
        m_available = !result.isEmpty();
        m_message = m_available ? QStringLiteral("%1 display output(s) detected").arg(result.size())
                                : QStringLiteral("No display outputs detected.");
        emit changed();
    }

    void pumpBrightness()
    {
        if (m_brightnessBusy || m_wantBrightness < 0) return;
        const int v = m_wantBrightness;
        m_wantBrightness = -1;
        m_brightnessBusy = true;
        tde::run(this, QStringLiteral("brightnessctl"), {QStringLiteral("set"), QStringLiteral("%1%").arg(v)}, [this](bool, const QString &) {
            m_brightnessBusy = false;
            if (m_wantBrightness >= 0) pumpBrightness(); else refreshBrightness();
        });
    }

    // On Wayland (wlr-gamma-control) the colour ramp only lasts while the
    // client that set it stays alive, so gammastep is left running
    // detached -- not tied to tSettings' lifetime -- and tracked by PID
    // (same approach as the swayidle manager in PowerManager).
    void killNightLight()
    {
        QSettings settings(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        const qint64 oldPid = settings.value(QStringLiteral("display/gammastepPid"), 0).toLongLong();
        if (oldPid > 1) {
            QFile cmdline(QStringLiteral("/proc/%1/cmdline").arg(oldPid));
            if (cmdline.open(QIODevice::ReadOnly) && cmdline.readAll().contains("gammastep"))
                tde::run(this, QStringLiteral("kill"), {QStringLiteral("-TERM"), QString::number(oldPid)});
        }
        settings.remove(QStringLiteral("display/gammastepPid"));
    }
    bool applyNightLight()
    {
        killNightLight();
        qint64 pid = 0;
        const bool started = QProcess::startDetached(QStringLiteral("gammastep"),
            {QStringLiteral("-O"), QString::number(m_nightLightTemperature)}, QString(), &pid);
        if (started) QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue(QStringLiteral("display/gammastepPid"), pid);
        return started;
    }
    void stopNightLight()
    {
        killNightLight();
        tde::run(this, QStringLiteral("gammastep"), {QStringLiteral("-x")}); // reset ramps (X11/one-shot case)
    }
    // Runs a display-tool command, then reports and re-reads outputs.
    void apply(const QString &program, const QStringList &args, const QString &okMessage, const QString &failMessage)
    {
        tde::run(this, program, args, [this, okMessage, failMessage](bool ok, const QString &) {
            m_message = ok ? okMessage : failMessage;
            if (ok) refresh(); else emit changed();
        }, 6000);
    }
    bool m_refreshing = false;
    bool m_refreshAgain = false;
    bool m_brightnessBusy = false;
    int m_wantBrightness = -1;
    bool m_available = false;
    bool m_brightnessAvailable = false;
    int m_brightnessPercent = 100;
    bool m_nightLightAvailable = false;
    bool m_nightLightEnabled = false;
    int m_nightLightTemperature = 4500;
    QVariantList m_outputs;
    QString m_message;
    QString m_backend;
};
