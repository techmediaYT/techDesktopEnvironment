#pragma once

#include <QObject>
#include <QSettings>
#include <QTimer>
#include <QString>
#include <QStringList>

// Persistent, cross-process desktop customization. Each shell process polls
// the same QSettings namespace so changes made in tSettings are applied live.
class DesktopPreferences : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int windowTransparency READ windowTransparency WRITE setWindowTransparency NOTIFY changed)
    Q_PROPERTY(int dockIconSize READ dockIconSize WRITE setDockIconSize NOTIFY changed)
    Q_PROPERTY(int dockTransparency READ dockTransparency WRITE setDockTransparency NOTIFY changed)
    Q_PROPERTY(int dockSpacing READ dockSpacing WRITE setDockSpacing NOTIFY changed)
    Q_PROPERTY(bool dockAutoHide READ dockAutoHide WRITE setDockAutoHide NOTIFY changed)
    Q_PROPERTY(QString clockFormat READ clockFormat WRITE setClockFormat NOTIFY changed)
    Q_PROPERTY(bool showBatteryPercentage READ showBatteryPercentage WRITE setShowBatteryPercentage NOTIFY changed)
    Q_PROPERTY(int topbarHeight READ topbarHeight WRITE setTopbarHeight NOTIFY changed)
    Q_PROPERTY(int topbarTransparency READ topbarTransparency WRITE setTopbarTransparency NOTIFY changed)
    Q_PROPERTY(bool showClock READ showClock WRITE setShowClock NOTIFY changed)
    Q_PROPERTY(bool showNotifications READ showNotifications WRITE setShowNotifications NOTIFY changed)
    Q_PROPERTY(bool showStatusIndicators READ showStatusIndicators WRITE setShowStatusIndicators NOTIFY changed)
    Q_PROPERTY(bool showNetworkIndicator READ showNetworkIndicator WRITE setShowNetworkIndicator NOTIFY changed)
    Q_PROPERTY(bool showBluetoothIndicator READ showBluetoothIndicator WRITE setShowBluetoothIndicator NOTIFY changed)
    Q_PROPERTY(bool showBatteryIndicator READ showBatteryIndicator WRITE setShowBatteryIndicator NOTIFY changed)
    Q_PROPERTY(bool showVolumeIndicator READ showVolumeIndicator WRITE setShowVolumeIndicator NOTIFY changed)
    Q_PROPERTY(bool showOverviewButton READ showOverviewButton WRITE setShowOverviewButton NOTIFY changed)
    Q_PROPERTY(bool showPowerButton READ showPowerButton WRITE setShowPowerButton NOTIFY changed)
    Q_PROPERTY(bool quickWifi READ quickWifi WRITE setQuickWifi NOTIFY changed)
    Q_PROPERTY(bool quickBluetooth READ quickBluetooth WRITE setQuickBluetooth NOTIFY changed)
    Q_PROPERTY(bool quickEthernet READ quickEthernet WRITE setQuickEthernet NOTIFY changed)
    Q_PROPERTY(bool quickMedia READ quickMedia WRITE setQuickMedia NOTIFY changed)
    Q_PROPERTY(int quickSettingsTransparency READ quickSettingsTransparency WRITE setQuickSettingsTransparency NOTIFY changed)

