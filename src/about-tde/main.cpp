#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QIcon>

#include "Theme.h"
#include "TAppWindow.h"
#ifdef TDE_BLUR_ENABLED
#include "PanelBlur.h"
#endif

// About tDE -- matches tDE-Moonlight-Interface-AppBar.png (gradient
// body, "techDesktopEnvironment" / "Developed by tCorporation", with
// the standard tDE titlebar from qml/decoration/TitleBar.qml on top).
//
// Version/build strings come from real CMake-injected compile
// definitions (see CMakeLists.txt's about-tde target below), not
// hardcoded placeholder text -- TDE_VERSION_STRING is
// PROJECT_VERSION (currently 0.1.0), and TDE_BUILD_INFO is a short git
// commit hash captured at configure time when the source tree is a git
// checkout, or "unknown (not a git checkout)" otherwise, so this never
// silently claims a build identity it doesn't actually have.
int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("about-tde"));
    app.setOrganizationName(QStringLiteral("tDE"));
    // The real application/window-manager icon -- distinct from
    // TitleBar's own iconSource (AboutWindow.qml), which is just the
    // small swatch drawn inside the titlebar itself. QML's Window type
    // has no "icon" property of its own (confirmed: QIcon was never
    // exposed as a QtQuick type), so this is the documented way to set
    // it, from C++, before the window is created.
    app.setWindowIcon(QIcon(QStringLiteral("qrc:/qt/qml/TDEMoonlight/About/assets/icons/about-tde.png")));

    Theme theme;
    qmlRegisterSingletonInstance<Theme>(
        "TDEMoonlight.About", 1, 0, "Theme", &theme);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(
        QStringLiteral("tdeVersionString"), QStringLiteral(TDE_VERSION_STRING));
    engine.rootContext()->setContextProperty(
        QStringLiteral("tdeBuildInfo"), QStringLiteral(TDE_BUILD_INFO));

#ifdef TDE_BLUR_ENABLED
    // Lives for the duration of main() -- applyPanelBlur stores a
    // pointer to these, same lifetime requirement as topbar/dock's own
    // use of this same mechanism.
    TechBlurManager backgroundEffectManager;
    TechBlurCompositor backgroundEffectCompositor;
#endif

    engine.loadFromModule("TDEMoonlight.About", "AboutWindow");

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

#ifdef TDE_BLUR_ENABLED
    // Unlike topbar/dock (layer-shell surfaces, where blur has to be
    // requested from inside the QQmlApplicationEngine::objectCreated
    // callback before the surface's first commit), this is an ordinary
    // xdg_toplevel window -- there's no equivalent timing constraint,
    // so applying blur any time after the window exists is fine. Real
    // acrylic/translucency also needs the window's own background
    // color to carry real alpha (see AboutWindow.qml's color property)
    // -- the compositor blurring what's behind a fully opaque surface
    // would have no visible effect at all.
    //
    // Also reconnects to widthChanged/heightChanged -- see
    // tsettings/main.cpp's equivalent comment for why: this window gets
    // forced through a maximize-then-restore resize on startup (the
    // black-void workaround in AboutWindow.qml), and PanelBlur.h's blur
    // region doesn't re-apply on resize on its own, so without this the
    // blur stays sized to stale pre-resize geometry.
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
        // PanelBlurBinding re-applies on resize / compositor bind / re-show.
        configureTAppWindow(window, &backgroundEffectManager, &backgroundEffectCompositor,
                            theme.cornerRadius());
    }
#else
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
        configureTAppWindow(window, theme.cornerRadius());
#endif

    return app.exec();
}
