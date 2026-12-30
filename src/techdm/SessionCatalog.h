#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace techdm {

struct SessionEntry
{
    QString id;
    QString name;
    QString comment;
    QString desktopFile;
    QString exec;
    QString tryExec;
    QString type; // "wayland" or "x11"
};

class SessionCatalog
{
public:
    // Searches the XDG user and system data directories for standard
    // Wayland and X11 session desktop files. Entries are metadata only:
    // this class deliberately never executes desktop-file Exec strings.
    static QVector<SessionEntry> scan(const QStringList &dataDirectories = {});
    static QStringList defaultDataDirectories();
};

} // namespace techdm
