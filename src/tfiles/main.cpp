#include <QFont>
#include <QGuiApplication>
#include <QQmlApplicationEngine>

#include "FileModel.h"
#include "IconThemeProvider.h"
#include "Theme.h"

int main(int argc, char *argv[])
{
    qputenv("QT_QUICK_CONTROLS_STYLE", QByteArrayLiteral("Basic"));
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("tfiles"));
    app.setOrganizationName(QStringLiteral("tDE"));
    app.setDesktopFileName(QStringLiteral("tfiles"));
    app.setFont(QFont(QStringLiteral("Inter")));

    Theme theme;
    FileModel files(app.arguments().value(1, QDir::homePath()));
    qmlRegisterSingletonInstance<Theme>("TDEMoonlight.Files", 1, 0, "Theme", &theme);
    qmlRegisterSingletonInstance<FileModel>("TDEMoonlight.Files", 1, 0, "Files", &files);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("icontheme"), new IconThemeProvider());
    engine.loadFromModule("TDEMoonlight.Files", "FilesWindow");
    if (engine.rootObjects().isEmpty())
        return -1;
    return app.exec();
}
