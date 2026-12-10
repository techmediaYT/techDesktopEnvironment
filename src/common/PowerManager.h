#pragma once

#include <QObject>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>
#include <QProcess>
#include "AsyncProcess.h"
#include "AsyncDBus.h"
#include <QRegularExpression>
#include <QStringList>
#include <QSettings>
#include <QFile>
#include <QStandardPaths>

// Real power/session actions via org.freedesktop.login1 (systemd-
// logind, system bus) -- the standard way every logind-based desktop
// (GNOME, KDE, and effectively everything else on a systemd distro)
// shuts down, reboots, suspends, or locks the session, with logind's
// own polkit rules deciding whether the calling user is allowed to
// (typically yes, for the seat's active session, without a password
// prompt).
//
// This deliberately does not implement its own confirmation dialog
// logic -- PowerMenu.qml owns "are you sure", this class only performs
// the call once asked. Also deliberately doesn't try to detect "can
// this machine suspend" beyond CanSuspend()'s own answer -- logind
// already accounts for missing hardware support, disabled polkit
// rules, and everything else that could make an action unavailable.
//
// Registered as a QML singleton (see topbar/main.cpp).
class PowerManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool canPowerOff READ canPowerOff NOTIFY changed)
    Q_PROPERTY(bool canReboot READ canReboot NOTIFY changed)
    Q_PROPERTY(bool canSuspend READ canSuspend NOTIFY changed)
    Q_PROPERTY(bool canHibernate READ canHibernate NOTIFY changed)
    Q_PROPERTY(bool canLock READ canLock NOTIFY changed)
    Q_PROPERTY(bool profilesAvailable READ profilesAvailable NOTIFY changed)
    Q_PROPERTY(QStringList powerProfiles READ powerProfiles NOTIFY changed)
    Q_PROPERTY(QString activeProfile READ activeProfile NOTIFY changed)
    Q_PROPERTY(bool idleActionsAvailable READ idleActionsAvailable NOTIFY changed)
    Q_PROPERTY(bool screenOffAvailable READ screenOffAvailable NOTIFY changed)
    Q_PROPERTY(int idleLockSeconds READ idleLockSeconds NOTIFY changed)
    Q_PROPERTY(int screenOffSeconds READ screenOffSeconds NOTIFY changed)

