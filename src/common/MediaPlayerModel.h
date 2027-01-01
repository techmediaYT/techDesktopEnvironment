#pragma once

#include <QObject>
#include <QTimer>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusArgument>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QVariantMap>
#include <QDebug>

// "Now playing" + transport controls via MPRIS (org.mpris.MediaPlayer2.*,
// session bus).
//
// All D-Bus traffic is asynchronous with a short timeout: the old version made
// ~6 blocking calls on the GUI thread every 1.5s, so one hung player (frozen
// browser) froze the whole top bar for up to 25s per call.
//
// Tracks the first non-proxy player found (playerctld is skipped); sticks with
// it until it disappears. When it does, all state is cleared (the old "nothing
// found" cleanup was dead code and the last track stayed on screen forever).
class MediaPlayerModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString playerName READ playerName NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString artist READ artist NOTIFY changed)
    Q_PROPERTY(QString artUrl READ artUrl NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(bool canGoNext READ canGoNext NOTIFY changed)
    Q_PROPERTY(bool canGoPrevious READ canGoPrevious NOTIFY changed)

public:
    explicit MediaPlayerModel(QObject *parent = nullptr) : QObject(parent)
    {
        if (!QDBusConnection::sessionBus().isConnected()) {
            qWarning() << "MediaPlayerModel: no session bus -- media controls will show as unavailable";
            return;
        }

        QDBusConnection::sessionBus().connect(
            QStringLiteral("org.freedesktop.DBus"),
            QStringLiteral("/org/freedesktop/DBus"),
            QStringLiteral("org.freedesktop.DBus"),
            QStringLiteral("NameOwnerChanged"),
            this, SLOT(handleNameOwnerChanged(QString, QString, QString)));

        m_pollTimer.setInterval(2000);
        connect(&m_pollTimer, &QTimer::timeout, this, [this]() {
            if (!m_serviceName.isEmpty()) {
                refreshFromService(m_serviceName);
            }
        });

        findPlayer();
    }

    bool available() const { return !m_serviceName.isEmpty(); }
    QString playerName() const { return m_playerName; }
    QString title() const { return m_title; }
    QString artist() const { return m_artist; }
    QString artUrl() const { return m_artUrl; }
    bool playing() const { return m_playing; }
    bool canGoNext() const { return m_canGoNext; }
    bool canGoPrevious() const { return m_canGoPrevious; }

public slots:
    Q_INVOKABLE void playPause() { callPlayerMethod(QStringLiteral("PlayPause")); }
    Q_INVOKABLE void next() { callPlayerMethod(QStringLiteral("Next")); }
    Q_INVOKABLE void previous() { callPlayerMethod(QStringLiteral("Previous")); }

signals:
    void changed();

private slots:
    void handleNameOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner)
    {
        Q_UNUSED(oldOwner)
        if (!name.startsWith(QLatin1String("org.mpris.MediaPlayer2."))) {
            return;
        }
        if (newOwner.isEmpty() && name == m_serviceName) {
            dropPlayer();
        }
        findPlayer();
    }

