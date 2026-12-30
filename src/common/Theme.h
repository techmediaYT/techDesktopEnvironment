#pragma once

#include <QObject>
#include <QColor>
#include <QSettings>
#include <QGuiApplication>
#include <QPalette>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QTimer>
#include <QFileSystemWatcher>
#include <QFileInfo>

// Shared visual design tokens used across every surface (topbar, dock,
// app menu, control panel, power menu). A single QObject singleton
// (registered per-executable via qmlRegisterSingletonInstance, same
// pattern as BatteryMonitor/NetworkStatusModel/etc -- see each
// executable's own main.cpp) so a value like the corner radius lives in
// exactly one place instead of being copy-pasted (and drifting --
// previously 10/11/12/14/16/18/20/24/28/38/height-2 all appeared as
// separate hardcoded radii across different files) across a dozen QML
// files.
//
// This was originally a pure-QML "pragma Singleton" module
// (TDEMoonlight.Theme, built via qt_add_qml_module(... STATIC)), which
// is the more idiomatic approach for a QML-only value with no C++
// behavior -- but Qt's STATIC QML module plugins require either
// Q_IMPORT_QML_PLUGIN with an exact, version-dependent generated class
// name, or a linker-level workaround (--whole-archive), and neither
// reliably forced the plugin's static registration constructor to run
// in practice on the target system, causing "Theme is not defined" at
// runtime despite a clean build. Converting it to a plain C++ singleton
// sidesteps the whole problem: it's registered the exact same proven
// way every other singleton in this codebase already is (topbar/dock's
// own main.cpp files, which never hit this bug), no separate QML module
// or plugin involved at all.
//
// cornerRadius: per the reference screenshot (Affinity Photo/Designer's
// own "9%" corner-radius readout on the mockup's pill shapes, which in
// that tool's units comes out to ~9px for shapes at this scale) -- this
// is a flat pixel value, not a percentage of each shape's own size. A
// literal "9% of width/height" computed per-Rectangle was tried first
// and rejected: it reproduces a fully-round stadium shape on small
// elements (exactly the rounder-than-intended look this change moves
// away from) and a barely-visible corner on large cards -- neither
// matches the mockups, which show one consistent, fairly square corner
// everywhere regardless of the element's size.
//
// A handful of elements are deliberately fully round regardless of this
// token -- small status dots/indicators (a 4-8px circle reads as a dot
// either way) and the running-app indicator. Those keep their own
// radius (height/2 or a small fixed value) rather than referencing
// cornerRadius, since applying a flat 9px corner to something 5px tall
// would just clip to a rectangle, not round it.
class Theme : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal cornerRadius READ cornerRadius CONSTANT)
    Q_PROPERTY(QString themeName READ themeName NOTIFY appearanceChanged)
    Q_PROPERTY(QString accentName READ accentName NOTIFY appearanceChanged)
    Q_PROPERTY(QString accentHex READ accentHex NOTIFY appearanceChanged)
    Q_PROPERTY(QColor accentColor READ accentColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor surfaceColor READ surfaceColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor textColor READ textColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor mutedTextColor READ mutedTextColor NOTIFY appearanceChanged)
    Q_PROPERTY(bool effectiveLight READ effectiveLight NOTIFY appearanceChanged)
    Q_PROPERTY(bool blurEnabled READ blurEnabled NOTIFY appearanceChanged)
    Q_PROPERTY(bool seasonalEnabled READ seasonalEnabled NOTIFY appearanceChanged)
    Q_PROPERTY(QString seasonalTheme READ seasonalTheme NOTIFY appearanceChanged)
    Q_PROPERTY(QString seasonalName READ seasonalName NOTIFY appearanceChanged)
    Q_PROPERTY(QColor baseAccentColor READ baseAccentColor NOTIFY appearanceChanged)

