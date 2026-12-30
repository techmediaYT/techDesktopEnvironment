#include "SessionCatalog.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QSet>
#include <QStandardPaths>

namespace techdm {

QStringList SessionCatalog::defaultDataDirectories()
{
    QStringList result;
    const QString dataHome = qEnvironmentVariable("XDG_DATA_HOME");
    result.append(dataHome.isEmpty()
        ? QDir::homePath() + QStringLiteral("/.local/share")
        : dataHome);

    const QString dataDirs = qEnvironmentVariable("XDG_DATA_DIRS",
                                                   QStringLiteral("/usr/local/share:/usr/share"));
    for (const QString &directory : dataDirs.split(QLatin1Char(':'), Qt::SkipEmptyParts))
        result.append(directory);

    result.removeDuplicates();
    return result;
}

QVector<SessionEntry> SessionCatalog::scan(const QStringList &dataDirectories)
{
    const QStringList roots = dataDirectories.isEmpty()
        ? defaultDataDirectories() : dataDirectories;

    QVector<SessionEntry> sessions;
    QSet<QString> seenIds;

    // User-level entries are considered before system entries, so a
    // user's session with the same desktop-file ID takes precedence.
    for (const QString &root : roots) {
        const QStringList sessionKinds{QStringLiteral("wayland"), QStringLiteral("x11")};
        for (const QString &kind : sessionKinds) {
            const QString directory = root + QStringLiteral("/")
                + (kind == QLatin1String("wayland")
                    ? QStringLiteral("wayland-sessions")
                    : QStringLiteral("xsessions"));

            const QDir dir(directory);
            const QFileInfoList files = dir.entryInfoList(
                {QStringLiteral("*.desktop")}, QDir::Files | QDir::Readable,
                QDir::Name);

            for (const QFileInfo &file : files) {
                const QString id = file.fileName();
                const QString sessionId = kind + QLatin1Char(':') + id;
                if (seenIds.contains(sessionId))
                    continue;

                QSettings desktop(file.absoluteFilePath(), QSettings::IniFormat);
                desktop.beginGroup(QStringLiteral("Desktop Entry"));

                const QString entryType = desktop.value(QStringLiteral("Type")).toString();
                const bool hidden = desktop.value(QStringLiteral("Hidden"), false).toBool()
                    || desktop.value(QStringLiteral("NoDisplay"), false).toBool();
                const QString name = desktop.value(QStringLiteral("Name")).toString().trimmed();
                const QString exec = desktop.value(QStringLiteral("Exec")).toString().trimmed();
                const QString tryExec = desktop.value(QStringLiteral("TryExec")).toString().trimmed();
                const QString comment = desktop.value(QStringLiteral("Comment")).toString().trimmed();
                desktop.endGroup();

                if (hidden || entryType != QLatin1String("Application")
                    || name.isEmpty() || exec.isEmpty())
                    continue;

                // TryExec is a desktop-entry availability hint. Never
                // parse or execute Exec here; launch-time handling belongs
                // to the privileged/session backend and must not use a shell.
                if (!tryExec.isEmpty()) {
                    const QFileInfo tryExecInfo(tryExec);
                    const bool available = tryExecInfo.isAbsolute()
                        ? tryExecInfo.isExecutable()
                        : !QStandardPaths::findExecutable(tryExec).isEmpty();
                    if (!available)
                        continue;
                }

                SessionEntry entry;
                entry.id = sessionId;
                entry.name = name;
                entry.comment = comment;
                entry.desktopFile = file.absoluteFilePath();
                entry.exec = exec;
                entry.tryExec = tryExec;
                entry.type = kind;
                sessions.append(entry);
                seenIds.insert(sessionId);
            }
        }
    }

    return sessions;
}

} // namespace techdm
