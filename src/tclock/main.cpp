#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QTimer>

#include "IconThemeProvider.h"
#include "Theme.h"

// tClock: a small live clock. Its window icon and face come from the same
// painter as the dock's clock icon.
int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("tclock"));
    app.setOrganizationName(QStringLiteral("tDE"));
    app.setDesktopFileName(QStringLiteral("tclock"));
    app.setFont(QFont(QStringLiteral("Inter")));

    Theme theme;
    qmlRegisterSingletonInstance<Theme>("TDEMoonlight.Clock", 1, 0, "Theme", &theme);

    auto updateIcon = [&app, &theme] {
        app.setWindowIcon(QIcon(QPixmap::fromImage(
            MoonlightIcons::render(QStringLiteral("tclock"), theme.accentColor(), 256))));
    };
    updateIcon();
    QObject::connect(&theme, &Theme::appearanceChanged, &app, updateIcon);
    QTimer iconTimer;
    QObject::connect(&iconTimer, &QTimer::timeout, &app, updateIcon);
    iconTimer.start(5000);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("icontheme"), new IconThemeProvider());
    engine.loadFromModule("TDEMoonlight.Clock", "ClockWindow");
    if (engine.rootObjects().isEmpty())
        return -1;
    return app.exec();
}
