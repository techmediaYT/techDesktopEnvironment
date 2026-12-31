#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QScreen>
#include <QFont>
#include <QIcon>
#include <QDBusConnection>
#include <QDebug>

#include <LayerShellQt/Window>

#include "Theme.h"
#include "DesktopPreferences.h"
#include "AppModel.h"
#include "IconThemeProvider.h"
#include "DockController.h"
#include "LayerShellHelper.h"
#ifdef TDE_BLUR_ENABLED
#include "PanelBlur.h"
#endif
#ifdef TDE_TOPLEVEL_TRACKING_ENABLED
#include "ToplevelTracker.h"
#endif

// Horizontal dock height and bottom exclusive zone.
constexpr int kDockHeight = 96;

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("tde-moonlight-dock"));
    app.setOrganizationName(QStringLiteral("tDE"));

    QFont applicationFont(QStringLiteral("Inter"));
    applicationFont.setStyleHint(QFont::SansSerif);
    app.setFont(applicationFont);
    QIcon::setThemeName(QStringLiteral("Adwaita"));

    Theme theme;
    DesktopPreferences desktopPreferences;
    AppModel appModel;
    AppLauncherModel appLauncherModel(&appModel);
    DockController dockController;
#ifdef TDE_TOPLEVEL_TRACKING_ENABLED
    // See ToplevelTracker.h -- real running-window tracking under
    // KWin/Plasma specifically; stays permanently inactive (active()
    // false) on any other compositor, in which case AppModel's
    // isAppRunning() silently falls back to its prior launched-by-us-
    // only heuristic.
    ToplevelTracker toplevelTracker;
    appModel.setToplevelTracker(&toplevelTracker);
#endif
#ifdef TDE_BLUR_ENABLED
    TechBlurManager backgroundEffectManager;
    TechBlurCompositor backgroundEffectCompositor;
    LayerShellHelper layerShellHelper(&backgroundEffectManager, &backgroundEffectCompositor);
#else
    LayerShellHelper layerShellHelper;
#endif

    // Exposes DockController::toggleAppMenu() over D-Bus so a compositor
    // keybinding (or later, the GlobalShortcuts portal) can open the app
    // menu without the dock needing keyboard focus. See DockController.h
    // for why this can't just be a QML Shortcut item, and the project
    // README/chat history for the actual Sway `bindsym` line to use.
    // Registration failing (e.g. no session bus, or another instance of
    // tde-dock already running) isn't fatal -- the app menu still opens
    // fine from the grid-icon button either way.
    if (!QDBusConnection::sessionBus().registerService(QStringLiteral("org.tde.Moonlight.Dock"))) {
        qWarning() << "tde-dock: could not claim D-Bus service org.tde.Moonlight.Dock"
                   << "(Super+A binding via dbus-send won't work; is another instance running?)";
    } else if (!QDBusConnection::sessionBus().registerObject(
                   QStringLiteral("/org/tde/Moonlight/Dock"),
                   &dockController,
                   QDBusConnection::ExportScriptableSlots)) {
        qWarning() << "tde-dock: could not register /org/tde/Moonlight/Dock on the session bus";
    }

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("icontheme"), new IconThemeProvider());

    qmlRegisterSingletonInstance<Theme>(
        "TDEMoonlight.Dock", 1, 0, "Theme", &theme);
    qmlRegisterSingletonInstance<DesktopPreferences>("TDEMoonlight.Dock", 1, 0, "DesktopPreferences", &desktopPreferences);
    qmlRegisterSingletonInstance<AppModel>(
        "TDEMoonlight.Dock", 1, 0, "AppSystemModel", &appModel);
    qmlRegisterSingletonInstance<AppLauncherModel>(
        "TDEMoonlight.Dock", 1, 0, "AppLauncherModel", &appLauncherModel);
    qmlRegisterSingletonInstance<DockController>(
        "TDEMoonlight.Dock", 1, 0, "DockController", &dockController);
    qmlRegisterSingletonInstance<LayerShellHelper>(
        "TDEMoonlight.Dock", 1, 0, "LayerShellHelper", &layerShellHelper);

    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreated,
        &app,
        [&](QObject *object, const QUrl &) {
            auto *window = qobject_cast<QQuickWindow *>(object);
            if (!window) {
                return;
            }

            window->create();

            if (auto *layerWindow = LayerShellQt::Window::get(window)) {
                layerWindow->setLayer(LayerShellQt::Window::LayerTop);

                // Anchor to the bottom and left: the dock remains horizontal
                // and begins at the LEFT side instead of centering on screen.
                layerWindow->setAnchors(
                    LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorLeft)
                    | LayerShellQt::Window::AnchorBottom);

                layerWindow->setExclusiveZone(desktopPreferences.dockAutoHide() ? 0 : kDockHeight);
                layerWindow->setScope(QStringLiteral("tde-moonlight-dock"));
                layerWindow->setKeyboardInteractivity(
                    LayerShellQt::Window::KeyboardInteractivityNone);
            }

            window->setHeight(kDockHeight);
            // Width is derived from the horizontal capsule in Dock.qml.

            window->show();

            // Blur is applied to the capsule from QML (LayerShellHelper.trackBlur).
        },
        Qt::QueuedConnection);

    QObject::connect(&desktopPreferences, &DesktopPreferences::changed, &app, [&desktopPreferences, &engine] {
        for (QObject *object : engine.rootObjects()) {
            auto *window = qobject_cast<QQuickWindow *>(object);
            if (!window) continue;
            if (auto *layerWindow = LayerShellQt::Window::get(window))
                layerWindow->setExclusiveZone(desktopPreferences.dockAutoHide() ? 0 : kDockHeight);
        }
    });

    engine.loadFromModule("TDEMoonlight.Dock", "Dock");

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}
