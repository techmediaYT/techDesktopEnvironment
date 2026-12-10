#pragma once

#include <QObject>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QTimer>
#include "AsyncDBus.h"
#include <QDBusReply>
#include <QDBusObjectPath>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QVariantMap>
#include <QDebug>
#include <QProcess>
#include <QVariantList>
#include <QVariantMap>

// Real Bluetooth adapter power state and connection state via BlueZ's
// D-Bus API (org.bluez, system bus) -- same service every other Linux
// desktop's Bluetooth quick-toggle talks to.
//
// BlueZ models this as: one or more org.bluez.Adapter1 objects (radios,
// e.g. "/org/bluez/hci0") and zero or more org.bluez.Device1 objects
// (paired/known devices, each with its own Connected property). This
// only needs the first adapter it finds -- multi-adapter systems are
// rare enough that picking one deterministically (lowest path) is fine
// for a quick-settings toggle; a full Bluetooth settings app would list
// all of them.
class BluetoothStatusModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool powered READ powered WRITE setPowered NOTIFY changed)
    Q_PROPERTY(bool deviceConnected READ deviceConnected NOTIFY changed)
    Q_PROPERTY(QString connectedDeviceName READ connectedDeviceName NOTIFY changed)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY devicesChanged)
    Q_PROPERTY(QString operationMessage READ operationMessage NOTIFY devicesChanged)