public:
    explicit DesktopPreferences(QObject *parent = nullptr) : QObject(parent)
    {
        reloadValues();
        m_reloadTimer.setInterval(500);
        connect(&m_reloadTimer, &QTimer::timeout, this, &DesktopPreferences::reload);
        m_reloadTimer.start();
    }

    int windowTransparency() const { return m_windowTransparency; }
    int dockIconSize() const { return m_dockIconSize; }
    int dockTransparency() const { return m_dockTransparency; }
    int dockSpacing() const { return m_dockSpacing; }
    bool dockAutoHide() const { return m_dockAutoHide; }
    QString clockFormat() const { return m_clockFormat; }
    bool showBatteryPercentage() const { return m_showBatteryPercentage; }
    int topbarHeight() const { return m_topbarHeight; }
    int topbarTransparency() const { return m_topbarTransparency; }
    bool showClock() const { return m_showClock; }
    bool showNotifications() const { return m_showNotifications; }
    bool showStatusIndicators() const { return m_showStatusIndicators; }
    bool showNetworkIndicator() const { return m_showNetworkIndicator; }
    bool showBluetoothIndicator() const { return m_showBluetoothIndicator; }
    bool showBatteryIndicator() const { return m_showBatteryIndicator; }
    bool showVolumeIndicator() const { return m_showVolumeIndicator; }
    bool showOverviewButton() const { return m_showOverviewButton; }
    bool showPowerButton() const { return m_showPowerButton; }
    bool quickWifi() const { return m_quickWifi; }
    bool quickBluetooth() const { return m_quickBluetooth; }
    bool quickEthernet() const { return m_quickEthernet; }
    bool quickMedia() const { return m_quickMedia; }
    int quickSettingsTransparency() const { return m_quickSettingsTransparency; }

    void setWindowTransparency(int v) { setInt("appearance/windowTransparency", m_windowTransparency, v, 10, 100); }
    void setDockIconSize(int v) { setInt("desktop/dockIconSize", m_dockIconSize, v, 36, 80); }
    void setDockTransparency(int v) { setInt("desktop/dockTransparency", m_dockTransparency, v, 10, 100); }
    void setDockSpacing(int v) { setInt("desktop/dockSpacing", m_dockSpacing, v, 4, 32); }
    void setTopbarHeight(int v) { setInt("desktop/topbarHeight", m_topbarHeight, v, 36, 96); }
    void setTopbarTransparency(int v) { setInt("desktop/topbarTransparency", m_topbarTransparency, v, 10, 100); }
    void setDockAutoHide(bool v) { setBool("desktop/dockAutoHide", m_dockAutoHide, v); }
    void setShowBatteryPercentage(bool v) { setBool("desktop/showBatteryPercentage", m_showBatteryPercentage, v); }
    void setShowClock(bool v) { setBool("desktop/showClock", m_showClock, v); }
    void setShowNotifications(bool v) { setBool("desktop/showNotifications", m_showNotifications, v); }
    void setShowStatusIndicators(bool v) { setBool("desktop/showStatusIndicators", m_showStatusIndicators, v); }
    void setShowNetworkIndicator(bool v) { setBool("desktop/showNetworkIndicator", m_showNetworkIndicator, v); }
    void setShowBluetoothIndicator(bool v) { setBool("desktop/showBluetoothIndicator", m_showBluetoothIndicator, v); }
    void setShowBatteryIndicator(bool v) { setBool("desktop/showBatteryIndicator", m_showBatteryIndicator, v); }
    void setShowVolumeIndicator(bool v) { setBool("desktop/showVolumeIndicator", m_showVolumeIndicator, v); }
    void setShowOverviewButton(bool v) { setBool("desktop/showOverviewButton", m_showOverviewButton, v); }
    void setShowPowerButton(bool v) { setBool("desktop/showPowerButton", m_showPowerButton, v); }
    void setQuickWifi(bool v) { setBool("desktop/quickWifi", m_quickWifi, v); }
    void setQuickBluetooth(bool v) { setBool("desktop/quickBluetooth", m_quickBluetooth, v); }
    void setQuickEthernet(bool v) { setBool("desktop/quickEthernet", m_quickEthernet, v); }
    void setQuickMedia(bool v) { setBool("desktop/quickMedia", m_quickMedia, v); }
    void setQuickSettingsTransparency(int v) { setInt("desktop/quickSettingsTransparency", m_quickSettingsTransparency, v, 10, 100); }

    void setClockFormat(const QString &v)
    {
        if (v != QStringLiteral("12h") && v != QStringLiteral("24h")) return;
        if (v == m_clockFormat) return;
        m_clockFormat = v;
        save("desktop/clockFormat", v);
        emit changed();
    }

signals:
    void changed();

