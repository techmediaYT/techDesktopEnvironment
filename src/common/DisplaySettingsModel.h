#pragma once

#include <QObject>
#include <QProcess>
#include <QRegularExpression>
#include <QVariantList>
#include <QVariantMap>
#include <QStringList>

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
    Q_PROPERTY(bool brightnessAvailable READ brightnessAvailable NOTIFY changed)
    Q_PROPERTY(int brightnessPercent READ brightnessPercent NOTIFY changed)

public:
    explicit DisplaySettingsModel(QObject *parent = nullptr) : QObject(parent)
    {
        refresh();
        QProcess which;
        which.start(QStringLiteral("which"), {QStringLiteral("brightnessctl")});
        which.waitForFinished(1000);
        m_brightnessAvailable = which.exitCode() == 0;
        if (m_brightnessAvailable) refreshBrightness();
    }

    bool available() const { return m_available; }
    QVariantList outputs() const { return m_outputs; }
    QString message() const { return m_message; }
    bool brightnessAvailable() const { return m_brightnessAvailable; }
    int brightnessPercent() const { return m_brightnessPercent; }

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
            m_available = false;
            m_outputs.clear();
            m_message = QStringLiteral("wlr-randr is unavailable or the compositor does not expose the wlroots output-management protocol.");
            emit changed();
            return;
        }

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
        process.start(QStringLiteral("wlr-randr"), {QStringLiteral("--output"), output, QStringLiteral("--transform"), transform});
        if (!process.waitForFinished(2500) || process.exitCode() != 0) {
            m_message = QStringLiteral("Could not change display orientation");
            emit changed();
            return;
        }
        m_message = QStringLiteral("Display orientation updated");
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
    bool m_available = false;
    bool m_brightnessAvailable = false;
    int m_brightnessPercent = 100;
    QVariantList m_outputs;
    QString m_message;
};
