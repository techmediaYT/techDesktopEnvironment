#pragma once

#include <QObject>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusObjectPath>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDebug>
#include <QProcess>
#include <QVariantList>
#include <QVariantMap>

// Real Wi-Fi/Ethernet state and control via org.freedesktop.NetworkManager
// on the system bus. This is what every major Linux desktop (GNOME,
// KDE, elementary) actually talks to for network state -- there's no
// tDE-specific daemon needed for this, NetworkManager already is one.
//
// Registered as a QML singleton (see main.cpp), same pattern as
// BatteryMonitor.
//
// NM device-type constants (NM_DEVICE_TYPE_* from NetworkManager.h):
//   1 = Ethernet, 2 = Wi-Fi
// NM device-state constants (NM_DEVICE_STATE_*):
//   100 = Activated (i.e. actually connected, not just present)
class NetworkStatusModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool wifiHardwareEnabled READ wifiHardwareEnabled WRITE setWifiHardwareEnabled NOTIFY changed)
    Q_PROPERTY(bool wifiConnected READ wifiConnected NOTIFY changed)
    Q_PROPERTY(QString wifiSsid READ wifiSsid NOTIFY changed)
    Q_PROPERTY(bool ethernetConnected READ ethernetConnected NOTIFY changed)
    Q_PROPERTY(QVariantList wifiNetworks READ wifiNetworks NOTIFY networksChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY networksChanged)
    Q_PROPERTY(QString operationMessage READ operationMessage NOTIFY networksChanged)
    Q_PROPERTY(QVariantList vpnConnections READ vpnConnections NOTIFY networksChanged)
    Q_PROPERTY(bool hotspotActive READ hotspotActive NOTIFY networksChanged)
    Q_PROPERTY(QString ethernetDevice READ ethernetDevice NOTIFY changed)

