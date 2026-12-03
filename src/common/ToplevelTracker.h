#pragma once

#include <QObject>
#include <QSet>
#include <QMap>
#include <QString>

#include <QtWaylandClient/QWaylandClientExtension>

#include "qwayland-plasma-window-management.h"

// Real running-window tracking for the dock, via KWin's
// org_kde_plasma_window_management protocol (plasma-window-management.xml).
//
// NOT wlr-foreign-toplevel-management-v1 -- that's the protocol most
// documentation points to for "list all open windows on Wayland", but
// KWin does not implement it at all (confirmed via a KDE bug report
// explicitly requesting it, and third-party dock/panel projects
// documenting they had to use this KDE-specific protocol instead on
// Plasma). This means ToplevelTracker only produces real data under
// KWin/Plasma; on Sway or any other wlroots-based compositor, this
// protocol doesn't exist, isActive() stays false, and AppModel's own
// prior launched-by-us-only tracking (m_runningPids) is what the dock
// falls back to -- exactly the previous behavior, unchanged on those
// compositors.
//
// Protocol shape, per plasma-window-management.xml: binding
// org_kde_plasma_window_management gets a "window" event (deprecated,
// just an internal id with no app_id) for each already-open window at
// bind time and each newly-mapped one after, PLUS the "window_with_uuid"
// event (added in protocol version 13, carries an internal id and a
// uuid string -- still no object, no app_id directly). To get a
// per-window OBJECT (and from there, events like app_id_changed,
// unmapped), the client has to separately call get_window_by_uuid(uuid)
// for each uuid the window_with_uuid event reports, which creates an
// org_kde_plasma_window object scoped to that single window. This
// class listens for window_with_uuid, immediately requests the full
// per-window object for each one, and tracks each window's current
// app_id (updated whenever app_id_changed fires) until that window's
// own unmapped event arrives.
class ToplevelTracker
    : public QWaylandClientExtensionTemplate<ToplevelTracker>,
      public QtWayland::org_kde_plasma_window_management
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed)

public:
    // Single-class pattern, matching BackgroundEffectManager in
    // PanelBlur.h: QWaylandClientExtensionTemplate handles the global
    // binding/version negotiation and exposes isActive(), while this
    // same object is also the generated protocol class
    // (org_kde_plasma_window_management) that init()'s itself against
    // that bound global once available -- no separate wrapper class
    // needed, QWaylandClientExtensionTemplate already does that
    // init()-on-activeChanged wiring internally.
    ToplevelTracker() : QWaylandClientExtensionTemplate<ToplevelTracker>(16)
    {
        connect(this, &QWaylandClientExtension::activeChanged, this, &ToplevelTracker::changed);
    }

    bool active() const { return isActive(); }

    // Set of app_ids (as KWin reports them -- usually, but not always,
    // the same string as a .desktop file's basename) with at least one
    // currently-mapped window. AppModel cross-references this against
    // each AppItem's own id to decide isRunning when ToplevelTracker is
    // active, instead of (or alongside) its own process-liveness
    // heuristic.
    QSet<QString> runningAppIds() const { return m_runningAppIds; }

signals:
    void changed();

protected:
    // org_kde_plasma_window_management events
    void org_kde_plasma_window_management_window(uint32_t id) override
    {
        // Deprecated per the protocol's own description ("Deprecated:
        // internal window Id") -- carries no app_id and predates the
        // uuid-based event below, which this class relies on instead.
        // Intentionally unhandled.
        Q_UNUSED(id)
    }

    void org_kde_plasma_window_management_window_with_uuid(uint32_t id, const QString &uuid) override
    {
        Q_UNUSED(id)
        if (m_windows.contains(uuid)) {
            return; // already tracking this window
        }
        auto *window = new TrackedWindow(this, uuid);
        window->QtWayland::org_kde_plasma_window::init(get_window_by_uuid(uuid));
        m_windows.insert(uuid, window);
    }

private:
    // One tracked window's org_kde_plasma_window object + its current
    // app_id, removed from ToplevelTracker::m_windows (and
    // m_runningAppIds updated) once its own unmapped event fires.
    class TrackedWindow : public QObject, public QtWayland::org_kde_plasma_window
    {
    public:
        TrackedWindow(ToplevelTracker *owner, const QString &uuid)
            : QObject(owner), m_owner(owner), m_uuid(uuid) {}

        ~TrackedWindow() override
        {
            // Base destructor request, per protocol (destroy, since=4).
            if (QtWayland::org_kde_plasma_window::isInitialized()) {
                QtWayland::org_kde_plasma_window::destroy();
            }
        }

    protected:
        void org_kde_plasma_window_app_id_changed(const QString &app_id) override
        {
            if (!m_appId.isEmpty()) {
                m_owner->removeRunningAppId(m_appId);
            }
            m_appId = app_id;
            if (!m_appId.isEmpty()) {
                m_owner->addRunningAppId(m_appId);
            }
        }

        void org_kde_plasma_window_unmapped() override
        {
            if (!m_appId.isEmpty()) {
                m_owner->removeRunningAppId(m_appId);
            }
            m_owner->forgetWindow(m_uuid);
            // 'this' is deleted via forgetWindow() below (it owns the
            // TrackedWindow via QMap, deleteLater()'d from there) --
            // nothing further must touch member state after this call.
        }

        // Unhandled on purpose: title_changed, state_changed,
        // virtual_desktop_changed, themed_icon_name_changed,
        // initial_state, parent_window, geometry, icon_changed,
        // pid_changed, virtual_desktop_entered/left, application_menu,
        // activity_entered/left, resource_name_changed. None of these
        // are needed just to answer "is an app with this app_id
        // currently running" -- AppModel only consults runningAppIds().
        // A richer taskbar (real window titles/icons per entry, not
        // just a running dot on the pinned/launched icon) would start
        // from title_changed and icon_changed/get_icon here.

    private:
        ToplevelTracker *m_owner;
        QString m_uuid;
        QString m_appId;
    };

    // Reference-counted by design: one app_id can have more than one
    // open window (e.g. two browser windows), and closing just one of
    // them must not clear the app's running state while the other(s)
    // stay open. m_appIdWindowCounts tracks how many currently-tracked
    // windows report each app_id; m_runningAppIds (the public-facing
    // set) only gains or loses an entry when that count crosses 0 <-> 1,
    // not on every individual window add/remove.
    void addRunningAppId(const QString &appId)
    {
        int &count = m_appIdWindowCounts[appId];
        ++count;
        if (count == 1) {
            m_runningAppIds.insert(appId);
            emit changed();
        }
    }

    void removeRunningAppId(const QString &appId)
    {
        auto it = m_appIdWindowCounts.find(appId);
        if (it == m_appIdWindowCounts.end()) {
            return; // defensive -- shouldn't happen, but never go negative
        }
        --it.value();
        if (it.value() <= 0) {
            m_appIdWindowCounts.erase(it);
            m_runningAppIds.remove(appId);
            emit changed();
        }
    }

    void forgetWindow(const QString &uuid)
    {
        if (auto *window = m_windows.take(uuid)) {
            window->deleteLater();
        }
    }

    QMap<QString, TrackedWindow *> m_windows; // uuid -> window
    QSet<QString> m_runningAppIds;
    QMap<QString, int> m_appIdWindowCounts; // appId -> number of currently-tracked windows with that app_id

    friend class TrackedWindow;
};