private:
    static QSettings settings() { return QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")); }
    static void save(const QString &key, const QVariant &value) { QSettings s = settings(); s.setValue(key, value); }

    void setInt(const QString &key, int &current, int value, int minimum, int maximum)
    {
        const int next = qBound(minimum, value, maximum);
        if (next == current) return;
        current = next;
        save(key, next);
        emit changed();
    }
    void setBool(const QString &key, bool &current, bool value)
    {
        if (value == current) return;
        current = value;
        save(key, value);
        emit changed();
    }

    void reloadValues()
    {
        QSettings s = settings();
        m_windowTransparency = qBound(10, s.value("appearance/windowTransparency", 70).toInt(), 100);
        m_dockIconSize = qBound(36, s.value("desktop/dockIconSize", 56).toInt(), 80);
        m_dockTransparency = qBound(10, s.value("desktop/dockTransparency", 78).toInt(), 100);
        m_dockSpacing = qBound(4, s.value("desktop/dockSpacing", 16).toInt(), 32);
        m_dockAutoHide = s.value("desktop/dockAutoHide", false).toBool();
        m_clockFormat = s.value("desktop/clockFormat", "12h").toString();
        if (m_clockFormat != "12h" && m_clockFormat != "24h") m_clockFormat = "12h";
        m_showBatteryPercentage = s.value("desktop/showBatteryPercentage", true).toBool();
        m_topbarHeight = qBound(36, s.value("desktop/topbarHeight", 56).toInt(), 96);
        m_topbarTransparency = qBound(10, s.value("desktop/topbarTransparency", 78).toInt(), 100);
        m_showClock = s.value("desktop/showClock", true).toBool();
        m_showNotifications = s.value("desktop/showNotifications", true).toBool();
        m_showStatusIndicators = s.value("desktop/showStatusIndicators", true).toBool();
        m_showNetworkIndicator = s.value("desktop/showNetworkIndicator", true).toBool();
        m_showBluetoothIndicator = s.value("desktop/showBluetoothIndicator", true).toBool();
        m_showBatteryIndicator = s.value("desktop/showBatteryIndicator", true).toBool();
        m_showVolumeIndicator = s.value("desktop/showVolumeIndicator", true).toBool();
        m_showOverviewButton = s.value("desktop/showOverviewButton", true).toBool();
        m_showPowerButton = s.value("desktop/showPowerButton", true).toBool();
        m_quickWifi = s.value("desktop/quickWifi", true).toBool();
        m_quickBluetooth = s.value("desktop/quickBluetooth", true).toBool();
        m_quickEthernet = s.value("desktop/quickEthernet", true).toBool();
        m_quickMedia = s.value("desktop/quickMedia", true).toBool();
        m_quickSettingsTransparency = qBound(10, s.value("desktop/quickSettingsTransparency", 85).toInt(), 100);
    }

    void reload()
    {
        const auto before = snapshot();
        reloadValues();
        if (before != snapshot()) emit changed();
    }
    QString snapshot() const
    {
        return QStringList{
            QString::number(m_windowTransparency), QString::number(m_dockIconSize), QString::number(m_dockTransparency),
            QString::number(m_dockSpacing), QString::number(m_dockAutoHide),
            m_clockFormat, QString::number(m_showBatteryPercentage),
            QString::number(m_topbarHeight), QString::number(m_topbarTransparency),
            QString::number(m_showClock), QString::number(m_showNotifications),
            QString::number(m_showStatusIndicators), QString::number(m_showNetworkIndicator),
            QString::number(m_showBluetoothIndicator), QString::number(m_showBatteryIndicator),
            QString::number(m_showVolumeIndicator), QString::number(m_showOverviewButton),
            QString::number(m_showPowerButton),
            QString::number(m_quickWifi), QString::number(m_quickBluetooth),
            QString::number(m_quickEthernet), QString::number(m_quickMedia),
            QString::number(m_quickSettingsTransparency)
        }.join(QLatin1Char('|'));
    }

    int m_windowTransparency = 70;
    int m_dockIconSize = 56;
    int m_dockTransparency = 78;
    int m_dockSpacing = 16;
    bool m_dockAutoHide = false;
    QString m_clockFormat = QStringLiteral("12h");
    bool m_showBatteryPercentage = true;
    int m_topbarHeight = 56;
    int m_topbarTransparency = 78;
    bool m_showClock = true;
    bool m_showNotifications = true;
    bool m_showStatusIndicators = true;
    bool m_showNetworkIndicator = true;
    bool m_showBluetoothIndicator = true;
    bool m_showBatteryIndicator = true;
    bool m_showVolumeIndicator = true;
    bool m_showOverviewButton = true;
    bool m_showPowerButton = true;
    bool m_quickWifi = true;
    bool m_quickBluetooth = true;
    bool m_quickEthernet = true;
    bool m_quickMedia = true;
    int m_quickSettingsTransparency = 85;
    QTimer m_reloadTimer;
};