public:
    explicit NetworkStatusModel(QObject *parent = nullptr) : QObject(parent)
    {
        m_iface = new QDBusInterface(
            QStringLiteral("org.freedesktop.NetworkManager"),
            QStringLiteral("/org/freedesktop/NetworkManager"),
            QStringLiteral("org.freedesktop.NetworkManager"),
            QDBusConnection::systemBus(),
            this);

        m_available = m_iface->isValid();
        if (!m_available) {
            // No system bus / NetworkManager not running (e.g. a
            // container or minimal test image) -- every property below
            // just reports safe "nothing connected" defaults forever,
            // same honest-empty-state approach as the rest of this
            // project rather than pretending to have a connection.
            qWarning() << "NetworkStatusModel: could not reach org.freedesktop.NetworkManager"
                       << "-- network tiles will show as unavailable";
            return;
        }

        // NetworkManager emits PropertiesChanged (via the standard
        // org.freedesktop.DBus.Properties interface) whenever
        // WirelessEnabled, PrimaryConnection, etc change -- subscribe
        // instead of polling.
        QDBusConnection::systemBus().connect(
            QStringLiteral("org.freedesktop.NetworkManager"),
            QStringLiteral("/org/freedesktop/NetworkManager"),
            QStringLiteral("org.freedesktop.DBus.Properties"),
            QStringLiteral("PropertiesChanged"),
            this, SLOT(handlePropertiesChanged(QString, QVariantMap, QStringList)));

        refresh();
        refreshConnections();
    }

    bool available() const { return m_available; }
    bool wifiHardwareEnabled() const { return m_wifiHardwareEnabled; }
    bool wifiConnected() const { return m_wifiConnected; }
    QString wifiSsid() const { return m_wifiSsid; }
    bool ethernetConnected() const { return m_ethernetConnected; }
    QVariantList wifiNetworks() const { return m_wifiNetworks; }
    bool scanning() const { return m_scanning; }
    QString operationMessage() const { return m_operationMessage; }
    QVariantList vpnConnections() const { return m_vpnConnections; }
    bool hotspotActive() const { return m_hotspotActive; }
    QString ethernetDevice() const { return m_ethernetDevice; }

    Q_INVOKABLE void scanWifi()
    {
        if (m_scanning || !m_available || !m_wifiHardwareEnabled) return;
        m_scanning = true;
        m_operationMessage.clear();
        emit networksChanged();
        auto *process = new QProcess(this);
        connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus status) {
            QVariantList found;
            if (status == QProcess::NormalExit && code == 0) {
                const QString output = QString::fromUtf8(process->readAllStandardOutput());
                const QStringList lines = output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
                for (const QString &line : lines) {
                    const QStringList fields = line.split(QLatin1Char(':'));
                    if (fields.size() < 3) continue;
                    const QString ssid = fields.mid(0, fields.size() - 2).join(QLatin1Char(':')).trimmed();
                    if (ssid.isEmpty()) continue;
                    QVariantMap item;
                    item.insert(QStringLiteral("ssid"), ssid);
                    item.insert(QStringLiteral("signal"), fields.at(fields.size() - 2).trimmed().toInt());
                    item.insert(QStringLiteral("security"), fields.last().trimmed());
                    bool duplicate = false;
                    for (const QVariant &existing : found) {
                        if (existing.toMap().value(QStringLiteral("ssid")).toString() == item.value(QStringLiteral("ssid")).toString()) { duplicate = true; break; }
                    }
                    if (!duplicate) found.append(item);
                }
                m_wifiNetworks = found;
                m_operationMessage = found.isEmpty() ? QStringLiteral("No Wi-Fi networks found") : QStringLiteral("%1 networks found").arg(found.size());
            } else {
                m_operationMessage = QStringLiteral("Wi-Fi scan failed. Check nmcli and NetworkManager.");
            }
            m_scanning = false;
            emit networksChanged();
            process->deleteLater();
        });
        connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
            if (error != QProcess::FailedToStart) return;
            m_scanning = false;
            m_operationMessage = QStringLiteral("nmcli is not installed or could not be started.");
            emit networksChanged();
            process->deleteLater();
        });
        process->start(QStringLiteral("nmcli"), {QStringLiteral("--terse"), QStringLiteral("--escape"), QStringLiteral("no"), QStringLiteral("--fields"), QStringLiteral("SSID,SIGNAL,SECURITY"), QStringLiteral("device"), QStringLiteral("wifi"), QStringLiteral("list"), QStringLiteral("--rescan"), QStringLiteral("yes")});
    }

    Q_INVOKABLE void disconnectWifi()
    {
        if (!m_available || !m_wifiConnected) return;
        QProcess status;
        status.start(QStringLiteral("nmcli"), {QStringLiteral("--terse"), QStringLiteral("--escape"), QStringLiteral("no"),
                     QStringLiteral("--fields"), QStringLiteral("DEVICE,TYPE,STATE"), QStringLiteral("device"), QStringLiteral("status")});
        if (!status.waitForFinished(1800) || status.exitCode() != 0) {
            m_operationMessage = QStringLiteral("Could not read NetworkManager device status.");
            emit networksChanged();
            return;
        }
        QString wifiDevice;
        const QString output = QString::fromUtf8(status.readAllStandardOutput());
        for (const QString &line : output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            const QStringList fields = line.split(QLatin1Char(':'));
            if (fields.size() >= 3 && fields.at(1) == QStringLiteral("wifi") && fields.at(2) == QStringLiteral("connected")) {
                wifiDevice = fields.first();
                break;
            }
        }
        if (wifiDevice.isEmpty()) {
            m_operationMessage = QStringLiteral("No connected Wi-Fi device was found.");
        } else if (QProcess::execute(QStringLiteral("nmcli"), {QStringLiteral("device"), QStringLiteral("disconnect"), wifiDevice}) == 0) {
            m_operationMessage = QStringLiteral("Wi-Fi disconnected");
            refresh();
        } else {
            m_operationMessage = QStringLiteral("Could not disconnect Wi-Fi.");
        }
        emit networksChanged();
    }

    Q_INVOKABLE void refreshConnections()
    {
        if (!m_available) return;
        QProcess process;
        process.start(QStringLiteral("nmcli"), {QStringLiteral("--terse"), QStringLiteral("--escape"), QStringLiteral("no"),
            QStringLiteral("--fields"), QStringLiteral("NAME,TYPE,DEVICE"), QStringLiteral("connection"), QStringLiteral("show")});
        if (!process.waitForFinished(2500) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) return;
        QVariantList vpns;
        bool hotspot = false;
        for (const QString &line : QString::fromUtf8(process.readAllStandardOutput()).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            const QStringList fields = line.split(QLatin1Char(':'));
            if (fields.size() < 2) continue;
            const QString type = fields.at(fields.size() - 2);
            if (fields.first() == QStringLiteral("Hotspot") && type.contains(QStringLiteral("wireless"), Qt::CaseInsensitive) && fields.last() != QStringLiteral("--")) hotspot = true;
            if (!type.contains(QStringLiteral("vpn"), Qt::CaseInsensitive)) continue;
            QVariantMap item;
            item.insert(QStringLiteral("name"), fields.mid(0, fields.size() - 2).join(QLatin1Char(':')));
            item.insert(QStringLiteral("active"), fields.last() != QStringLiteral("--") && !fields.last().isEmpty());
            vpns.append(item);
        }
        if (vpns != m_vpnConnections || hotspot != m_hotspotActive) { m_vpnConnections = vpns; m_hotspotActive = hotspot; emit networksChanged(); }
    }

    Q_INVOKABLE void activateVpn(const QString &name)
    {
        if (!m_available || name.trimmed().isEmpty()) return;
        const int result = QProcess::execute(QStringLiteral("nmcli"), {QStringLiteral("connection"), QStringLiteral("up"), QStringLiteral("id"), name});
        m_operationMessage = result == 0 ? QStringLiteral("VPN connected: %1").arg(name) : QStringLiteral("Could not connect VPN: %1").arg(name);
        refreshConnections();
        emit networksChanged();
    }

    Q_INVOKABLE void deactivateVpn(const QString &name)
    {
        if (!m_available || name.trimmed().isEmpty()) return;
        const int result = QProcess::execute(QStringLiteral("nmcli"), {QStringLiteral("connection"), QStringLiteral("down"), QStringLiteral("id"), name});
        m_operationMessage = result == 0 ? QStringLiteral("VPN disconnected: %1").arg(name) : QStringLiteral("Could not disconnect VPN: %1").arg(name);
        refreshConnections();
        emit networksChanged();
    }

    Q_INVOKABLE void startHotspot(const QString &ssid, const QString &password)
    {
        if (!m_available || m_wifiDevice.isEmpty() || ssid.trimmed().isEmpty() || password.size() < 8) {
            m_operationMessage = QStringLiteral("Enter a network name and a password of at least 8 characters.");
            emit networksChanged();
            return;
        }
        const int result = QProcess::execute(QStringLiteral("nmcli"), {QStringLiteral("device"), QStringLiteral("wifi"), QStringLiteral("hotspot"),
            QStringLiteral("ifname"), m_wifiDevice, QStringLiteral("ssid"), ssid, QStringLiteral("password"), password});
        m_hotspotActive = result == 0;
        m_operationMessage = result == 0 ? QStringLiteral("Wi-Fi hotspot started") : QStringLiteral("Could not start hotspot. Check Wi-Fi hardware and NetworkManager.");
        emit networksChanged();
    }

    Q_INVOKABLE void stopHotspot()
    {
        if (!m_available) return;
        const int result = QProcess::execute(QStringLiteral("nmcli"), {QStringLiteral("connection"), QStringLiteral("down"), QStringLiteral("Hotspot")});
        if (result == 0) m_hotspotActive = false;
        m_operationMessage = result == 0 ? QStringLiteral("Hotspot stopped") : QStringLiteral("Could not stop hotspot");
        emit networksChanged();
    }

    Q_INVOKABLE void toggleEthernet()
    {
        if (!m_available || m_ethernetDevice.isEmpty()) return;
        const QString command = m_ethernetConnected ? QStringLiteral("disconnect") : QStringLiteral("connect");
        const int result = QProcess::execute(QStringLiteral("nmcli"), {QStringLiteral("device"), command, m_ethernetDevice});
        m_operationMessage = result == 0 ? QStringLiteral("Ethernet device state updated") : QStringLiteral("Could not change Ethernet state");
        refresh();
        emit networksChanged();
    }

    Q_INVOKABLE void connectWifi(const QString &ssid, const QString &password)
    {
        if (ssid.trimmed().isEmpty() || m_connecting) return;
        m_connecting = true;
        m_operationMessage = QStringLiteral("Connecting to %1…").arg(ssid);
        emit networksChanged();
        auto *process = new QProcess(this);
        QStringList args{QStringLiteral("device"), QStringLiteral("wifi"), QStringLiteral("connect"), ssid};
        if (!password.isEmpty()) args << QStringLiteral("password") << password;
        connect(process, &QProcess::finished, this, [this, process, ssid](int code, QProcess::ExitStatus status) {
            const QString output = QString::fromUtf8(process->readAllStandardError()) + QString::fromUtf8(process->readAllStandardOutput());
            m_connecting = false;
            m_operationMessage = (status == QProcess::NormalExit && code == 0)
                ? QStringLiteral("Connected to %1").arg(ssid)
                : (output.trimmed().isEmpty() ? QStringLiteral("Could not connect to %1").arg(ssid) : output.trimmed());
            refresh();
            emit networksChanged();
            process->deleteLater();
        });
        connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
            if (error != QProcess::FailedToStart) return;
            m_connecting = false;
            m_operationMessage = QStringLiteral("nmcli is not installed or could not be started.");
            emit networksChanged();
            process->deleteLater();
        });
        process->start(QStringLiteral("nmcli"), args);
    }

    // Setter path for the Q_PROPERTY WRITE above (bindable from QML as
    // NetworkStatus.wifiHardwareEnabled = false). Also exposed as its
    // own Q_INVOKABLE below for the tile's whole-area click handler,
    // which reads more clearly as "toggle" than a property assignment.
    void setWifiHardwareEnabled(bool enabled)
    {
        if (!m_available || enabled == m_wifiHardwareEnabled) {
            return;
        }
        m_iface->setProperty("WirelessEnabled", enabled);
        // Don't flip m_wifiHardwareEnabled locally here -- wait for the
        // PropertiesChanged signal NetworkManager sends back, so the UI
        // reflects what actually happened rather than what we asked
        // for (the request can silently fail, e.g. rfkill-blocked
        // hardware).
    }