private:
    static constexpr int kTimeoutMs = 800;

    static QDBusMessage propsCall(const QString &service, const QString &method)
    {
        return QDBusMessage::createMethodCall(service, QStringLiteral("/org/mpris/MediaPlayer2"),
                                              QStringLiteral("org.freedesktop.DBus.Properties"), method);
    }

    // Forget the tracked player and clear everything the UI shows.
    void dropPlayer()
    {
        m_serviceName.clear();
        m_pollTimer.stop();
        ++m_generation; // invalidates in-flight replies
        const bool hadState = !m_playerName.isEmpty() || !m_title.isEmpty() || !m_artist.isEmpty()
                              || m_playing || m_canGoNext || m_canGoPrevious || !m_artUrl.isEmpty();
        m_playerName.clear();
        m_title.clear();
        m_artist.clear();
        m_artUrl.clear();
        m_playing = false;
        m_canGoNext = false;
        m_canGoPrevious = false;
        // `available` flips with m_serviceName, so always notify.
        Q_UNUSED(hadState)
        emit changed();
    }

    void findPlayer()
    {
        if (!m_serviceName.isEmpty()) {
            return;
        }
        QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
        if (!bus) {
            return;
        }
        const QStringList names = bus->registeredServiceNames();
        for (const QString &name : names) {
            if (!name.startsWith(QLatin1String("org.mpris.MediaPlayer2."))
                || name.endsWith(QLatin1String(".playerctld"))) {
                continue;
            }
            m_serviceName = name;
            ++m_generation;
            fetchIdentity(name);
            refreshFromService(name);
            m_pollTimer.start();
            emit changed(); // available == true
            return;
        }
    }

    void fetchIdentity(const QString &service)
    {
        QDBusMessage msg = propsCall(service, QStringLiteral("Get"));
        msg << QStringLiteral("org.mpris.MediaPlayer2") << QStringLiteral("Identity");
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, kTimeoutMs), this);
        const uint gen = m_generation;
        connect(watcher, &QDBusPendingCallWatcher::finished, this,
                [this, service, gen](QDBusPendingCallWatcher *w) {
                    w->deleteLater();
                    if (gen != m_generation || service != m_serviceName) {
                        return;
                    }
                    QDBusPendingReply<QVariant> reply = *w;
                    QString name = reply.isError() ? QString() : reply.value().toString();
                    if (name.isEmpty()) {
                        name = service.mid(QStringLiteral("org.mpris.MediaPlayer2.").size());
                    }
                    if (name != m_playerName) {
                        m_playerName = name;
                        emit changed();
                    }
                });
    }

    void refreshFromService(const QString &service)
    {
        if (m_refreshInFlight) {
            return;
        }
        QDBusMessage msg = propsCall(service, QStringLiteral("GetAll"));
        msg << QStringLiteral("org.mpris.MediaPlayer2.Player");
        m_refreshInFlight = true;
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, kTimeoutMs), this);
        const uint gen = m_generation;
        connect(watcher, &QDBusPendingCallWatcher::finished, this,
                [this, service, gen](QDBusPendingCallWatcher *w) {
                    w->deleteLater();
                    m_refreshInFlight = false;
                    if (gen != m_generation || service != m_serviceName) {
                        return;
                    }
                    QDBusPendingReply<QVariantMap> reply = *w;
                    if (reply.isError()) {
                        // Player gone/unresponsive: drop it (clears the UI);
                        // a later NameOwnerChanged finds the next one.
                        dropPlayer();
                        QTimer::singleShot(3000, this, [this]() { findPlayer(); });
                        return;
                    }
                    applyProperties(reply.value());
                });
    }

    void applyProperties(const QVariantMap &props)
    {
        bool changedAny = false;

        const bool newPlaying = props.value(QStringLiteral("PlaybackStatus")).toString() == QLatin1String("Playing");
        if (newPlaying != m_playing) { m_playing = newPlaying; changedAny = true; }

        const bool newNext = props.value(QStringLiteral("CanGoNext")).toBool();
        if (newNext != m_canGoNext) { m_canGoNext = newNext; changedAny = true; }

        const bool newPrev = props.value(QStringLiteral("CanGoPrevious")).toBool();
        if (newPrev != m_canGoPrevious) { m_canGoPrevious = newPrev; changedAny = true; }

        QString newTitle;
        QString newArtist;
        const QVariant metaVar = props.value(QStringLiteral("Metadata"));
        QVariantMap metadata;
        if (metaVar.canConvert<QDBusArgument>()) {
            metadata = qdbus_cast<QVariantMap>(metaVar.value<QDBusArgument>());
        } else {
            metadata = metaVar.toMap();
        }
        newTitle = metadata.value(QStringLiteral("xesam:title")).toString();
        const QStringList artists = metadata.value(QStringLiteral("xesam:artist")).toStringList();
        if (!artists.isEmpty()) {
            newArtist = artists.join(QStringLiteral(", "));
        }
        if (newTitle != m_title) { m_title = newTitle; changedAny = true; }
        if (newArtist != m_artist) { m_artist = newArtist; changedAny = true; }

        const QString newArtUrl = metadata.value(QStringLiteral("mpris:artUrl")).toString();
        if (newArtUrl != m_artUrl) { m_artUrl = newArtUrl; changedAny = true; }

        if (changedAny) {
            emit changed();
        }
    }

    void callPlayerMethod(const QString &method)
    {
        if (m_serviceName.isEmpty()) {
            return;
        }
        QDBusMessage msg = QDBusMessage::createMethodCall(
            m_serviceName, QStringLiteral("/org/mpris/MediaPlayer2"),
            QStringLiteral("org.mpris.MediaPlayer2.Player"), method);
        QDBusConnection::sessionBus().asyncCall(msg, kTimeoutMs); // fire and forget
        const QString service = m_serviceName;
        QTimer::singleShot(150, this, [this, service]() {
            if (service == m_serviceName) {
                refreshFromService(service);
            }
        });
    }

    QString m_serviceName;
    QString m_playerName;
    QString m_title;
    QString m_artist;
    QString m_artUrl;
    bool m_playing = false;
    bool m_canGoNext = false;
    bool m_canGoPrevious = false;
    bool m_refreshInFlight = false;
    uint m_generation = 0;
    QTimer m_pollTimer;
};
