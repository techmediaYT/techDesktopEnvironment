#pragma once

#include <QObject>
#include <QSettings>
#include <QTimer>

// Shared, persistent desktop preferences consumed by the native dock,
// top bar and tSettings. The settings app writes these values; the
// running desktop components observe them through their own QSettings
// instances and reload from QSettings periodically, so a change made by tSettings is
// reflected in already-running desktop components.
class DesktopPreferences : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int dockIconSize READ dockIconSize WRITE setDockIconSize NOTIFY changed)
    Q_PROPERTY(QString clockFormat READ clockFormat WRITE setClockFormat NOTIFY changed)
    Q_PROPERTY(bool showBatteryPercentage READ showBatteryPercentage WRITE setShowBatteryPercentage NOTIFY changed)
    Q_PROPERTY(bool dockAutoHide READ dockAutoHide WRITE setDockAutoHide NOTIFY changed)

public:
    explicit DesktopPreferences(QObject *parent = nullptr) : QObject(parent)
    {
        QSettings settings(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        m_dockIconSize = settings.value(QStringLiteral("desktop/dockIconSize"), 56).toInt();
        m_clockFormat = settings.value(QStringLiteral("desktop/clockFormat"), QStringLiteral("12h")).toString();
        m_showBatteryPercentage = settings.value(QStringLiteral("desktop/showBatteryPercentage"), true).toBool();
        m_dockAutoHide = settings.value(QStringLiteral("desktop/dockAutoHide"), false).toBool();
        if (m_clockFormat != QStringLiteral("12h") && m_clockFormat != QStringLiteral("24h"))
            m_clockFormat = QStringLiteral("12h");
        m_dockIconSize = qBound(36, m_dockIconSize, 64);
        m_reloadTimer.setInterval(1000);
        connect(&m_reloadTimer, &QTimer::timeout, this, &DesktopPreferences::reload);
        m_reloadTimer.start();
    }

    int dockIconSize() const { return m_dockIconSize; }
    QString clockFormat() const { return m_clockFormat; }
    bool showBatteryPercentage() const { return m_showBatteryPercentage; }
    bool dockAutoHide() const { return m_dockAutoHide; }

    void setDockAutoHide(bool value)
    {
        if (value == m_dockAutoHide) return;
        m_dockAutoHide = value;
        QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue(QStringLiteral("desktop/dockAutoHide"), value);
        emit changed();
    }

    void setShowBatteryPercentage(bool value)
    {
        if (value == m_showBatteryPercentage) return;
        m_showBatteryPercentage = value;
        QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue(QStringLiteral("desktop/showBatteryPercentage"), value);
        emit changed();
    }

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
    void reload()
    {
        QSettings settings(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        const int size = qBound(36, settings.value(QStringLiteral("desktop/dockIconSize"), 56).toInt(), 64);
        const QString format = settings.value(QStringLiteral("desktop/clockFormat"), QStringLiteral("12h")).toString();
        const bool showBattery = settings.value(QStringLiteral("desktop/showBatteryPercentage"), true).toBool();
        const bool autoHide = settings.value(QStringLiteral("desktop/dockAutoHide"), false).toBool();
        bool any = false;
        if (size != m_dockIconSize) { m_dockIconSize = size; any = true; }
        if ((format == QStringLiteral("12h") || format == QStringLiteral("24h")) && format != m_clockFormat) { m_clockFormat = format; any = true; }
        if (showBattery != m_showBatteryPercentage) { m_showBatteryPercentage = showBattery; any = true; }
        if (autoHide != m_dockAutoHide) { m_dockAutoHide = autoHide; any = true; }
        if (any) emit changed();
    }


    int m_dockIconSize = 56;
    QString m_clockFormat = QStringLiteral("12h");
    bool m_showBatteryPercentage = true;
    bool m_dockAutoHide = false;
    QTimer m_reloadTimer;
};
