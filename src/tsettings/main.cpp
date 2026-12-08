#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QCommandLineParser>
#include <QCommandLineOption>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QIcon>
#include <QFont>

#include "Theme.h"
#include "WallpaperClient.h"
#ifdef TDE_BLUR_ENABLED
#include "PanelBlur.h"
#endif

// tSettings -- the full system settings app referenced from
// ControlPanel.qml's "All settings.." row. Not implemented yet: this is
// a real, buildable placeholder (not a dangling reference to a binary
// that doesn't exist) that shows a single "coming soon" window and
// accepts the --page flag SettingsLauncher already passes, so wiring
// deep-links from other panels (Wi-Fi tile's "..." button, for example)
// doesn't need to change again once the real panels land -- only
// SettingsWindow.qml's content does.
int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setFont(QFont(QStringLiteral("Inter")));
    app.setApplicationName(QStringLiteral("tsettings"));
    app.setOrganizationName(QStringLiteral("tDE"));
    app.setWindowIcon(QIcon(QStringLiteral("qrc:/qt/qml/TDEMoonlight/Settings/assets/icons/tsettings.png")));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("tDE Moonlight system settings"));
    parser.addHelpOption();
    QCommandLineOption pageOption(
        QStringLiteral("page"),
        QStringLiteral("Open directly to a specific settings page (not implemented yet)."),
        QStringLiteral("page"));
    parser.addOption(pageOption);
    parser.process(app);

    Theme theme;
    qmlRegisterSingletonInstance<Theme>(
        "TDEMoonlight.Settings", 1, 0, "Theme", &theme);

    WallpaperClient wallpaper;
    qmlRegisterSingletonInstance<WallpaperClient>(
        "TDEMoonlight.Settings", 1, 0, "WallpaperClient", &wallpaper);

#ifdef TDE_BLUR_ENABLED
    BackgroundEffectManager backgroundEffectManager;
    BackgroundEffectCompositor backgroundEffectCompositor;
#endif

    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("requestedPage"), parser.value(pageOption)}
    });
    engine.loadFromModule("TDEMoonlight.Settings", "SettingsWindow");

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

#ifdef TDE_BLUR_ENABLED
    // See about-tde/main.cpp's equivalent block for the full reasoning
    // -- same ordinary-xdg_toplevel timing (no layer-shell constraint),
    // same mechanism. Also reconnects to widthChanged/heightChanged
    // (unlike topbar/dock's use of this same function, which never
    // resize after initial layer-shell setup) -- this window gets
    // forced through a maximize-then-restore resize immediately on
    // startup (see SettingsWindow.qml's black-void workaround), and
    // without re-applying blur after that resize, the blur region
    // PanelBlur.h documents as "doesn't re-apply on resize" is left
    // sized to the window's pre-resize geometry, which otherwise shows
    // up as exactly the large flat/un-blurred translucent rectangle
    // this was fixing.
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
        // PanelBlurBinding re-applies on resize / compositor bind / re-show.
        applyPanelBlur(window, &backgroundEffectManager, &backgroundEffectCompositor,
                       theme.cornerRadius());
    }
#endif

    return app.exec();
}