public slots:
    // Whole-tile click target for the Wi-Fi QuickSettingTile.
    Q_INVOKABLE void toggleWifi()
    {
        setWifiHardwareEnabled(!m_wifiHardwareEnabled);
    }

signals:
    void changed();
    void networksChanged();

private slots:
    void handlePropertiesChanged(const QString &interface, const QVariantMap &changed, const QStringList &invalidated)
    {
        Q_UNUSED(interface)
        Q_UNUSED(changed)
        Q_UNUSED(invalidated)
        refresh();
    }

private:
    void refresh()
    {
        if (!m_available) {
            return;
        }

        bool changedAny = false;

        const bool newWifiHw = m_iface->property("WirelessEnabled").toBool();
        if (newWifiHw != m_wifiHardwareEnabled) {
            m_wifiHardwareEnabled = newWifiHw;
            changedAny = true;
        }

        // Walk GetDevices() rather than trust just PrimaryConnection --
        // PrimaryConnection only names ONE active connection (whichever
        // NM currently treats as the default route), but both Wi-Fi and
        // Ethernet can be active at once, and the status pill needs to
        // know about both independently to decide which icon to show.
        bool newWifiConnected = false;
        bool newEthConnected = false;
        QString newSsid;
        QString newEthernetDevice;
        QString newWifiDevice;

        QDBusReply<QList<QDBusObjectPath>> devicesReply = m_iface->call(QStringLiteral("GetDevices"));
        if (devicesReply.isValid()) {
            for (const QDBusObjectPath &devicePath : devicesReply.value()) {
                QDBusInterface deviceProps(
                    QStringLiteral("org.freedesktop.NetworkManager"),
                    devicePath.path(),
                    QStringLiteral("org.freedesktop.NetworkManager.Device"),
                    QDBusConnection::systemBus());
                if (!deviceProps.isValid()) {
                    continue;
                }

                const uint deviceType = deviceProps.property("DeviceType").toUInt();
                const uint deviceState = deviceProps.property("State").toUInt();
                const bool isActivated = (deviceState == 100); // NM_DEVICE_STATE_ACTIVATED

                if (deviceType == 2) {
                    if (newWifiDevice.isEmpty()) newWifiDevice = devicePath.path().section(QLatin1Char(47), -1);
                    if (isActivated) { // Wi-Fi
                    newWifiConnected = true;
                    QDBusInterface wifiIface(
                        QStringLiteral("org.freedesktop.NetworkManager"),
                        devicePath.path(),
                        QStringLiteral("org.freedesktop.NetworkManager.Device.Wireless"),
                        QDBusConnection::systemBus());
                    if (wifiIface.isValid()) {
                        const QDBusObjectPath apPath =
                            wifiIface.property("ActiveAccessPoint").value<QDBusObjectPath>();
                        if (!apPath.path().isEmpty() && apPath.path() != QStringLiteral("/")) {
                            QDBusInterface apIface(
                                QStringLiteral("org.freedesktop.NetworkManager"),
                                apPath.path(),
                                QStringLiteral("org.freedesktop.NetworkManager.AccessPoint"),
                                QDBusConnection::systemBus());
                            if (apIface.isValid()) {
                                const QByteArray ssidBytes = apIface.property("Ssid").toByteArray();
                                newSsid = QString::fromUtf8(ssidBytes);
                            }
                        }
                    }
                    }
                } else if (deviceType == 1) { // Ethernet
                    if (isActivated) newEthConnected = true;
                    if (newEthernetDevice.isEmpty()) newEthernetDevice = devicePath.path().section(QLatin1Char(47), -1);
                }
            }
        }

        if (newWifiConnected != m_wifiConnected) { m_wifiConnected = newWifiConnected; changedAny = true; }
        if (newEthConnected != m_ethernetConnected) { m_ethernetConnected = newEthConnected; changedAny = true; }
        if (newSsid != m_wifiSsid) { m_wifiSsid = newSsid; changedAny = true; }
        if (newEthernetDevice != m_ethernetDevice) { m_ethernetDevice = newEthernetDevice; changedAny = true; }
        if (newWifiDevice != m_wifiDevice) { m_wifiDevice = newWifiDevice; changedAny = true; }

        if (changedAny) {
            emit changed();
        }
    }

    QDBusInterface *m_iface = nullptr;
    bool m_available = false;
    bool m_wifiHardwareEnabled = false;
    bool m_wifiConnected = false;
    bool m_ethernetConnected = false;
    QString m_wifiSsid;
    QVariantList m_wifiNetworks;
    QString m_operationMessage;
    bool m_scanning = false;
    bool m_connecting = false;
    QVariantList m_vpnConnections;
    bool m_hotspotActive = false;
    QString m_ethernetDevice;
    QString m_wifiDevice;
};