public:
    explicit BluetoothStatusModel(QObject *parent = nullptr) : QObject(parent)
    {
        m_available = tde::serviceRegistered(QDBusConnection::systemBus(), QStringLiteral("org.bluez"));
        // The system-wide PropertiesChanged subscription below fires for
        // every object on the bus; coalesce bursts into one refresh.
        m_refreshDebounce.setSingleShot(true);
        m_refreshDebounce.setInterval(150);
        connect(&m_refreshDebounce, &QTimer::timeout, this, [this] { refresh(); });
        if (!m_available) {
            // bluetoothd not running / no Bluetooth hardware / BlueZ
            // not installed -- honest "unavailable" state, same
            // reasoning as NetworkStatusModel.
            qWarning() << "BluetoothStatusModel: could not reach org.bluez"
                       << "-- Bluetooth tile will show as unavailable";
            return;
        }

        QDBusConnection::systemBus().connect(
            QStringLiteral("org.bluez"),
            QStringLiteral("/"),
            QStringLiteral("org.freedesktop.DBus.ObjectManager"),
            QStringLiteral("InterfacesAdded"),
            this, SLOT(handleObjectsChanged()));
        QDBusConnection::systemBus().connect(
            QStringLiteral("org.bluez"),
            QStringLiteral("/"),
            QStringLiteral("org.freedesktop.DBus.ObjectManager"),
            QStringLiteral("InterfacesRemoved"),
            this, SLOT(handleObjectsChanged()));

        // Property changes (Powered, Connected) come per-object over
        // org.freedesktop.DBus.Properties.PropertiesChanged, but that
        // signal doesn't carry the object path in its arguments (it's
        // implicit in the message's own path header) -- so this listens
        // system-wide, keyed to the interface names we care about,
        // rather than one subscription per adapter/device object.
        QDBusConnection::systemBus().connect(
            QString(), QString(),
            QStringLiteral("org.freedesktop.DBus.Properties"),
            QStringLiteral("PropertiesChanged"),
            this, SLOT(handlePropertiesChanged(QString, QVariantMap, QStringList)));

        refresh();
    }

    bool available() const { return m_available; }
    bool powered() const { return m_powered; }
    bool deviceConnected() const { return m_deviceConnected; }
    QString connectedDeviceName() const { return m_connectedDeviceName; }
    QVariantList devices() const { return m_devices; }
    bool scanning() const { return m_scanning; }
    QString operationMessage() const { return m_operationMessage; }

    Q_INVOKABLE void discoverDevices()
    {
        if (m_scanning || !m_available || !m_powered) return;
        m_scanning = true;
        m_operationMessage = QStringLiteral("Scanning for nearby Bluetooth devices…");
        emit devicesChanged();
        auto *scan = new QProcess(this);
        connect(scan, &QProcess::finished, this, [this, scan](int, QProcess::ExitStatus) {
            scan->deleteLater();
            auto *list = new QProcess(this);
            connect(list, &QProcess::finished, this, [this, list](int code, QProcess::ExitStatus status) {
                QVariantList found;
                const QString output = QString::fromUtf8(list->readAllStandardOutput());
                if (status == QProcess::NormalExit && code == 0) {
                    const QStringList lines = output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
                    for (const QString &line : lines) {
                        if (!line.startsWith(QStringLiteral("Device "))) continue;
                        const QStringList fields = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
                        if (fields.size() < 3) continue;
                        QVariantMap item;
                        item.insert(QStringLiteral("address"), fields.at(1));
                        item.insert(QStringLiteral("name"), fields.mid(2).join(QLatin1Char(' ')));
                        found.append(item);
                    }
                    m_devices = found;
                    m_operationMessage = found.isEmpty() ? QStringLiteral("No nearby devices found") : QStringLiteral("%1 devices found").arg(found.size());
                } else {
                    m_operationMessage = QStringLiteral("Device listing failed");
                }
                m_scanning = false;
                emit devicesChanged();
                list->deleteLater();
            });
            connect(list, &QProcess::errorOccurred, this, [this, list](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart) return;
                m_scanning = false;
                m_operationMessage = QStringLiteral("bluetoothctl is not installed or could not be started.");
                emit devicesChanged();
                list->deleteLater();
            });
            list->start(QStringLiteral("bluetoothctl"), {QStringLiteral("devices")});
        });
        connect(scan, &QProcess::errorOccurred, this, [this, scan](QProcess::ProcessError error) {
            if (error != QProcess::FailedToStart) return;
            m_scanning = false;
            m_operationMessage = QStringLiteral("bluetoothctl is not installed or could not be started.");
            emit devicesChanged();
            scan->deleteLater();
        });
        scan->start(QStringLiteral("bluetoothctl"), {QStringLiteral("--timeout"), QStringLiteral("8"), QStringLiteral("scan"), QStringLiteral("on")});
    }

    Q_INVOKABLE void pairDevice(const QString &address)
    {
        runDeviceCommand(address, QStringLiteral("pair"));
    }
    Q_INVOKABLE void connectDevice(const QString &address)
    {
        runDeviceCommand(address, QStringLiteral("connect"));
    }
    Q_INVOKABLE void disconnectDevice(const QString &address)
    {
        runDeviceCommand(address, QStringLiteral("disconnect"));
    }

    void setPowered(bool on)
    {
        if (!m_available || m_adapterPath.isEmpty() || on == m_powered) {
            return;
        }
        tde::setProperty(this, QDBusConnection::systemBus(), QStringLiteral("org.bluez"), m_adapterPath,
                         QStringLiteral("org.bluez.Adapter1"), QStringLiteral("Powered"), on);
        // Same reasoning as NetworkStatusModel::setWifiHardwareEnabled:
        // wait for the real PropertiesChanged signal rather than
        // optimistically flipping local state.
    }

public slots:
    Q_INVOKABLE void togglePowered()
    {
        setPowered(!m_powered);
    }

signals:
    void changed();
    void devicesChanged();

private slots:
    void handleObjectsChanged() { m_refreshDebounce.start(); }

    void handlePropertiesChanged(const QString &interface, const QVariantMap &changed, const QStringList &invalidated)
    {
        Q_UNUSED(changed)
        Q_UNUSED(invalidated)
        if (interface == QLatin1String("org.bluez.Adapter1") || interface == QLatin1String("org.bluez.Device1")) {
            m_refreshDebounce.start();
        }
    }