public:
    explicit Theme(QObject *parent = nullptr) : QObject(parent) {
        QSettings s(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        m_theme = s.value("appearance/theme", "dark").toString();
        m_accent = normalizeAccent(s.value("appearance/accent", "#D85BD5").toString());
        if (m_accent.isEmpty()) m_accent = QStringLiteral("#D85BD5");
        m_blurEnabled = s.value(QStringLiteral("appearance/blurEnabled"), true).toBool();
        m_seasonalEnabled = s.value(QStringLiteral("seasonal/enabled"), false).toBool();
        m_seasonalTheme = normalizeSeason(s.value(QStringLiteral("seasonal/theme"), QStringLiteral("new-year")).toString());
        // Other tDE processes (tSettings) write the same QSettings file;
        // watch it instead of waking up every few seconds. The timer only
        // runs while "system" theme needs to follow the portal setting.
        const QString file = s.fileName();
        if (!QFileInfo::exists(file)) { s.setValue("appearance/theme", m_theme); s.sync(); }
        m_fileWatcher.addPath(file);
        connect(&m_fileWatcher, &QFileSystemWatcher::fileChanged, this, [this, file](const QString &) {
            // Atomic-replace saves drop the watch; re-add it.
            if (!m_fileWatcher.files().contains(file)) m_fileWatcher.addPath(file);
            refreshPreferences();
        });
        m_systemTimer.setInterval(3000);
        connect(&m_systemTimer, &QTimer::timeout, this, &Theme::refreshPreferences);
        if (m_theme == "system") m_systemTimer.start();
        if (m_theme == "system") refreshSystemAppearance();
    }
    qreal cornerRadius() const { return 9.0; }
    QString themeName() const { return m_theme; }
    QString accentName() const { return QStringLiteral("custom"); }
    QString accentHex() const { return m_accent; }
    QColor baseAccentColor() const { return QColor(m_accent); }
    QColor accentColor() const { return m_seasonalEnabled ? seasonalAccent() : QColor(m_accent); }
    bool seasonalEnabled() const { return m_seasonalEnabled; }
    QString seasonalTheme() const { return m_seasonalTheme; }
    QString seasonalName() const {
        if (m_seasonalTheme == "new-year") return QStringLiteral("New Year's");
        if (m_seasonalTheme == "christmas") return QStringLiteral("Christmas");
        if (m_seasonalTheme == "tde-anniversary") return QStringLiteral("tDE Anniversary");
        if (m_seasonalTheme == "tos-release") return QStringLiteral("tOS Release");
        return QStringLiteral("Seasonal");
    }
    bool effectiveLight() const { return m_theme == "light" || (m_theme == "system" && m_systemLight); }
    bool blurEnabled() const { return m_blurEnabled; }
    QColor surfaceColor() const {
        if (m_seasonalEnabled) {
            if (m_seasonalTheme == "new-year") return effectiveLight() ? QColor("#F0EFFB") : QColor("#20213D");
            if (m_seasonalTheme == "christmas") return effectiveLight() ? QColor("#EEF4EF") : QColor("#1D352B");
            if (m_seasonalTheme == "tde-anniversary") return effectiveLight() ? QColor("#F2ECFA") : QColor("#2A2140");
            if (m_seasonalTheme == "tos-release") return effectiveLight() ? QColor("#EAF2F8") : QColor("#1D3040");
        }
        return effectiveLight() ? QColor("#f2f1f6") : QColor("#202026");
    }
    QColor textColor() const { return effectiveLight() ? QColor("#202027") : QColor("#ffffff"); }
    QColor mutedTextColor() const { return effectiveLight() ? QColor("#686875") : QColor("#aaaab5"); }
    Q_INVOKABLE void setTheme(const QString &v) {
        if (v != "dark" && v != "light" && v != "system") return;
        if (m_theme == v) return; m_theme = v; syncTimer(); QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue("appearance/theme", m_theme); if (m_theme == "system") refreshSystemAppearance(); emit appearanceChanged();
    }
    Q_INVOKABLE void setSeasonalEnabled(bool enabled) {
        if (m_seasonalEnabled == enabled) return;
        m_seasonalEnabled = enabled;
        QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue(QStringLiteral("seasonal/enabled"), enabled);
        emit appearanceChanged();
    }
    Q_INVOKABLE void setSeasonalTheme(const QString &value) {
        const QString next = normalizeSeason(value);
        if (next == m_seasonalTheme) return;
        m_seasonalTheme = next;
        QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue(QStringLiteral("seasonal/theme"), next);
        emit appearanceChanged();
    }
    Q_INVOKABLE void setBlurEnabled(bool enabled) {
        if (m_blurEnabled == enabled) return;
        m_blurEnabled = enabled;
        QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue(QStringLiteral("appearance/blurEnabled"), enabled);
        emit appearanceChanged();
    }
    Q_INVOKABLE void setAccent(const QString &value) {
        const QString next = normalizeAccent(value);
        if (next.isEmpty() || m_accent == next) return;
        m_accent = next;
        QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue("appearance/accent", m_accent);
        emit appearanceChanged();
    }
signals:
    void appearanceChanged();
private:
    void refreshPreferences()
    {
        QSettings settings(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        const QString theme = settings.value(QStringLiteral("appearance/theme"), QStringLiteral("dark")).toString();
        const QString accent = normalizeAccent(settings.value(QStringLiteral("appearance/accent"), QStringLiteral("#D85BD5")).toString());
        const bool blurEnabled = settings.value(QStringLiteral("appearance/blurEnabled"), true).toBool();
        const bool seasonalEnabled = settings.value(QStringLiteral("seasonal/enabled"), false).toBool();
        const QString seasonalTheme = normalizeSeason(settings.value(QStringLiteral("seasonal/theme"), QStringLiteral("new-year")).toString());
        bool any = false;
        if ((theme == "dark" || theme == "light" || theme == "system") && theme != m_theme) { m_theme = theme; syncTimer(); any = true; }
        if (!accent.isEmpty() && accent != m_accent) { m_accent = accent; any = true; }
        if (blurEnabled != m_blurEnabled) { m_blurEnabled = blurEnabled; any = true; }
        if (seasonalEnabled != m_seasonalEnabled) { m_seasonalEnabled = seasonalEnabled; any = true; }
        if (seasonalTheme != m_seasonalTheme) { m_seasonalTheme = seasonalTheme; any = true; }
        if (m_theme == "system") refreshSystemAppearance();
        if (any) emit appearanceChanged();
    }

    void refreshSystemAppearance()
    {
        const bool paletteLight = QGuiApplication::palette().color(QPalette::Window).lightness() > 127;
        if (paletteLight != m_systemLight) { m_systemLight = paletteLight; emit appearanceChanged(); }
        if (m_systemReadPending) return;

        QDBusMessage message = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.portal.Desktop"),
            QStringLiteral("/org/freedesktop/portal/desktop"),
            QStringLiteral("org.freedesktop.portal.Settings"),
            QStringLiteral("Read"));
        message << QStringLiteral("org.freedesktop.appearance") << QStringLiteral("color-scheme");
        m_systemReadPending = true;
        auto *watcher = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(message, 1000), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher]() {
            QDBusPendingReply<QDBusVariant> reply = *watcher;
            if (!reply.isError()) {
                const uint scheme = reply.value().variant().toUInt();
                bool light = m_systemLight;
                if (scheme == 1) light = false;
                else if (scheme == 2) light = true;
                if (light != m_systemLight) { m_systemLight = light; emit appearanceChanged(); }
            }
            m_systemReadPending = false;
            watcher->deleteLater();
        });
    }

    static QString normalizeSeason(const QString &value)
    {
        if (value == "christmas" || value == "tde-anniversary" || value == "tos-release")
            return value;
        return QStringLiteral("new-year");
    }

    QColor seasonalAccent() const
    {
        if (m_seasonalTheme == "new-year") return QColor("#B9A1FF");
        if (m_seasonalTheme == "christmas") return QColor("#D66B78");
        if (m_seasonalTheme == "tde-anniversary") return QColor("#A98BFF");
        if (m_seasonalTheme == "tos-release") return QColor("#69B9E8");
        return QColor(m_accent);
    }

    static QString normalizeAccent(const QString &value)
    {
        const QString key = value.trimmed().toLower();
        // Migrate the original named presets without changing existing users' colours.
        if (key == "magenta") return QStringLiteral("#D85BD5");
        if (key == "violet") return QStringLiteral("#9270FF");
        if (key == "blue") return QStringLiteral("#579CFF");
        if (key == "teal") return QStringLiteral("#42CDB7");
        if (key == "rose") return QStringLiteral("#F078A8");
        const QColor parsed(value.trimmed());
        return parsed.isValid() ? parsed.name(QColor::HexRgb).toUpper() : QString();
    }

    QString m_theme = "dark";
    QString m_accent = "#D85BD5";
    bool m_blurEnabled = true;
    bool m_seasonalEnabled = false;
    QString m_seasonalTheme = "new-year";
    bool m_systemLight = false;
    bool m_systemReadPending = false;
    QTimer m_systemTimer;
    QFileSystemWatcher m_fileWatcher;
    void syncTimer() { if (m_theme == "system") m_systemTimer.start(); else m_systemTimer.stop(); }
};
