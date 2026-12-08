#pragma once

#include <QObject>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusObjectPath>
#include <QVariantList>
#include <QVariantMap>
#include <QRegularExpression>
#include <QProcessEnvironment>
#include <QDebug>

// User account listing and management through AccountsService. Creation,
// password changes and locking are delegated to AccountsService/Polkit;
// tSettings never edits /etc/passwd or shadow files directly.
class AccountsModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QVariantList users READ users NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)

public:
    explicit AccountsModel(QObject *parent = nullptr) : QObject(parent)
    {
        m_accounts = new QDBusInterface(QStringLiteral("org.freedesktop.Accounts"),
            QStringLiteral("/org/freedesktop/Accounts"), QStringLiteral("org.freedesktop.Accounts"),
            QDBusConnection::systemBus(), this);
        m_available = m_accounts->isValid();
        if (m_available) refresh();
        else m_message = QStringLiteral("AccountsService is not available on this system.");
    }

    bool available() const { return m_available; }
    QVariantList users() const { return m_users; }
    QString message() const { return m_message; }

    Q_INVOKABLE void refresh()
    {
        if (!m_available) return;
        QDBusReply<QList<QDBusObjectPath>> reply = m_accounts->call(QStringLiteral("ListCachedUsers"));
        if (!reply.isValid()) {
            m_message = reply.error().message();
            emit changed();
            return;
        }
        QVariantList result;
        for (const QDBusObjectPath &path : reply.value()) {
            QDBusInterface user(QStringLiteral("org.freedesktop.Accounts"), path.path(),
                QStringLiteral("org.freedesktop.Accounts.User"), QDBusConnection::systemBus());
            if (!user.isValid()) continue;
            QVariantMap item;
            item.insert(QStringLiteral("path"), path.path());
            item.insert(QStringLiteral("name"), user.property("UserName").toString());
            item.insert(QStringLiteral("realName"), user.property("RealName").toString());
            item.insert(QStringLiteral("accountType"), user.property("AccountType").toUInt());
            item.insert(QStringLiteral("locked"), user.property("Locked").toBool());
            item.insert(QStringLiteral("systemAccount"), user.property("SystemAccount").toBool());
            item.insert(QStringLiteral("current"), item.value(QStringLiteral("name")).toString() == QProcessEnvironment::systemEnvironment().value(QStringLiteral("USER")));
            result.append(item);
        }
        m_users = result;
        m_message = QStringLiteral("%1 account(s) found").arg(result.size());
        emit changed();
    }

    Q_INVOKABLE bool createUser(const QString &username, const QString &realName,
                                const QString &password, bool administrator)
    {
        if (!m_available) return fail(QStringLiteral("AccountsService is unavailable."));
        static const QRegularExpression validName(QStringLiteral("^[a-z_][a-z0-9_-]*[$]?$"));
        if (!validName.match(username).hasMatch()) return fail(QStringLiteral("Use a lowercase Linux username (letters, numbers, _ or -)."));
        if (password.size() < 8) return fail(QStringLiteral("Choose a password with at least 8 characters."));
        QDBusReply<QDBusObjectPath> created = m_accounts->call(QStringLiteral("CreateUser"),
            username, realName, uint(administrator ? 1 : 0));
        if (!created.isValid()) return fail(created.error().message());
        QDBusInterface user(QStringLiteral("org.freedesktop.Accounts"), created.value().path(),
            QStringLiteral("org.freedesktop.Accounts.User"), QDBusConnection::systemBus());
        QDBusReply<void> passwordResult = user.call(QStringLiteral("SetPassword"), password, QString());
        if (!passwordResult.isValid()) {
            m_message = QStringLiteral("Account created, but password setup failed: %1").arg(passwordResult.error().message());
            refresh();
            return false;
        }
        m_message = QStringLiteral("User account created.");
        refresh();
        return true;
    }

    Q_INVOKABLE void setLocked(const QString &path, bool locked)
    {
        if (!m_available || path.isEmpty()) return;
        QDBusInterface user(QStringLiteral("org.freedesktop.Accounts"), path,
            QStringLiteral("org.freedesktop.Accounts.User"), QDBusConnection::systemBus());
        QDBusReply<void> reply = user.call(QStringLiteral("SetLocked"), locked);
        m_message = reply.isValid() ? (locked ? QStringLiteral("Account locked.") : QStringLiteral("Account unlocked."))
                                    : reply.error().message();
        refresh();
    }

    Q_INVOKABLE void deleteUser(const QString &path, bool removeFiles)
    {
        if (!m_available || path.isEmpty()) return;
        QDBusReply<void> reply = m_accounts->call(QStringLiteral("DeleteUser"), QDBusObjectPath(path), removeFiles);
        m_message = reply.isValid() ? QStringLiteral("User account deleted.") : reply.error().message();
        refresh();
    }

signals:
    void changed();

private:
    bool fail(const QString &message) { m_message = message; emit changed(); return false; }
    QDBusInterface *m_accounts = nullptr;
    bool m_available = false;
    QVariantList m_users;
    QString m_message;
};
