#include <QCoreApplication>
#include <QDBusInterface>
#include <QDBusReply>
#include <QTemporaryDir>
#include <QThread>
#include <unistd.h>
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


bool runStep(const QString &label, const QString &program, const QStringList &arguments,
             const QString &workingDirectory = QString())
{
    out << "\n" << label << "\n";
    out.flush();
    QProcess process;
    process.setProgram(program);
    process.setArguments(arguments);
    if (!workingDirectory.isEmpty()) process.setWorkingDirectory(workingDirectory);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start();
    if (!process.waitForStarted(10000)) {
        err << "Could not start " << program << ": " << process.errorString() << "\n";
        return false;
    }
    const QStringList frames = {"|", "/", "-", "\\"};
    int frame = 0;
    while (process.state() != QProcess::NotRunning) {
        process.waitForReadyRead(180);
        const QByteArray bytes = process.readAll();
        if (!bytes.isEmpty()) {
            out << QString::fromLocal8Bit(bytes);
            out.flush();
        } else {
            out << "\r  " << frames[frame++ % frames.size()] << " Working...";
            out.flush();
        }
    }
    const QByteArray tail = process.readAll();
    if (!tail.isEmpty()) out << QString::fromLocal8Bit(tail);
    out << "\r";
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        err << label << " failed (exit code " << process.exitCode()
            << "). The existing installed desktop was not deliberately removed.\n";
        return false;
    }
    out << label << " completed.\n";
    return true;
}