public:
    explicit PowerManager(QObject *parent = nullptr) : QObject(parent)
    {
        refreshProfiles();
        m_idleActionsAvailable = !QStandardPaths::findExecutable(QStringLiteral("swayidle")).isEmpty();
        m_screenOffAvailable = !QStandardPaths::findExecutable(QStringLiteral("wlopm")).isEmpty();
        QSettings idleSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        m_idleLockSeconds = idleSettings.value(QStringLiteral("power/idleLockSeconds"), 0).toInt();
        m_screenOffSeconds = idleSettings.value(QStringLiteral("power/screenOffSeconds"), 0).toInt();
        if (m_idleActionsAvailable && (m_idleLockSeconds > 0 || m_screenOffSeconds > 0)) applyIdleActions();
        m_available = tde::serviceRegistered(QDBusConnection::systemBus(), QStringLiteral("org.freedesktop.login1"));
        if (!m_available) {
            qWarning() << "PowerManager: could not reach org.freedesktop.login1"
                       << "-- power menu actions will show as unavailable";
            return;
        }

        // The session-locking capability lives on the Session object for
        // the session we're running in, not on the Manager -- look it up
        // once at startup (asynchronously; canLock turns true when it lands).
        QDBusMessage lookup = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1"),
            QStringLiteral("org.freedesktop.login1.Manager"), QStringLiteral("GetSessionByPID"));
        lookup << static_cast<uint>(QCoreApplication::applicationPid());
        auto *lw = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(lookup, 3000), this);
        connect(lw, &QDBusPendingCallWatcher::finished, this, [this, lw] {
            QDBusPendingReply<QDBusObjectPath> r = *lw;
            if (r.isValid()) { m_sessionPath = r.value().path(); emit changed(); }
            lw->deleteLater();
        });

        refreshCapabilities();
    }

    bool available() const { return m_available; }
    bool canPowerOff() const { return m_canPowerOff; }
    bool canReboot() const { return m_canReboot; }
    bool canSuspend() const { return m_canSuspend; }
    bool canHibernate() const { return m_canHibernate; }
    bool canLock() const { return !m_sessionPath.isEmpty(); }
    bool profilesAvailable() const { return m_profilesAvailable; }
    QStringList powerProfiles() const { return m_powerProfiles; }
    QString activeProfile() const { return m_activeProfile; }
    bool idleActionsAvailable() const { return m_idleActionsAvailable; }
    bool screenOffAvailable() const { return m_screenOffAvailable; }
    int idleLockSeconds() const { return m_idleLockSeconds; }
    int screenOffSeconds() const { return m_screenOffSeconds; }

    Q_INVOKABLE void setIdleTimeouts(int lockSeconds, int screenSeconds)
    {
        if (!m_idleActionsAvailable) return;
        m_idleLockSeconds = qBound(0, lockSeconds, 7200);
        m_screenOffSeconds = m_screenOffAvailable ? qBound(0, screenSeconds, 7200) : 0;
        QSettings settings(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        settings.setValue(QStringLiteral("power/idleLockSeconds"), m_idleLockSeconds);
        settings.setValue(QStringLiteral("power/screenOffSeconds"), m_screenOffSeconds);
        applyIdleActions();
        emit changed();
    }

    Q_INVOKABLE void refreshProfiles()
    {
        if (m_profilesBusy) return;
        m_profilesBusy = true;
        tde::run(this, QStringLiteral("powerprofilesctl"), {QStringLiteral("list")}, [this](bool ok, const QString &output) {
            if (!ok) {
                m_profilesBusy = false;
                if (m_profilesAvailable) { m_profilesAvailable = false; m_powerProfiles.clear(); m_activeProfile.clear(); emit changed(); }
                return;
            }
            QStringList profiles;
            static const QRegularExpression profileRe(QStringLiteral("^\\s*[*]?\\s*([A-Za-z0-9_-]+):\\s*$"));
            for (const QString &line : output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
                const auto match = profileRe.match(line);
                if (match.hasMatch()) profiles.append(match.captured(1));
            }
            tde::run(this, QStringLiteral("powerprofilesctl"), {QStringLiteral("get")}, [this, profiles](bool ok2, const QString &out) {
                m_profilesBusy = false;
                const QString active = ok2 ? out.trimmed() : QString();
                if (profiles != m_powerProfiles || active != m_activeProfile || !m_profilesAvailable) {
                    m_powerProfiles = profiles;
                    m_activeProfile = active;
                    m_profilesAvailable = !profiles.isEmpty();
                    emit changed();
                }
            });
        });
    }

    Q_INVOKABLE void setPowerProfile(const QString &profile)
    {
        if (!m_profilesAvailable || !m_powerProfiles.contains(profile)) return;
        m_activeProfile = profile; // optimistic; confirmed by refresh below
        emit changed();
        tde::run(this, QStringLiteral("powerprofilesctl"), {QStringLiteral("set"), profile},
                 [this](bool, const QString &) { refreshProfiles(); });
    }

public slots:
    // interactive=true (the "true" arguments below) lets logind/polkit
    // show its own auth prompt if the action isn't already allowed
    // outright for this session -- matches what every other desktop's
    // power menu passes, rather than silently failing for a user who'd
    // need to authenticate.
    Q_INVOKABLE void powerOff()
    {
        if (m_available) managerCall(QStringLiteral("PowerOff"));
    }
    Q_INVOKABLE void reboot()
    {
        if (m_available) managerCall(QStringLiteral("Reboot"));
    }
    Q_INVOKABLE void suspend()
    {
        if (m_available) managerCall(QStringLiteral("Suspend"));
    }
    Q_INVOKABLE void hibernate()
    {
        if (m_available) managerCall(QStringLiteral("Hibernate"));
    }
    Q_INVOKABLE void lockSession() { sessionCall(QStringLiteral("Lock")); }
    // Ends the current graphical session without powering the machine
    // off -- logind's Session.Terminate is the correct call for "log
    // out" (as opposed to Manager.PowerOff/Reboot, which affect the
    // whole machine).
    Q_INVOKABLE void logOut() { sessionCall(QStringLiteral("Terminate")); }

signals:
    void changed();

private:
    // Fire-and-forget: a polkit auth prompt (interactive=true) can stay
    // open for a long time and must never freeze the UI while it does.
    void managerCall(const QString &method)
    {
        QDBusMessage m = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1"),
            QStringLiteral("org.freedesktop.login1.Manager"), method);
        m << true;
        QDBusConnection::systemBus().asyncCall(m, 120000);
    }
    void sessionCall(const QString &method)
    {
        if (m_sessionPath.isEmpty()) return;
        QDBusMessage m = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.login1"), m_sessionPath,
            QStringLiteral("org.freedesktop.login1.Session"), method);
        QDBusConnection::systemBus().asyncCall(m, 5000);
    }

    void applyIdleActions()
    {
        QSettings settings(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        const qint64 oldPid = settings.value(QStringLiteral("power/swayidlePid"), 0).toLongLong();
        if (oldPid > 1) {
            QFile cmdline(QStringLiteral("/proc/%1/cmdline").arg(oldPid));
            if (cmdline.open(QIODevice::ReadOnly) && cmdline.readAll().contains("swayidle"))
                tde::run(this, QStringLiteral("kill"), {QStringLiteral("-TERM"), QString::number(oldPid)});
        }
        settings.remove(QStringLiteral("power/swayidlePid"));
        if (m_idleLockSeconds <= 0 && m_screenOffSeconds <= 0) return;
        QStringList args{QStringLiteral("-w")};
        if (m_idleLockSeconds > 0)
            args << QStringLiteral("timeout") << QString::number(m_idleLockSeconds) << QStringLiteral("loginctl lock-session");
        if (m_screenOffSeconds > 0 && m_screenOffAvailable) {
            args << QStringLiteral("timeout") << QString::number(m_screenOffSeconds) << QStringLiteral("wlopm --off '*'")
                 << QStringLiteral("resume") << QStringLiteral("wlopm --on '*'");
        }
        args << QStringLiteral("before-sleep") << QStringLiteral("loginctl lock-session");
        qint64 pid = 0;
        if (QProcess::startDetached(QStringLiteral("swayidle"), args, QString(), &pid))
            settings.setValue(QStringLiteral("power/swayidlePid"), pid);
    }

    // Each Can* call replies "yes" / "no" / "challenge" (challenge =
    // allowed after a polkit prompt) -- treat "challenge" as available.
    void refreshCapabilities()
    {
        const auto check = [this](const QString &method, bool PowerManager::*flag) {
            QDBusMessage m = QDBusMessage::createMethodCall(
                QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1"),
                QStringLiteral("org.freedesktop.login1.Manager"), method);
            auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(m, 3000), this);
            connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, flag] {
                QDBusPendingReply<QString> r = *w;
                const bool can = r.isValid() && (r.value() == QLatin1String("yes") || r.value() == QLatin1String("challenge"));
                if (this->*flag != can) { this->*flag = can; emit changed(); }
                w->deleteLater();
            });
        };
        check(QStringLiteral("CanPowerOff"), &PowerManager::m_canPowerOff);
        check(QStringLiteral("CanReboot"), &PowerManager::m_canReboot);
        check(QStringLiteral("CanSuspend"), &PowerManager::m_canSuspend);
        check(QStringLiteral("CanHibernate"), &PowerManager::m_canHibernate);
    }

    bool m_profilesBusy = false;
    QString m_sessionPath;
    bool m_available = false;
    bool m_canPowerOff = false;
    bool m_canReboot = false;
    bool m_canSuspend = false;
    bool m_canHibernate = false;
    bool m_profilesAvailable = false;
    QStringList m_powerProfiles;
    QString m_activeProfile;
    bool m_idleActionsAvailable = false;
    bool m_screenOffAvailable = false;
    int m_idleLockSeconds = 0;
    int m_screenOffSeconds = 0;
};
