import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import TDEMoonlight.Dock

// Root window. Actual size/position/layer-shell anchoring is set from
// main.cpp once this window exists -- don't hardcode geometry here.
// The window itself is transparent and sits at the bottom-left corner
// of the screen (Left+Bottom layer-shell anchors); the actual visible
// dock is the floating horizontal capsule below.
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

    // Full-height layer-shell surface on the LEFT edge; the visible dock
    // capsule is vertically centered inside it.
    width: 96

    // Same adaptive-tint pattern as TopBar.qml -- see that file for
    // the fuller explanation. Currently hardcoded; wiring both to a
    // shared source (real wallpaper luminance) is a follow-up once
    // that exists.
    property bool isDarkBackground: !Theme.effectiveLight
    property color foregroundColor: isDarkBackground ? "white" : "#1a1a1a"

    AppMenu {
        id: globalAppMenu
        isDarkBackground: dockRoot.isDarkBackground
        // No width/height binding here anymore -- dockRoot is now a
        // small bottom-left corner window sized to the dock capsule's
        // content, not full-screen, so binding to its size would be
        // wrong. AppMenu's own layer-shell setup (LayerShellHelper,
        // anchored to all 4 edges) makes the compositor size it to the
        // full screen regardless of whatever width/height it's given
        // here.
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

    // Vertical capsule centered against the LEFT edge. The launcher stays
    // at the bottom of the icon stack, after pinned and running applications.
    Rectangle {
        id: dockCapsule
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.verticalCenter: parent.verticalCenter

        width: 76
        radius: Theme.cornerRadius
        color: dockRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(0.157, 0.157, 0.157, 0.22)
        border.color: dockRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.08)
        border.width: 1
        implicitHeight: layoutColumn.implicitHeight + 48

        // Compositor blur only behind the capsule, not the whole window.
        Component.onCompleted: LayerShellHelper.trackBlur(dockCapsule, Theme.cornerRadius)

        ColumnLayout {
            id: layoutColumn
            anchors.fill: parent
            anchors.topMargin: 24
            anchors.bottomMargin: 24
            spacing: 16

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

                    active: appPinned || appRunning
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
