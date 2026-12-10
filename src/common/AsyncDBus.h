#pragma once

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QObject>
#include <QVariantMap>
#include <functional>

// Non-blocking D-Bus property helpers (org.freedesktop.DBus.Properties).
// QDBusInterface::property()/call() block the GUI thread for a full round
// trip -- and constructing a QDBusInterface introspects the remote object
// first, a second one -- so models use these instead. Callbacks run on the
// owner's thread and are dropped if `owner` is destroyed first.
namespace tde {

using PropsCallback = std::function<void(const QVariantMap &props)>;

inline void getAll(QObject *owner, const QDBusConnection &bus, const QString &service,
                   const QString &path, const QString &interface, PropsCallback done)
{
    QDBusMessage m = QDBusMessage::createMethodCall(service, path,
        QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("GetAll"));
    m << interface;
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(m, 3000), owner);
    QObject::connect(w, &QDBusPendingCallWatcher::finished, owner, [w, done](QDBusPendingCallWatcher *) {
        QDBusPendingReply<QVariantMap> r = *w;
        if (done) done(r.isValid() ? r.value() : QVariantMap());
        w->deleteLater();
    });
}

inline void setProperty(QObject *owner, const QDBusConnection &bus, const QString &service,
                        const QString &path, const QString &interface, const QString &name,
                        const QVariant &value, std::function<void(bool ok)> done = {})
{
    QDBusMessage m = QDBusMessage::createMethodCall(service, path,
        QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Set"));
    m << interface << name << QVariant::fromValue(QDBusVariant(value));
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(m, 3000), owner);
    QObject::connect(w, &QDBusPendingCallWatcher::finished, owner, [w, done](QDBusPendingCallWatcher *) {
        if (done) done(!QDBusPendingReply<>(*w).isError());
        w->deleteLater();
    });
}

inline bool serviceRegistered(const QDBusConnection &bus, const QString &service)
{
    return bus.isConnected() && bus.interface() && bus.interface()->isServiceRegistered(service);
}

} // namespace tde
