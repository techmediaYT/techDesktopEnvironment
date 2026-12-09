import QtQuick
import QtQuick.Window
import QtQuick.Layouts

// Theme is a plain C++ singleton (see src/common/Theme.h), registered
// directly into whichever module this file ends up compiled as part of
// (TopBar/Settings/About -- see each app's own main.cpp), so no
// explicit import is needed here the way a separate QML module would
// require -- same-module types are visible without one.

// Client-side titlebar (icon + title + minimize/maximize/close) for
// tDE-aware apps, matching tDE-Moonlight-Interface-AppBar.png.
//
// IMPORTANT SCOPE NOTE: this is client-side decoration (CSD) -- a
// titlebar the *app itself* draws as part of its own window content,
// the same approach GNOME/GTK apps use. It is NOT a compositor-drawn
// server-side decoration, and it cannot appear on windows belonging to
// other applications (a terminal, a browser, etc) unless that specific
// application is rewritten to include this component. There is no
// Wayland compositor anywhere in this codebase (tDE Moonlight is a set
// of layer-shell panel clients -- topbar/dock/app-menu -- that run
// under whatever compositor the user has, e.g. Sway); building a real
// compositor that could draw this titlebar over arbitrary third-party
// windows, or that could take over/replace a compositor like Sway's
// own decoration handling, is a multi-thousand-line undertaking (full
// Wayland protocol implementation, surface/buffer management, input
// routing -- typically built on wlroots or Smithay) well beyond an
// incremental addition to this project. See COMPOSITOR.md at the repo
// root for what that would actually take.
//
// What THIS component gives you now: drop it into the top of any
// QQuickWindow-based tDE app (see qml/settings/SettingsWindow.qml
// for the pattern once wired) to get the exact titlebar from the
// mockup, with working minimize/maximize/close against that window.
Rectangle {
    id: titleBar

    property alias title: titleText.text
    // Path to an icon image (usually a qrc:/qt/qml/TDEMoonlight/<App>/... URL) or an
    // icon-theme name resolvable via "image://icontheme/<name>" --
    // whichever the embedding app already has. Falls back to a plain
    // gradient swatch (matching the mockup's own icon treatment) when
    // empty, rather than showing a broken-image icon.
    property string iconSource: ""
    // Passed in by whichever window embeds this component (AboutWindow.qml,
    // SettingsWindow.qml), rather than TitleBar.qml resolving its own
    // module's Theme singleton directly. TitleBar.qml is compiled into
    // more than one executable's QML module (TDEMoonlight.About for
    // about-tde, TDEMoonlight.Settings for tsettings), so it can't
    // self-import a single fixed module URI the way every other file in
    // this codebase does to see its own module's singletons -- there
    // isn't one fixed URI to import. The 9 default here matches
    // Theme.cornerRadius's own value, so a caller that forgets to bind
    // this still gets the right look, just without picking up any
    // future change to that shared constant automatically.
    property real cornerRadius: 9
    // The window this titlebar controls. Must be set by whatever
    // embeds this component (there's no way to discover "my own
    // window" generically from inside a plain Item).
    property Window targetWindow: null

    // Titlebar backgrounds vary per app (the mockup uses a plain black/
    // dark window body) -- when the app sets a dark backgroundColor,
    // per the request, text/icons switch to white so they stay
    // readable; otherwise dark text on the assumed lighter default.
    property color backgroundColor: "#000000"
    readonly property bool isDarkBackground: {
        // Standard perceptual luminance check -- matches how
        // TopBar.qml's own isDarkBackground-driven foregroundColor
        // logic works elsewhere in this project, so a titlebar sitting
        // on a black window (like the mockup) and the shell's own
        // topbar arrive at "use white" via the same reasoning rather
        // than two different heuristics.
        const luminance = 0.299 * backgroundColor.r + 0.587 * backgroundColor.g + 0.114 * backgroundColor.b
        return luminance < 0.5
    }
    readonly property color foregroundColor: isDarkBackground ? "white" : "#1a1a1a"

    signal closeRequested()
    signal minimizeRequested()
    signal maximizeRequested()

    implicitHeight: 44
    color: "transparent"

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 10

        // App icon -- small swatch matching the mockup's rounded-
        // square gradient icon when no real icon is supplied.
        Rectangle {
            Layout.preferredWidth: 22
            Layout.preferredHeight: 22
            Layout.alignment: Qt.AlignVCenter
            radius: titleBar.cornerRadius
            visible: titleBar.iconSource.length === 0
            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop { position: 0.0; color: "#8b7fd6" }
                GradientStop { position: 1.0; color: "#5a4fc2" }
            }
        }
        Image {
            Layout.preferredWidth: 22
            Layout.preferredHeight: 22
            Layout.alignment: Qt.AlignVCenter
            visible: titleBar.iconSource.length > 0
            source: titleBar.iconSource
            sourceSize.width: 22
            sourceSize.height: 22
        }

        Text {
            id: titleText
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            color: titleBar.foregroundColor
            font.family: "Inter"
            font.pixelSize: 16
            elide: Text.ElideRight
        }

        // Window controls: minimize / maximize / close. Rebuilt as
        // three uniform button boxes (equal size, hover-highlight
        // background, centered glyph) rather than three bare,
        // mismatched-size shapes with no shared visual language --
        // this is what made the previous version read as a rough mock
        // instead of a real DE's titlebar: every mainstream desktop
        // (GNOME, Windows, macOS) gives these three controls identical
        // button geometry and a consistent hover affordance, not just
        // three differently-sized icons floating next to each other.
        RowLayout {
            id: windowControls
            Layout.alignment: Qt.AlignVCenter
            spacing: 4

            TitleBarControlButton {
                glyph: "\u2212" // U+2212 MINUS SIGN -- a true minus glyph
                                // reads as a deliberate "minimize" dash at
                                // this weight; a plain hyphen-minus ("-")
                                // renders thinner/off-center in most fonts.
                foregroundColor: titleBar.foregroundColor
                onClicked: {
                    titleBar.minimizeRequested()
                    if (titleBar.targetWindow) {
                        titleBar.targetWindow.showMinimized()
                    }
                }
            }
            TitleBarControlButton {
                glyph: (titleBar.targetWindow && titleBar.targetWindow.visibility === Window.Maximized)
                    ? "\u29c9" // restore glyph (two overlapping squares) when already maximized
                    : "\u25a1" // plain square outline when not
                foregroundColor: titleBar.foregroundColor
                onClicked: {
                    titleBar.maximizeRequested()
                    if (titleBar.targetWindow) {
                        titleBar.targetWindow.visibility = titleBar.targetWindow.visibility === Window.Maximized
                            ? Window.Windowed : Window.Maximized
                    }
                }
            }
            TitleBarControlButton {
                glyph: "\u2715"
                foregroundColor: titleBar.foregroundColor
                isClose: true
                onClicked: {
                    titleBar.closeRequested()
                    if (titleBar.targetWindow) {
                        titleBar.targetWindow.close()
                    }
                }
            }
        }
    }

    // Drag-to-move: clicking and dragging empty titlebar space moves
    // the window, standard titlebar behavior. Declared last (topmost
    // in paint/hit-test order among titleBar's own children), so its
    // right edge is pulled in by windowControls' own measured width
    // (plus the RowLayout's right margin and a small buffer) rather
    // than a guessed fixed pixel count -- a hardcoded margin here
    // previously fell short of the real control cluster's width (each
    // tiny button's own MouseArea expands its hit area outward via a
    // negative anchors.margins, e.g. the close button's effective
    // width is its 16px glyph plus 8px on each side), so this drag
    // area was sitting on top of and swallowing clicks meant for the
    // buttons underneath -- exactly why minimize/maximize/close did
    // nothing. Deriving the cutoff from windowControls.width keeps
    // this correct even if the control cluster's own sizing changes
    // later.
    MouseArea {
        // Keep the drag target behind the controls. The topmost drag area
        // could intercept clicks if the layout width differed from the
        // painted control cluster.
        z: -1
        anchors.fill: parent
        anchors.rightMargin: windowControls.width + 24 // clear of the control cluster + its right margin

        // Wayland clients can't position their own windows (setting x/y is
        // ignored) -- ask the compositor to run an interactive move instead.
        onPressed: {
            if (titleBar.targetWindow) {
                titleBar.targetWindow.startSystemMove()
            }
        }
        onDoubleClicked: {
            if (titleBar.targetWindow) {
                titleBar.targetWindow.visibility = titleBar.targetWindow.visibility === Window.Maximized
                    ? Window.Windowed : Window.Maximized
            }
        }
    }
}