bool officialSourceUpdate()
{
    if (geteuid() != 0) {
        err << "Updating installs system files. Run this command with sudo.\n";
        return false;
    }
    if (QStandardPaths::findExecutable("git").isEmpty() ||
        QStandardPaths::findExecutable("cmake").isEmpty()) {
        err << "The update requires git and cmake. Install them before retrying.\n";
        return false;
    }
    QTemporaryDir stage(QDir::tempPath() + QStringLiteral("/techconfig-update-XXXXXX"));
    if (!stage.isValid()) {
        err << "Could not create a temporary update workspace. No changes were made.\n";
        return false;
    }
    const QString source = stage.path() + QStringLiteral("/source");
    const QString build = stage.path() + QStringLiteral("/build");
    out << "\ntechDE is updating. Do not shut off your computer.\n"
        << "Using a fresh temporary source/build workspace. Your existing build directory will not be deleted.\n";
    out.flush();
    if (!runStep("Fetching official tDE source...", "git",
                 {"clone", "--depth", "1", "--single-branch",
                  "https://github.com/techmediaYT/techdesktopenvironment.git", source}))
        return false;
    if (!runStep("Configuring the update...", "cmake",
                 {"-S", source, "-B", build, "-DCMAKE_BUILD_TYPE=Release",
                  "-DCMAKE_INSTALL_PREFIX=/usr/local"}))
        return false;
    if (!runStep("Building tDE...", "cmake",
                 {"--build", build, "--parallel",
                  QString::number(qMax(1, QThread::idealThreadCount()))}))
        return false;
    if (!runStep("Installing the verified build...", "cmake", {"--install", build}))
        return false;
    out << "\nUpdate complete. Log out and back in if the current session still has old processes loaded.\n";
    return true;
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
    if (args[1] == "-g" || args[1] == "--gui") {
        const QString gui = QStandardPaths::findExecutable(QStringLiteral("techconfig-gui"));
        if (gui.isEmpty()) { err << "The techconfig GUI is not installed. Rebuild and install tDE first.\\n"; return 1; }
        if (!QProcess::startDetached(gui, {})) { err << "Could not launch techconfig GUI.\\n"; return 1; }
        return 0;
    }
    const QString command = args[1];
    QStringList positional;
    bool yes = false, git = false, apt = false, dnf = false;
    for (int i = 2; i < args.size(); ++i) {
        const QString a = args[i];
        if (a == "-y" || a == "--yes" || a == "--assume-yes") yes = true;
        else if (a == "-g" || a == "--git") git = true;
        else if (a == "-a" || a == "--apt") apt = true;
        else if (a == "-d" || a == "--dnf") dnf = true;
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
        QDBusInterface daemon(QStringLiteral("org.tde.Moonlight.Daemon"),
                              QStringLiteral("/org/tde/Moonlight/Daemon"),
                              QStringLiteral("org.tde.Moonlight.Daemon"),
                              QDBusConnection::sessionBus());
        if (!daemon.isValid()) {
            err << "The tDE session daemon is not available. Start a tDE session before changing wallpaper.\n";
            return 1;
        }
        if (positional.isEmpty()) {
            const QDBusReply<QString> current = daemon.call(QStringLiteral("getWallpaper"));
            if (!current.isValid()) { err << "Could not read wallpaper: " << current.error().message() << "\n"; return 1; }
            out << "Current wallpaper: " << current.value() << "\n"
                << "Available built-ins: moonlight, dusk, aurora\n";
            return 0;
        }
        const QString choice = positional[0];
        const QStringList builtins = {"moonlight", "dusk", "aurora"};
        if (positional.size() != 1 ||
            (!builtins.contains(choice) &&
             !(QDir::isAbsolutePath(choice) && QFileInfo(choice).isFile() &&
               QFileInfo(choice).isReadable() &&
               QStringList{"jpg", "jpeg", "png", "webp", "svg"}.contains(QFileInfo(choice).suffix().toLower())))) {
            err << "Usage: techconfig wallpaper [moonlight|dusk|aurora|/absolute/path/to/image]\n";
            return 2;
        }
        const QDBusMessage changed = daemon.call(QStringLiteral("setWallpaper"), choice);
        if (changed.type() == QDBusMessage::ErrorMessage) { err << "Could not change wallpaper: " << changed.errorMessage() << "\n"; return 1; }
        out << "Wallpaper set to " << choice << ".\n";
        return 0;
    }
    if (command == "update") {
        if (positional.size() != 2 || int(git) + int(apt) + int(dnf) > 1 ||
            (positional[1] != "official" && positional[1] != "git" && positional[1] != "apt" && positional[1] != "dnf")) {
            err << "Usage: techconfig update <component> -g official\n"
                << "       techconfig update <component> -a official\n";
            return 2;
        }
        const QString component = positional[0];
        static const QStringList supported = {"techDE", "techCompositor", "techDM",
            "tde-daemon", "tde-dock", "tde-topbar", "tde-wallpaper", "tsettings",
            "about-tde", "tclock", "tfiles", "tterminal"};
        if (!supported.contains(component)) { err << "Unknown tDE component: " << component << "\n"; return 2; }
        if (dnf || positional[1] == "dnf") {
            err << "The official DNF repository and package mapping are not published yet. "
                << "No packages were changed. Once tDE is published to a DNF repository, "
                << "this option will use dnf to update the selected package.\\n";
            return 4;
        }
        if (apt || positional[1] == "apt") {
            err << "The official APT package mapping/repository is not published in this source tree. "
                << "Refusing to guess a package name; no changes were made. Use -g official.\n";
            return 4;
        }
        if (!git) { err << "Select the official Git source with -g official.\n"; return 2; }
        if (component != "techDE")
            out << "Note: the current CMake install graph is shared. This safely rebuilds and installs "
                << "the complete tDE set, not just " << component << ".\n";
        return officialSourceUpdate() ? 0 : 1;
    }
    if (command == "reinstall") {
        if (git || apt || dnf || positional.size() > 1) { err << "Usage: techconfig reinstall [component] [-y|--yes|--assume-yes]\n"; return 2; }
        if (positional.isEmpty()) {
            err << "DANGER: full tOS reinstall requires the tOS recovery/partition installer, "
                << "which is not integrated here. No partitions or files were changed.\n";
            return 4;
        }
        if (positional[0] != "techDE") {
            err << "Component-only reinstall is not safe yet: CMake does not define isolated install components. "
                << "No files were changed. Use 'sudo techconfig reinstall techDE' for the complete tDE set.\n";
            return 4;
        }
        if (!yes) {
            err << "This rebuilds and reinstalls the complete tDE set from official Git. "
                << "Run again with --yes to confirm.\n";
            return 3;
        }
        return officialSourceUpdate() ? 0 : 1;
    }
    err << "Unknown command: " << command << "\nRun 'techconfig help' for usage.\n";
    return 2;
}
