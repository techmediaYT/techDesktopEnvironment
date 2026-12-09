#pragma once

#include <QAbstractListModel>
#include <QSortFilterProxyModel>
#include <QStringList>
#include <QMap>
#include <QTimer>

#ifdef TDE_TOPLEVEL_TRACKING_ENABLED
class ToplevelTracker;
#endif

struct AppItem {
    QString id;         // .desktop filename without extension, e.g. "firefox"
    QString name;        // Name= from the desktop entry
    QString iconName;    // Icon= from the desktop entry (theme icon name or path)
    QString execPath;    // Exec= with field codes (%f, %u, etc) stripped
    bool isPinned = false;
    bool isRunning = false;
    bool isSystemApp = false; // derived from the desktop entry Categories= key for what this actually tracks
};

// Real application list sourced from XDG .desktop files under the
// standard system/user application directories -- not a hardcoded
// placeholder list. Pin state is fetched from DesktopDaemon over D-Bus
// so it persists across dock restarts and stays in sync if multiple
// components (dock, app menu) change it.
class AppModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum AppRoles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        IconNameRole,
        ExecRole,
        PinnedRole,
        RunningRole,
        SystemRole
    };

    explicit AppModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void togglePinState(const QString &appId);
    Q_INVOKABLE void launchApplication(const QString &appId);

    // Re-scan the .desktop directories. Apps installed/removed after
    // startup won't appear until this (or a restart) runs -- there's no
    // filesystem watcher wired up yet; that's a reasonable follow-up if
    // live install/uninstall needs to reflect immediately.
    Q_INVOKABLE void refresh();

#ifdef TDE_TOPLEVEL_TRACKING_ENABLED
    // Set from dock/main.cpp right after construction -- not owned by
    // AppModel (main.cpp keeps the real instance alive for the
    // process's lifetime, same ownership pattern as every other
    // singleton there). Null is a valid, expected state (construction
    // order, or the compositor not supporting the protocol at all --
    // see ToplevelTracker.h) and is handled the same as "not set".
    void setToplevelTracker(ToplevelTracker *tracker);
#endif

private:
    void loadDesktopEntries();
    void refreshPinnedStateFromDaemon();
    void checkRunningProcesses();
    bool isAppRunning(const AppItem &item) const;
#ifdef TDE_TOPLEVEL_TRACKING_ENABLED
    void refreshAllRunningStates();
#endif

    QList<AppItem> m_apps;

    // appId -> PIDs of processes we personally launched via
    // launchApplication() that (as of the last poll) are still alive.
    // This is a heuristic, not real window tracking: it only knows
    // about apps launched through the dock/app menu themselves, and
    // it can't tell "has an open window" from "process alive but
    // still starting up" or "running with no window at all" (a tray
    // app, say). Still consulted even when a ToplevelTracker is active
    // (isAppRunning() checks both) so a just-launched app shows as
    // running immediately, before its window has actually mapped and
    // the tracker has learned its app_id.
    QMap<QString, QList<qint64>> m_runningPids;
    QTimer m_livenessTimer;

#ifdef TDE_TOPLEVEL_TRACKING_ENABLED
    ToplevelTracker *m_toplevelTracker = nullptr;
#endif
};

// App-menu-only filtered view. The dock continues to use AppModel so pinned
// system tools are never hidden from the dock itself. Administrative/system
// entries are hidden by default. The programmatic override is intentionally
// not exposed as a visible launcher control.
class AppLauncherModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(bool showSystemApps READ showSystemApps WRITE setShowSystemApps
               NOTIFY showSystemAppsChanged)

public:
    explicit AppLauncherModel(AppModel *source, QObject *parent = nullptr);

    bool showSystemApps() const { return m_showSystemApps; }
    void setShowSystemApps(bool show);

signals:
    void showSystemAppsChanged();

protected:
    bool filterAcceptsRow(int sourceRow,
                          const QModelIndex &sourceParent) const override;

private:
    bool m_showSystemApps = false;
};
