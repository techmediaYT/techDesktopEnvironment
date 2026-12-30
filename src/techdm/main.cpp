#include "SessionCatalog.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("techdm"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("tDE display-manager session catalog"));
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption listSessionsOption(
        QStringList{QStringLiteral("l"), QStringLiteral("list-sessions")},
        QStringLiteral("List installed Wayland and X11 sessions as JSON."));
    parser.addOption(listSessionsOption);
    parser.process(app);

    if (!parser.isSet(listSessionsOption)) {
        QTextStream(stderr) << "techdm: the display-manager service is not yet enabled.\n"
                            << "Use --list-sessions to inspect sessions discovered on this system.\n";
        return 2;
    }

    QJsonArray entries;
    for (const techdm::SessionEntry &session : techdm::SessionCatalog::scan()) {
        QJsonObject item;
        item.insert(QStringLiteral("id"), session.id);
        item.insert(QStringLiteral("name"), session.name);
        item.insert(QStringLiteral("comment"), session.comment);
        item.insert(QStringLiteral("type"), session.type);
        item.insert(QStringLiteral("desktopFile"), session.desktopFile);
        entries.append(item);
    }

    QTextStream(stdout) << QJsonDocument(entries).toJson(QJsonDocument::Indented);
    return 0;
}
