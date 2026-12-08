#pragma once

#include <QObject>
#include <QColor>
#include <QSettings>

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
    Q_PROPERTY(QColor accentColor READ accentColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor surfaceColor READ surfaceColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor textColor READ textColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor mutedTextColor READ mutedTextColor NOTIFY appearanceChanged)

public:
    explicit Theme(QObject *parent = nullptr) : QObject(parent) {
        QSettings s(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        m_theme = s.value("appearance/theme", "dark").toString();
        m_accent = s.value("appearance/accent", "magenta").toString();
    }
    qreal cornerRadius() const { return 9.0; }
    QString themeName() const { return m_theme; }
    QString accentName() const { return m_accent; }
    QColor accentColor() const {
        if (m_accent == "violet") return QColor("#9270ff");
        if (m_accent == "blue") return QColor("#579cff");
        if (m_accent == "teal") return QColor("#42cdb7");
        if (m_accent == "rose") return QColor("#f078a8");
        return QColor("#d85bd5");
    }
    QColor surfaceColor() const { return m_theme == "light" ? QColor("#f2f1f6") : QColor("#202026"); }
    QColor textColor() const { return m_theme == "light" ? QColor("#202027") : QColor("#ffffff"); }
    QColor mutedTextColor() const { return m_theme == "light" ? QColor("#686875") : QColor("#aaaab5"); }
    Q_INVOKABLE void setTheme(const QString &v) {
        if (v != "dark" && v != "light" && v != "system") return;
        if (m_theme == v) return; m_theme = v; QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue("appearance/theme", m_theme); emit appearanceChanged();
    }
    Q_INVOKABLE void setAccent(const QString &v) {
        if (v != "magenta" && v != "violet" && v != "blue" && v != "teal" && v != "rose") return;
        if (m_accent == v) return; m_accent = v; QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight")).setValue("appearance/accent", m_accent); emit appearanceChanged();
    }
signals:
    void appearanceChanged();
private:
    QString m_theme = "dark";
    QString m_accent = "magenta";
};
