#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QCommandLineParser>
#include <QCommandLineOption>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QIcon>
#include <QFont>
#include <QPalette>

#include "Theme.h"
#include "TAppWindow.h"
#include "IconThemeProvider.h"
#include "DesktopPreferences.h"
#include "WallpaperClient.h"
#include "NetworkStatusModel.h"
#include "BluetoothStatusModel.h"
#include "VolumeModel.h"
#include "PowerManager.h"
#include "BatteryMonitor.h"
#include "DisplaySettingsModel.h"
#include "AccountsModel.h"
#include "ScreenSharingModel.h"
#include "SystemInfo.h"
#ifdef TDE_BLUR_ENABLED
#include "PanelBlur.h"
#endif

// tSettings -- native Qt Quick settings application. Appearance preferences
// are persisted through QSettings; wallpaper selection is handled by the
// desktop daemon over D-Bus. Hardware/session controls are progressively
// connected to their respective Linux services.
int main(int argc, char *argv[])
{
    // Use palette-driven Basic controls rather than inheriting the host
    // desktop's light native style. tSettings draws its own dark surfaces,
    // so mixed host styling produced bright white control rectangles.
    qputenv("QT_QUICK_CONTROLS_STYLE", QByteArrayLiteral("Basic"));
    QGuiApplication app(argc, argv);
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(QStringLiteral("#292833")));
    palette.setColor(QPalette::WindowText, QColor(QStringLiteral("#f4f1fa")));
    palette.setColor(QPalette::Base, QColor(QStringLiteral("#302f3a")));
    palette.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#393744")));
    palette.setColor(QPalette::Text, QColor(QStringLiteral("#f4f1fa")));
    palette.setColor(QPalette::Button, QColor(QStringLiteral("#393744")));
    palette.setColor(QPalette::ButtonText, QColor(QStringLiteral("#f4f1fa")));
    palette.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#aaa5b7")));
    palette.setColor(QPalette::Highlight, QColor(QStringLiteral("#d85bd5")));
    palette.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#ffffff")));
    palette.setColor(QPalette::Mid, QColor(QStringLiteral("#565363")));
    palette.setColor(QPalette::Dark, QColor(QStringLiteral("#1c1b23")));
    palette.setColor(QPalette::Light, QColor(QStringLiteral("#514b5d")));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(QStringLiteral("#777381")));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(QStringLiteral("#777381")));
    app.setPalette(palette);
    app.setFont(QFont(QStringLiteral("Inter")));
    app.setApplicationName(QStringLiteral("tsettings"));
    app.setOrganizationName(QStringLiteral("tDE"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("tDE Moonlight system settings"));
    parser.addHelpOption();
    QCommandLineOption pageOption(
        QStringLiteral("page"),
        QStringLiteral("Open directly to a specific settings page."),
        QStringLiteral("page"));
    parser.addOption(pageOption);
    parser.process(app);

    Theme theme;
    auto updateIcon = [&app, &theme] {
        app.setWindowIcon(QIcon(QPixmap::fromImage(
            MoonlightIcons::render(QStringLiteral("tsettings"), theme.accentColor(), 256))));
    };
    updateIcon();
    QObject::connect(&theme, &Theme::appearanceChanged, &app, updateIcon);
    DesktopPreferences desktopPreferences;
    qmlRegisterSingletonInstance<Theme>(
        "TDEMoonlight.Settings", 1, 0, "Theme", &theme);
    qmlRegisterSingletonInstance<DesktopPreferences>("TDEMoonlight.Settings", 1, 0, "DesktopPreferences", &desktopPreferences);

    WallpaperClient wallpaper;
    qmlRegisterSingletonInstance<WallpaperClient>(
        "TDEMoonlight.Settings", 1, 0, "WallpaperClient", &wallpaper);

    SystemInfo systemInfo;
    qmlRegisterSingletonInstance<SystemInfo>("TDEMoonlight.Settings", 1, 0, "SystemInfo", &systemInfo);

    NetworkStatusModel networkStatus;
    qmlRegisterSingletonInstance<NetworkStatusModel>("TDEMoonlight.Settings", 1, 0, "NetworkStatus", &networkStatus);
    BluetoothStatusModel bluetoothStatus;
    qmlRegisterSingletonInstance<BluetoothStatusModel>("TDEMoonlight.Settings", 1, 0, "BluetoothStatus", &bluetoothStatus);
    VolumeModel volume;
    qmlRegisterSingletonInstance<VolumeModel>("TDEMoonlight.Settings", 1, 0, "Volume", &volume);
    PowerManager powerManager;
    qmlRegisterSingletonInstance<PowerManager>("TDEMoonlight.Settings", 1, 0, "PowerManager", &powerManager);
    BatteryMonitor batteryMonitor;
    qmlRegisterSingletonInstance<BatteryMonitor>("TDEMoonlight.Settings", 1, 0, "BatteryMonitor", &batteryMonitor);
    DisplaySettingsModel displaySettings;
    qmlRegisterSingletonInstance<DisplaySettingsModel>("TDEMoonlight.Settings", 1, 0, "DisplaySettings", &displaySettings);
    AccountsModel accounts;
    qmlRegisterSingletonInstance<AccountsModel>("TDEMoonlight.Settings", 1, 0, "Accounts", &accounts);
    ScreenSharingModel screenSharing;
    qmlRegisterSingletonInstance<ScreenSharingModel>("TDEMoonlight.Settings", 1, 0, "ScreenSharing", &screenSharing);

#ifdef TDE_BLUR_ENABLED
    TechBlurManager backgroundEffectManager;
    TechBlurCompositor backgroundEffectCompositor;
#endif

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("icontheme"), new IconThemeProvider());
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
        configureTAppWindow(window, &backgroundEffectManager, &backgroundEffectCompositor,
                            theme.cornerRadius());
    }
#else
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
        configureTAppWindow(window, theme.cornerRadius());
#endif

    return app.exec();
}
