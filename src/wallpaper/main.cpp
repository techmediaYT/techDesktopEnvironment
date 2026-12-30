#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QScreen>

#include <QQmlEngine>
#include <QQmlContext>
#include <QDebug>

#include <LayerShellQt/Window>

#include "WallpaperClient.h"
#include "Theme.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("tde-moonlight-wallpaper"));
    app.setOrganizationName(QStringLiteral("tDE"));

    // Wallpaper choice comes from tde-daemon over D-Bus (changed in
    // tSettings -> Appearance); see WallpaperClient.h.
    WallpaperClient wallpaper;
    Theme theme;
    QQmlApplicationEngine engine;
    // A context property is deliberately used here instead of relying on
    // generated qmldir/plugin singleton metadata. This executable embeds its
    // own QML module, and the object must be visible in both build/install runs.
    engine.rootContext()->setContextProperty(QStringLiteral("WallpaperClient"), &wallpaper);
    engine.rootContext()->setContextProperty(QStringLiteral("Theme"), &theme);

    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreated,
        &app,
        [&](QObject *object, const QUrl &) {
            auto *window = qobject_cast<QQuickWindow *>(object);
            if (!window) {
                qCritical() << "tde-wallpaper: QML root is not a QQuickWindow; "
                               "WallpaperSurface.qml must have a Window root";
                return;
            }

            QScreen *screen = window->screen();
            if (!screen) {
                screen = QGuiApplication::primaryScreen();
                if (screen) {
                    window->setScreen(screen);
                }
            }
            if (screen) {
                window->setGeometry(screen->geometry());
            }

            window->setFlags(Qt::FramelessWindowHint);
            window->setColor(Qt::transparent);

            // LayerShellQt::Window::get() requires an existing native
            // QWindow handle. The topbar and dock already call create()
            // before get(); wallpaper used to do the reverse, silently
            // leaving it as an ordinary xdg_toplevel rather than BACKGROUND.
            window->create();
            auto *layerWindow = LayerShellQt::Window::get(window);
            if (!layerWindow) {
                qCritical() << "tde-wallpaper: LayerShellQt could not attach "
                               "to the Wayland window (check QT_QPA_PLATFORM=wayland)";
                return;
            }

            layerWindow->setLayer(LayerShellQt::Window::LayerBackground);
            layerWindow->setAnchors(
                LayerShellQt::Window::Anchors(
                    LayerShellQt::Window::AnchorTop |
                    LayerShellQt::Window::AnchorBottom |
                    LayerShellQt::Window::AnchorLeft |
                    LayerShellQt::Window::AnchorRight));
            // -1 tells layer-shell to size and position wallpaper against
            // the full output, ignoring exclusive zones reserved by the
            // topbar and dock. Zone 0 still uses the reduced usable area,
            // which caused the wallpaper to stop at the panel edges.
            layerWindow->setExclusiveZone(-1);
            layerWindow->setScope(QStringLiteral("tde-moonlight-wallpaper"));
            layerWindow->setKeyboardInteractivity(
                LayerShellQt::Window::KeyboardInteractivityNone);

            window->show();
            qInfo() << "tde-wallpaper: showing fullscreen background layer"
                    << window->geometry();
        },
        Qt::QueuedConnection);

    engine.loadFromModule("TDEMoonlight.Wallpaper", "WallpaperSurface");

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}
