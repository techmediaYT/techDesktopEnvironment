#pragma once

#include <QObject>
#include <QSettings>

// Shared, persistent desktop preferences consumed by the native dock,
// top bar and tSettings. The settings app writes these values; the
// running desktop components observe them through their own QSettings
// instances and reload on the next valueChanged notification only when
// the same process changes a value. Cross-process changes are picked up
// when the desktop components are restarted.
class DesktopPreferences : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int dockIconSize READ dockIconSize WRITE setDockIconSize NOTIFY changed)
    Q_PROPERTY(QString clockFormat READ clockFormat WRITE setClockFormat NOTIFY changed)

public:
    explicit DesktopPreferences(QObject *parent = nullptr) : QObject(parent)
    {
        QSettings settings(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        m_dockIconSize = settings.value(QStringLiteral("desktop/dockIconSize"), 56).toInt();
        m_clockFormat = settings.value(QStringLiteral("desktop/clockFormat"), QStringLiteral("12h")).toString();
        if (m_clockFormat != QStringLiteral("12h") && m_clockFormat != QStringLiteral("24h"))
            m_clockFormat = QStringLiteral("12h");
        m_dockIconSize = qBound(36, m_dockIconSize, 64);
    }

    int dockIconSize() const { return m_dockIconSize; }
    QString clockFormat() const { return m_clockFormat; }

    void setDockIconSize(int value)
    {
        const int next = qBound(36, value, 64);
        if (next == m_dockIconSize) return;
        m_dockIconSize = next;
        QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue(QStringLiteral("desktop/dockIconSize"), next);
        emit changed();
    }

    void setClockFormat(const QString &value)
    {
        if (value != QStringLiteral("12h") && value != QStringLiteral("24h")) return;
        if (value == m_clockFormat) return;
        m_clockFormat = value;
        QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue(QStringLiteral("desktop/clockFormat"), value);
        emit changed();
    }

signals:
    void changed();

private:
    int m_dockIconSize = 56;
    QString m_clockFormat = QStringLiteral("12h");
};