private:
    void runDeviceCommand(const QString &address, const QString &command)
    {
        if (!m_available || address.trimmed().isEmpty()) return;
        m_operationMessage = QStringLiteral("%1 %2…").arg(command, address);
        emit devicesChanged();
        auto *process = new QProcess(this);
        connect(process, &QProcess::finished, this, [this, process, command, address](int code, QProcess::ExitStatus status) {
            const QString output = QString::fromUtf8(process->readAllStandardOutput()) + QString::fromUtf8(process->readAllStandardError());
            const bool failed = status != QProcess::NormalExit || code != 0 || output.contains(QStringLiteral("Failed"), Qt::CaseInsensitive);
            m_operationMessage = !failed
                ? QStringLiteral("%1 completed for %2").arg(command, address)
                : (output.trimmed().isEmpty() ? QStringLiteral("%1 failed for %2").arg(command, address) : output.trimmed());
            refresh();
            emit devicesChanged();
            process->deleteLater();
        });
        connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
            if (error != QProcess::FailedToStart) return;
            m_operationMessage = QStringLiteral("bluetoothctl is not installed or could not be started.");
            emit devicesChanged();
            process->deleteLater();
        });
        process->start(QStringLiteral("bluetoothctl"), {command, address});
    }

    void refresh()
    {
        if (!m_available) {
            return;
        }

        QDBusMessage call = QDBusMessage::createMethodCall(
            QStringLiteral("org.bluez"), QStringLiteral("/"),
            QStringLiteral("org.freedesktop.DBus.ObjectManager"), QStringLiteral("GetManagedObjects"));
        const int gen = ++m_refreshGen;
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call, 4000), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, gen, watcher] {
            QDBusMessage msg = QDBusPendingReply<>(*watcher).reply();
            watcher->deleteLater();
            if (gen == m_refreshGen) applyManagedObjects(msg);
        });
    }

    // GetManagedObjects returns Dict<ObjectPath, Dict<String, Dict<String,
    // Variant>>>, which doesn't fit QVariantMap -- walk the raw
    // QDBusArgument from the reply message instead.
    void applyManagedObjects(const QDBusMessage &msg)
    {
        if (msg.type() != QDBusMessage::ReplyMessage || msg.arguments().isEmpty()) {
            return;
        }
        bool changedAny = false;

        QString newAdapterPath;
        bool newPowered = false;
        bool newDeviceConnected = false;
        QString newConnectedName;

        const QDBusArgument arg = msg.arguments().first().value<QDBusArgument>();
        arg.beginMap();
        while (!arg.atEnd()) {
            arg.beginMapEntry();
            QDBusObjectPath objectPath;
            arg >> objectPath;

            QMap<QString, QVariantMap> interfaces;
            arg >> interfaces;
            arg.endMapEntry();

            if (interfaces.contains(QStringLiteral("org.bluez.Adapter1"))) {
                if (newAdapterPath.isEmpty() || objectPath.path() < newAdapterPath) {
                    newAdapterPath = objectPath.path();
                    newPowered = interfaces[QStringLiteral("org.bluez.Adapter1")]
                                     .value(QStringLiteral("Powered")).toBool();
                }
            }
            if (interfaces.contains(QStringLiteral("org.bluez.Device1"))) {
                const QVariantMap deviceProps = interfaces[QStringLiteral("org.bluez.Device1")];
                if (deviceProps.value(QStringLiteral("Connected")).toBool()) {
                    newDeviceConnected = true;
                    newConnectedName = deviceProps.value(QStringLiteral("Name")).toString();
                }
            }
        }
        arg.endMap();

        if (newAdapterPath != m_adapterPath) { m_adapterPath = newAdapterPath; changedAny = true; }
        if (newPowered != m_powered) { m_powered = newPowered; changedAny = true; }
        if (newDeviceConnected != m_deviceConnected) { m_deviceConnected = newDeviceConnected; changedAny = true; }
        if (newConnectedName != m_connectedDeviceName) { m_connectedDeviceName = newConnectedName; changedAny = true; }

        if (changedAny) {
            emit changed();
        }
    }

    int m_refreshGen = 0;
    QTimer m_refreshDebounce;
    bool m_available = false;
    QString m_adapterPath;
    bool m_powered = false;
    bool m_deviceConnected = false;
    QString m_connectedDeviceName;
    QVariantList m_devices;
    QString m_operationMessage;
    bool m_scanning = false;
};
