#pragma once

#include <QObject>
#include <QStandardPaths>
#include <QProcess>
#include <QVariantList>
#include <QVariantMap>

class ScreenSharingModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList tools READ tools NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)

public:
    explicit ScreenSharingModel(QObject *parent = nullptr) : QObject(parent)
    {
        refresh();
    }

    QVariantList tools() const { return m_tools; }
    QString message() const { return m_message; }

    Q_INVOKABLE void refresh()
    {
        QVariantList found;
        const struct Candidate { const char *binary; const char *name; const char *description; } candidates[] = {
            {"krfb", "KDE Desktop Sharing", "Share this desktop with another device over the network"},
            {"gnome-network-displays", "Wireless Display", "Connect to a Miracast wireless display"},
            {"obs", "OBS Studio", "Capture and stream the desktop using a portal-compatible capture source"}
        };
        for (const auto &candidate : candidates) {
            const QString executable = QStandardPaths::findExecutable(QString::fromLatin1(candidate.binary));
            if (executable.isEmpty()) continue;
            QVariantMap item;
            item.insert(QStringLiteral("binary"), executable);
            item.insert(QStringLiteral("name"), QString::fromLatin1(candidate.name));
            item.insert(QStringLiteral("description"), QString::fromLatin1(candidate.description));
            found.append(item);
        }
        m_tools = found;
        m_message = found.isEmpty()
            ? QStringLiteral("No supported screen-sharing application was found. Install KRFB, GNOME Network Displays or OBS Studio.")
            : QStringLiteral("%1 compatible application(s) found").arg(found.size());
        emit changed();
    }

    Q_INVOKABLE void launch(const QString &binary)
    {
        for (const QVariant &entry : m_tools) {
            const QVariantMap tool = entry.toMap();
            if (tool.value(QStringLiteral("binary")).toString() != binary) continue;
            if (QProcess::startDetached(binary, {})) m_message = QStringLiteral("Started %1").arg(tool.value(QStringLiteral("name")).toString());
            else m_message = QStringLiteral("Could not start %1").arg(tool.value(QStringLiteral("name")).toString());
            emit changed();
            return;
        }
    }

signals:
    void changed();

private:
    QVariantList m_tools;
    QString m_message;
};
