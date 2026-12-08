#pragma once

#include <QObject>
#include <QProcess>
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
        QProcess which;
        which.start(QStringLiteral("which"), {QStringLiteral("brightnessctl")});
        which.waitForFinished(1000);
        m_brightnessAvailable = which.exitCode() == 0;
        if (m_brightnessAvailable) refreshBrightness();
        QProcess night;
        night.start(QStringLiteral("which"), {QStringLiteral("gammastep")});
        night.waitForFinished(1000);
        m_nightLightAvailable = night.exitCode() == 0;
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
        const int result = enabled ? applyNightLight() : QProcess::execute(QStringLiteral("gammastep"), {QStringLiteral("-x")});
        if (result != 0) { m_message = QStringLiteral("Could not change night-light state. Check compositor gamma-control support."); emit changed(); return; }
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
        QProcess process;
        process.start(QStringLiteral("brightnessctl"), {QStringLiteral("-m")});
        if (!process.waitForFinished(1200) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
            if (m_brightnessAvailable) { m_brightnessAvailable = false; emit changed(); }
            return;
        }
        const QString line = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
        const QStringList fields = line.split(QLatin1Char(','));
        if (fields.size() < 5) {
            if (m_brightnessAvailable) { m_brightnessAvailable = false; emit changed(); }
            return;
        }
        QString percentage = fields.at(4).trimmed();
        percentage.remove(QLatin1Char('%'));
        bool ok = false;
        const int value = percentage.toInt(&ok);
        if (ok && value != m_brightnessPercent) { m_brightnessPercent = qBound(0, value, 100); emit changed(); }
    }

    Q_INVOKABLE void setBrightnessPercent(int percent)
    {
        if (!m_brightnessAvailable) return;
        const int value = qBound(1, percent, 100);
        if (QProcess::execute(QStringLiteral("brightnessctl"), {QStringLiteral("set"), QStringLiteral("%1%").arg(value)}) == 0) refreshBrightness();
    }

    Q_INVOKABLE void refresh()
    {
        QProcess process;
        process.start(QStringLiteral("wlr-randr"));
        if (!process.waitForFinished(1800) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
            QProcess kscreen;
            kscreen.start(QStringLiteral("kscreen-doctor"), {QStringLiteral("-o")});
            if (!kscreen.waitForFinished(2500) || kscreen.exitStatus() != QProcess::NormalExit || kscreen.exitCode() != 0) {
                m_available = false;
                m_outputs.clear();
                m_message = QStringLiteral("No supported display backend found. Install wlr-randr (wlroots) or kscreen-doctor (KDE Plasma).");
                emit changed();
                return;
            }
            QVariantList kdeOutputs;
            QVariantMap currentOutput;
            QStringList kdeModes;
            const QString kdeText = QString::fromUtf8(kscreen.readAllStandardOutput());
            const QRegularExpression headerRe(QStringLiteral("^Output:\\s+(\\d+)\\s+(\\S+)\\s+(enabled|disabled)\\s+(connected|disconnected)"));
            const QRegularExpression kdeModeRe(QStringLiteral("(\\d+x\\d+@[0-9.]+)(\\*)?"));
            auto commitKdeOutput = [&]() {
                if (currentOutput.isEmpty()) return;
                currentOutput.insert(QStringLiteral("modes"), kdeModes);
                kdeOutputs.append(currentOutput);
                currentOutput.clear();
                kdeModes.clear();
            };
            for (const QString &line : kdeText.split(QLatin1Char('\\n'))) {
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
            return;
        }

        m_backend = QStringLiteral("wlr-randr");
        QVariantList result;
        QVariantMap current;
        QStringList modes;
        const QString output = QString::fromUtf8(process.readAllStandardOutput());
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

    Q_INVOKABLE void setScale(const QString &output, const QString &scale)
    {
        if (!m_available || output.isEmpty()) return;
        bool ok = false;
        const double value = scale.toDouble(&ok);
        if (!ok || value < 0.5 || value > 3.0) return;
        QProcess process;
        if (m_backend == QStringLiteral("kscreen"))
            process.start(QStringLiteral("kscreen-doctor"), {QStringLiteral("output.") + output + QStringLiteral(".scale.") + QString::number(value, 'f', 2)});
        else
            process.start(QStringLiteral("wlr-randr"), {QStringLiteral("--output"), output, QStringLiteral("--scale"), QString::number(value, 'f', 2)});
        if (!process.waitForFinished(2500) || process.exitCode() != 0) {
            m_message = QStringLiteral("Could not change display scale");
            emit changed();
            return;
        }
        m_message = QStringLiteral("Display scale updated");
        refresh();
    }

    Q_INVOKABLE void setTransform(const QString &output, const QString &transform)
    {
        const QStringList allowed{QStringLiteral("normal"), QStringLiteral("90"), QStringLiteral("180"), QStringLiteral("270"), QStringLiteral("flipped"), QStringLiteral("flipped-90"), QStringLiteral("flipped-180"), QStringLiteral("flipped-270")};
        if (!m_available || output.isEmpty() || !allowed.contains(transform)) return;
        QProcess process;
        if (m_backend == QStringLiteral("kscreen")) {
            const QString rotation = transform == QStringLiteral("90") ? QStringLiteral("4") :
                transform == QStringLiteral("180") ? QStringLiteral("3") :
                transform == QStringLiteral("270") ? QStringLiteral("2") : QStringLiteral("1");
            process.start(QStringLiteral("kscreen-doctor"), {QStringLiteral("output.") + output + QStringLiteral(".rotation.") + rotation});
        } else {
            process.start(QStringLiteral("wlr-randr"), {QStringLiteral("--output"), output, QStringLiteral("--transform"), transform});
        }
        if (!process.waitForFinished(2500) || process.exitCode() != 0) {
            m_message = QStringLiteral("Could not change display orientation");
            emit changed();
            return;
        }
        m_message = QStringLiteral("Display orientation updated");
        refresh();
    }

    Q_INVOKABLE void setOutputEnabled(const QString &output, bool enabled)
    {
        if (!m_available || output.isEmpty()) return;
        QProcess process;
        if (m_backend == QStringLiteral("kscreen"))
            process.start(QStringLiteral("kscreen-doctor"), {QStringLiteral("output.") + output + (enabled ? QStringLiteral(".enable") : QStringLiteral(".disable"))});
        else
            process.start(QStringLiteral("wlr-randr"), {QStringLiteral("--output"), output, enabled ? QStringLiteral("--on") : QStringLiteral("--off")});
        if (!process.waitForFinished(2500) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
            m_message = QStringLiteral("Could not change output state");
            emit changed();
            return;
        }
        m_message = enabled ? QStringLiteral("Display output enabled") : QStringLiteral("Display output disabled");
        refresh();
    }

    Q_INVOKABLE void setMode(const QString &output, const QString &mode)
    {
        if (!m_available || output.isEmpty() || mode.isEmpty()) return;
        const int at = mode.indexOf(QLatin1Char('@'));
        const int hz = mode.lastIndexOf(QStringLiteral("Hz"));
        if (at <= 0 || hz <= at) return;
        const QString resolution = mode.left(at);
        const QString rate = mode.mid(at + 1, hz - at - 1);
        QProcess process;
        if (m_backend == QStringLiteral("kscreen"))
            process.start(QStringLiteral("kscreen-doctor"), {QStringLiteral("output.") + output + QStringLiteral(".mode.") + resolution + QStringLiteral("@") + rate});
        else
            process.start(QStringLiteral("wlr-randr"), {QStringLiteral("--output"), output,
                          QStringLiteral("--mode"), resolution + QStringLiteral("@") + rate + QStringLiteral("Hz")});
        if (!process.waitForFinished(2500) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
            m_message = QStringLiteral("Could not change the mode for %1: %2").arg(output, QString::fromUtf8(process.readAllStandardError()).trimmed());
            emit changed();
            return;
        }
        m_message = QStringLiteral("Display mode updated");
        refresh();
    }

signals:
    void changed();

private:
    int applyNightLight() { return QProcess::execute(QStringLiteral("gammastep"), {QStringLiteral("-O"), QString::number(m_nightLightTemperature)}); }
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
