#include <QFont>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>

#include "IconThemeProvider.h"
#include "TerminalItem.h"
#include "Theme.h"
#include "TAppWindow.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("tterminal"));
    app.setOrganizationName(QStringLiteral("tDE"));
    app.setDesktopFileName(QStringLiteral("tterminal"));
    app.setFont(QFont(QStringLiteral("Inter")));

    Theme theme;
    qmlRegisterSingletonInstance<Theme>("TDEMoonlight.Terminal", 1, 0, "Theme", &theme);
    qmlRegisterType<TerminalItem>("TDEMoonlight.Terminal", 1, 0, "Terminal");

#ifdef TDE_BLUR_ENABLED
    TechBlurManager blurManager;
    TechBlurCompositor blurCompositor;
#endif

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("icontheme"), new IconThemeProvider());
    engine.loadFromModule("TDEMoonlight.Terminal", "TerminalWindow");
    if (engine.rootObjects().isEmpty())
        return -1;
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
#ifdef TDE_BLUR_ENABLED
        configureTAppWindow(window, &blurManager, &blurCompositor, theme.cornerRadius());
#else
        configureTAppWindow(window, theme.cornerRadius());
#endif
    }
    return app.exec();
}
