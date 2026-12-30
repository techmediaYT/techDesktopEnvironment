#include <QCoreApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QHash>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <QVersionNumber>

namespace {
QTextStream out(stdout), err(stderr);
const QString version = QStringLiteral("0.1.0");

void help()
{
    out << "techconfig " << version << " — tDE management utility\n\n"
        << "Usage: techconfig <command> [arguments] [options]\n\n"
        << "Commands:\n"
        << "  launch <component>       Launch a tDE component or utility\n"
        << "  set <key> <value>         Set a tDE preference\n"
        << "  get [key]                 Read preferences\n"
        << "  reset [key]               Reset preferences to defaults\n"
        << "  theme [dark|light|system] Manage the appearance theme\n"
        << "  wallpaper [name]          Show wallpaper status (selection UI remains in tSettings)\n"
        << "  components                List known tDE components and availability\n"
        << "  session                   Show the current desktop session\n"
        << "  diagnostics               Inspect the local tDE environment\n"
        << "  update <component> [-g| -a] [official]  Update a component (backend not configured)\n"
        << "  reinstall [component]     Reinstall a component, or tOS if omitted\n"
        << "  version                   Show version\n"
        << "  help                      Show this help\n\n"
        << "Options:\n"
        << "  -g, --git                 Select the official Git source\n"
        << "  -a, --apt                 Select the official APT source\n"
        << "  -y, --yes, --assume-yes   Skip interactive confirmations\n"
        << "  -h, --help                Show this help\n";
}

QString configPath()
{
    QSettings s(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
    return s.fileName();
}

bool knownKey(const QString &key)
{
    static const QStringList keys = {
        "appearance/theme", "appearance/accent", "appearance/blurEnabled",
        "seasonal/enabled", "seasonal/theme"
    };
    return keys.contains(key);
}

int setValue(const QString &key, const QString &value)
{
    if (!knownKey(key)) {
        err << "Unknown preference: " << key << "\nKnown keys: appearance/theme, appearance/accent, "
            << "appearance/blurEnabled, seasonal/enabled, seasonal/theme\n";
        return 2;
    }
    if (key == "appearance/theme" && value != "dark" && value != "light" && value != "system") {
        err << "Theme must be dark, light, or system.\n"; return 2;
    }
    if ((key == "appearance/blurEnabled" || key == "seasonal/enabled") &&
        value != "true" && value != "false" && value != "1" && value != "0") {
        err << key << " must be true or false.\n"; return 2;
    }
    if (key == "seasonal/theme" &&
        value != "new-year" && value != "christmas" && value != "tde-anniversary" && value != "tos-release") {
        err << "Seasonal theme must be new-year, christmas, tde-anniversary, or tos-release.\n"; return 2;
    }
    if (key == "appearance/accent" && !QRegularExpression(QStringLiteral("^#[0-9A-Fa-f]{6}$")).match(value).hasMatch()) {
        err << "Accent must be a valid Qt color, e.g. #D85BD5.\n"; return 2;
    }
    QSettings s(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
    QVariant v = value;
    if (key == "appearance/blurEnabled" || key == "seasonal/enabled")
        v = (value == "true" || value == "1");
    s.setValue(key, v);
    s.sync();
    if (s.status() != QSettings::NoError) { err << "Could not write " << s.fileName() << "\n"; return 1; }
    out << key << " = " << value << "\n";
    return 0;
}

int launch(const QString &name)
{
    static const QHash<QString, QString> apps = {
        {"settings", "tsettings"}, {"tsettings", "tsettings"},
        {"about", "about-tde"}, {"about-tde", "about-tde"},
        {"clock", "tclock"}, {"tclock", "tclock"},
        {"files", "tfiles"}, {"tfiles", "tfiles"},
        {"terminal", "tterminal"}, {"tterminal", "tterminal"},
        {"dock", "tde-dock"}, {"topbar", "tde-topbar"},
        {"wallpaper", "tde-wallpaper"}, {"compositor", "techCompositor"}
    };
    if (!apps.contains(name)) {
        err << "Unknown launch target: " << name << "\n";
        err << "Available: settings, about, clock, files, terminal, dock, topbar, wallpaper, compositor\n";
        return 2;
    }
    const QString program = QStandardPaths::findExecutable(apps.value(name));
    if (program.isEmpty()) { err << apps.value(name) << " is not installed or not in PATH.\n"; return 1; }
    if (!QProcess::startDetached(program, {})) { err << "Failed to launch " << program << "\n"; return 1; }
    out << "Launched " << apps.value(name) << ".\n";
    return 0;
}

int listComponents()
{
    const QStringList names = {"techCompositor", "techdm", "tde-daemon", "tde-dock",
        "tde-topbar", "tde-wallpaper", "tsettings", "about-tde", "tclock", "tfiles", "tterminal"};
    for (const QString &name : names)
        out << (QStandardPaths::findExecutable(name).isEmpty() ? "[missing] " : "[installed] ") << name << "\n";
    return 0;
}

int diagnostics()
{
    out << "tDE diagnostics\n"
        << "Version: " << version << "\n"
        << "Session: " << qEnvironmentVariable("XDG_SESSION_TYPE", "unknown") << "\n"
        << "Desktop: " << qEnvironmentVariable("XDG_CURRENT_DESKTOP", "unknown") << "\n"
        << "Wayland display: " << qEnvironmentVariable("WAYLAND_DISPLAY", "not set") << "\n"
        << "Display: " << qEnvironmentVariable("DISPLAY", "not set") << "\n"
        << "Config: " << configPath() << "\n"
        << "Config exists: " << (QFileInfo::exists(configPath()) ? "yes" : "no") << "\n";
    listComponents();
    return 0;
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName("techconfig");
    QCoreApplication::setOrganizationName("tDE");
    const QStringList args = app.arguments();
    if (args.size() < 2 || args[1] == "help" || args[1] == "--help" || args[1] == "-h") {
        help(); return 0;
    }
    const QString command = args[1];
    QStringList positional;
    bool yes = false, git = false, apt = false;
    for (int i = 2; i < args.size(); ++i) {
        const QString a = args[i];
        if (a == "-y" || a == "--yes" || a == "--assume-yes") yes = true;
        else if (a == "-g" || a == "--git") git = true;
        else if (a == "-a" || a == "--apt") apt = true;
        else if (a == "--help" || a == "-h") { help(); return 0; }
        else positional << a;
    }

    if (command == "version") { out << "techconfig " << version << "\n"; return 0; }
    if (command == "launch") return positional.size() == 1 ? launch(positional[0]) : (err << "Usage: techconfig launch <component>\n", 2);
    if (command == "components") return listComponents();
    if (command == "diagnostics") return diagnostics();
    if (command == "session") {
        out << "Session type: " << qEnvironmentVariable("XDG_SESSION_TYPE", "unknown") << "\n"
            << "Desktop: " << qEnvironmentVariable("XDG_CURRENT_DESKTOP", "unknown") << "\n"
            << "Wayland: " << qEnvironmentVariable("WAYLAND_DISPLAY", "not set") << "\n";
        return 0;
    }
    if (command == "get") {
        QSettings s("tDE", "Moonlight");
        if (positional.isEmpty()) {
            for (const QString &key : s.allKeys()) out << key << " = " << s.value(key).toString() << "\n";
            if (s.allKeys().isEmpty()) out << "No preferences have been saved yet.\n";
            return 0;
        }
        if (!knownKey(positional[0])) { err << "Unknown preference: " << positional[0] << "\n"; return 2; }
        out << positional[0] << " = " << s.value(positional[0]).toString() << "\n"; return 0;
    }
    if (command == "set") return positional.size() == 2 ? setValue(positional[0], positional[1]) : (err << "Usage: techconfig set <key> <value>\n", 2);
    if (command == "theme") {
        if (positional.isEmpty()) { QSettings s("tDE", "Moonlight"); out << s.value("appearance/theme", "dark").toString() << "\n"; return 0; }
        return positional.size() == 1 ? setValue("appearance/theme", positional[0]) : 2;
    }
    if (command == "reset") {
        QSettings s("tDE", "Moonlight");
        if (positional.isEmpty()) {
            if (!yes) { err << "Reset all tDE preferences? Re-run with --yes to confirm.\n"; return 3; }
            s.clear(); s.sync(); out << "All tDE preferences reset.\n"; return 0;
        }
        if (!knownKey(positional[0])) { err << "Unknown preference: " << positional[0] << "\n"; return 2; }
        s.remove(positional[0]); s.sync(); out << "Reset " << positional[0] << ".\n"; return 0;
    }
    if (command == "wallpaper") {
        err << "Wallpaper changes are currently managed by tSettings; open it with: techconfig launch settings\n";
        return 4;
    }
    if (command == "update") {
        if (positional.size() != 1 || (git && apt)) { err << "Usage: techconfig update <component> [-g|--git | -a|--apt] [official]\n"; return 2; }
        err << "Update backend for " << positional[0] << " is not configured yet. "
            << (apt ? "APT" : "official Git") << " source selected; no changes were made.\n";
        return 4;
    }
    if (command == "reinstall") {
        if (git || apt || positional.size() > 1) { err << "Usage: techconfig reinstall [component] [-y|--yes|--assume-yes]\n"; return 2; }
        const bool full = positional.isEmpty();
        if (full && !yes) {
            err << "DANGER: full tOS reinstall will erase and rebuild the / (root) partition. "
                << "The installer backend is not configured; no changes were made.\n";
            return 4;
        }
        err << (full ? "Full tOS reinstall" : "Component reinstall for " + positional[0])
            << " is not configured on this system. No files or partitions were changed.\n";
        return 4;
    }
    err << "Unknown command: " << command << "\nRun 'techconfig help' for usage.\n";
    return 2;
}
