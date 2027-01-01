import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import TDEMoonlight.Dock

// Root window. main.cpp anchors this horizontal dock to the bottom-left
// corner; the capsule grows to the right from the LEFT side of the screen.
Window {
    id: dockRoot

    color: "transparent"
    flags: Qt.FramelessWindowHint

    // Changes once a minute, so only the live clock icon is repainted then.
    property int minute: Math.floor(Date.now() / 60000)
    Timer { interval: 1000; running: true; repeat: true; onTriggered: dockRoot.minute = Math.floor(Date.now() / 60000) }
    // The accent (and minute) are part of the URL: a change reloads the icon.
    function appIconSource(name) {
        const hex = Theme.accentColor.toString().replace("#", "")
        const clock = name === "tclock" ? "&minute=" + minute : ""
        return "image://icontheme/" + name + "?accent=" + hex + (name.endsWith("-symbolic") ? "&tint=" + hex : "") + clock
    }
    property bool pointerNearDock: false
    readonly property bool dockShown: !DesktopPreferences.dockAutoHide || pointerNearDock

    HoverHandler { onHoveredChanged: dockRoot.pointerNearDock = hovered }

    // Horizontal surface sized to the capsule and anchored bottom-left.
    width: dockCapsule.implicitWidth + 32
    height: 96

    // Same adaptive-tint pattern as TopBar.qml -- see that file for
    // the fuller explanation. Currently hardcoded; wiring both to a
    // shared source (real wallpaper luminance) is a follow-up once
    // that exists.
    property bool isDarkBackground: !Theme.effectiveLight
    property color foregroundColor: isDarkBackground ? "white" : "#1a1a1a"

    AppMenu {
        id: globalAppMenu
        isDarkBackground: dockRoot.isDarkBackground
        // AppMenu uses its own full-screen layer-shell surface.
    }

    // Fires when something calls DockController's D-Bus method
    // (org.tde.Moonlight.Dock.toggleAppMenu) -- see DockController.h for
    // why Super+A has to come in this way instead of a QML Shortcut.
    Connections {
        target: DockController
        function onToggleAppMenuRequested() {
            globalAppMenu.isOpen = !globalAppMenu.isOpen
        }
    }

    // Horizontal capsule starts at the LEFT edge, never centered on the
    // screen. Pinned/running apps precede the launcher.
    Rectangle {
        id: dockCapsule
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.bottom: parent.bottom
        anchors.bottomMargin: dockRoot.dockShown ? 10 : -62
        Behavior on anchors.bottomMargin { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        opacity: dockRoot.dockShown ? 1.0 : 0.82
        Behavior on opacity { NumberAnimation { duration: 180 } }

        height: 76
        width: implicitWidth
        radius: Theme.cornerRadius
        color: dockRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.14 * DesktopPreferences.dockTransparency / 78.0) : Qt.rgba(0.157, 0.157, 0.157, 0.22 * DesktopPreferences.dockTransparency / 78.0)
        border.color: dockRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.08)
        border.width: 1
        implicitWidth: layoutRow.implicitWidth + 48

        // Compositor blur only behind the capsule, not the whole window.
        Component.onCompleted: LayerShellHelper.trackBlur(dockCapsule, Theme.cornerRadius)

        RowLayout {
            id: layoutRow
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            spacing: DesktopPreferences.dockSpacing

            // Pinned apps always show; unpinned apps show only while
            // they have a live process we launched (see AppModel's
            // isRunning/m_runningPids) -- this is the "active apps"
            // behavior, same idea as macOS's Dock or GNOME's
            // dash-to-dock: pinned + currently-open.
            Repeater {
                model: AppSystemModel
                delegate: Loader {
                    id: slot
                    // Explicit required properties: inside DockItem, bare
                    // `appName: appName` resolved to DockItem's OWN property
                    // (binding loop -> no tooltip, no running dot).
                    required property string appId
                    required property string appName
                    required property string appIcon
                    required property bool appPinned
                    required property bool appRunning
                    required property bool appSystem

                    // Only user-facing applications belong in the dock.
                    // System/settings/administration entries are never
                    // promoted to running items, even if they have windows.
                    active: !appSystem && (appPinned || appRunning)
                    // An inactive Loader is still a visible 0-width child, and
                    // RowLayout adds spacing for each one (16px x every
                    // installed app).
                    visible: active
                    sourceComponent: DockItem {
                        iconSource: dockRoot.appIconSource(slot.appIcon)
                        appName: slot.appName
                        appRunning: slot.appRunning
                        dockHeight: DesktopPreferences.dockIconSize + 12
                        onClicked: AppSystemModel.launchApplication(slot.appId)
                    }
                }
            }

            Rectangle {
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
                Layout.alignment: Qt.AlignVCenter
                radius: Theme.cornerRadius
                color: appLauncherMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.15) : Qt.rgba(1, 1, 1, 0.06)

                Grid {
                    anchors.centerIn: parent
                    columns: 3
                    rows: 3
                    spacing: 4
                    Repeater {
                        model: 9
                        Rectangle { width: 4; height: 4; radius: 2; color: dockRoot.foregroundColor }
                    }
                }

                MouseArea {
                    id: appLauncherMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: globalAppMenu.isOpen = !globalAppMenu.isOpen
                }
            }
        }
    }
}
