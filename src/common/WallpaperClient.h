#pragma once

#include <QObject>
#include <QUrl>
#include <QDir>
#include <QFileInfo>
#include <QStringList>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QDebug>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>

// QML-facing wallpaper state, shared by tde-wallpaper (draws it) and
// tsettings (Appearance page picks it). The source of truth lives in
// tde-daemon (org.tde.Moonlight.Daemon: getWallpaper / setWallpaper /
// wallpaperChanged), which also persists the choice to
// ~/.config/tde/wallpaper.json -- this class is just the client.
//
// Works without the daemon: `current` starts as "moonlight", set()
// still updates it locally, and as soon as the daemon (re)appears on
// the bus the real value is fetched and takes over.
//
// Wallpaper ids: "moonlight", "dusk", "aurora" (bundled), or an
// absolute path to an image file (custom).
class WallpaperClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString current READ current NOTIFY currentChanged)
    Q_PROPERTY(QStringList builtin READ builtin CONSTANT)

public:
    explicit WallpaperClient(QObject *parent = nullptr)
        : QObject(parent),
          m_watcher(kService, QDBusConnection::sessionBus(),
                    QDBusServiceWatcher::WatchForRegistration, this)
    {
        auto bus = QDBusConnection::sessionBus();
        bus.connect(kService, kPath, kIface, QStringLiteral("wallpaperChanged"),
                    this, SLOT(onDaemonChanged(QString)));
        connect(&m_watcher, &QDBusServiceWatcher::serviceRegistered, this,
                [this] { fetch(); });
        fetch();
    }

    QString current() const { return m_current; }
    QStringList builtin() const
    {
        return {QStringLiteral("moonlight"), QStringLiteral("dusk"), QStringLiteral("aurora")};
    }

    Q_INVOKABLE QString displayName(const QString &id) const
    {
        if (id.isEmpty()) {
            return {};
        }
        if (QDir::isAbsolutePath(id)) {
            return QFileInfo(id).completeBaseName();
        }
        return id.at(0).toUpper() + id.mid(1);
    }

    // Resolves an id to an image URL, or an empty URL if the file can't
    // be found. Search order: $TDE_WALLPAPER_DIR, XDG data dirs
    // (share/backgrounds/tde-moonlight, where `cmake --install` puts
    // the bundled images), <exe>/../share/..., then the source tree
    // (development builds).
    Q_INVOKABLE QUrl sourceFor(const QString &id) const
    {
        if (id.isEmpty()) {
            return {};
        }
        if (QDir::isAbsolutePath(id)) {
            return QFileInfo::exists(id) ? QUrl::fromLocalFile(id) : QUrl();
        }

        QStringList dirs;
        const QByteArray env = qgetenv("TDE_WALLPAPER_DIR");
        if (!env.isEmpty()) {
            dirs << QString::fromLocal8Bit(env);
        }
        const QString sub = QStringLiteral("/backgrounds/tde-moonlight");
        // Explicit system prefixes cover custom /usr/local installs even on
        // Qt builds whose GenericDataLocation list is distro-configured.
        dirs << QStringLiteral("/usr/local/share") + sub
             << QStringLiteral("/usr/share") + sub;
        const auto bases = QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
        for (const QString &base : bases) {
            dirs << base + sub;
        }
        dirs << QDir::cleanPath(QCoreApplication::applicationDirPath()
                                + QStringLiteral("/../share") + sub);
#ifdef TDE_WALLPAPER_SOURCE_DIR
        dirs << QStringLiteral(TDE_WALLPAPER_SOURCE_DIR);
#endif
        for (const QString &dir : std::as_const(dirs)) {
            const QString path = QDir::cleanPath(dir + QLatin1Char('/') + id + QStringLiteral(".jpg"));
            if (QFileInfo::exists(path) && QFileInfo(path).isReadable()) {
                qInfo().noquote() << "WallpaperClient: resolved" << id << "to" << path;
                return QUrl::fromLocalFile(path);
            }
        }

        // tde-wallpaper embeds these images, so its initial background does
        // not depend on install-prefix lookup or the daemon's startup timing.
        // tSettings doesn't embed this prefix and naturally falls back to the
        // installed shared wallpaper directory above.
        const QString resource = QStringLiteral(":/tde-wallpaper/")
                               + id + QStringLiteral(".jpg");
        if (QFileInfo::exists(resource)) {
            const QUrl resourceUrl(QStringLiteral("qrc:/tde-wallpaper/")
                                   + id + QStringLiteral(".jpg"));
            qInfo().noquote() << "WallpaperClient: resolved" << id
                              << "from embedded resource" << resourceUrl;
            return resourceUrl;
        }

        qWarning().noquote() << "WallpaperClient: could not find readable wallpaper" << id
                             << "in" << dirs;
        return {};
    }

    Q_INVOKABLE void set(const QString &id)
    {
        if (id.isEmpty()) {
            return;
        }
        apply(id); // optimistic: UI reacts immediately, daemon confirms below
        QDBusMessage msg = QDBusMessage::createMethodCall(kService, kPath, kIface,
                                                          QStringLiteral("setWallpaper"));
        msg << id;
        QDBusConnection::sessionBus().asyncCall(msg, 1500);
    }

signals:
    void currentChanged();

private slots:
    void onDaemonChanged(const QString &id) { apply(id); }

private:
    static inline const QString kService = QStringLiteral("org.tde.Moonlight.Daemon");
    static inline const QString kPath = QStringLiteral("/org/tde/Moonlight/Daemon");
    static inline const QString kIface = QStringLiteral("org.tde.Moonlight.Daemon");

    void apply(const QString &id)
    {
        if (id.isEmpty() || id == m_current) {
            return;
        }
        m_current = id;
        emit currentChanged();
    }

    void fetch()
    {
        QDBusMessage msg = QDBusMessage::createMethodCall(kService, kPath, kIface,
                                                          QStringLiteral("getWallpaper"));
        auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, 1500), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *self) {
            QDBusPendingReply<QString> reply = *self;
            if (reply.isValid()) {
                apply(reply.value());
            }
            self->deleteLater();
        });
    }

    QDBusServiceWatcher m_watcher;
    QString m_current = QStringLiteral("moonlight");
};
