import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Controls
import TDEMoonlight.Dock

Window {
    id: menuRoot

    // This was the actual reason the menu never appeared: isOpen only
    // drove the inner Rectangle's opacity/position animation below --
    // nothing ever bound the *window's own* visible property, so the
    // OS-level window itself stayed hidden regardless of what the
    // animation was doing internally.
    visible: isOpen

    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint

    property bool isOpen: false

    // Changes once a minute, so the live clock icon repaints.
    property int minute: Math.floor(Date.now() / 60000)
    Timer { interval: 1000; running: menuRoot.isOpen; repeat: true; triggeredOnStart: true; onTriggered: menuRoot.minute = Math.floor(Date.now() / 60000) }
    function appIconSource(name) {
        const hex = Theme.accentColor.toString().replace("#", "")
        const clock = name === "tclock" ? "&minute=" + minute : ""
        return "image://icontheme/" + name + "?accent=" + hex + (name.endsWith("-symbolic") ? "&tint=" + hex : "") + clock
    }
    property bool isDarkBackground: false
    property color foregroundColor: isDarkBackground ? "white" : "#1a1a1a"

    // Runs while isOpen (and therefore visible) is still false, so this
    // happens before the window is ever mapped -- required ordering,
    // same as main.cpp's own layer-shell setup for the topbar/dock.
    // Without this the window is a plain xdg_toplevel: Sway decorates
    // it with a title bar and tiles it into the layout like any normal
    // app window, which is exactly the bug this fixes.
    Component.onCompleted: LayerShellHelper.configureOverlay(menuRoot, "tde-moonlight-appmenu")

    // Full-window scrim, behind menuCanvas. This is what makes the menu
    // dismissable by clicking anywhere outside the card -- the overlay
    // window spans the whole screen (see LayerShellHelper's anchors), so
    // without this there was no way to close the menu except Escape.
    //
    // onVisibleChanged (not Component.onCompleted/isOpen directly) is
    // what guards the click-through bug: the same physical click that
    // opens the menu (dock icon -> globalAppMenu.isOpen = true) also
    // lands, same event loop turn, on whatever is now underneath the
    // pointer -- which, the instant this window becomes visible, is this
    // scrim. Without ignoreNextRelease, that single click would open and
    // immediately close the menu, which reads as "the menu doesn't open
    // any more" even though isOpen did briefly flip true.
    MouseArea {
        id: scrim
        anchors.fill: parent
        enabled: menuRoot.isOpen
        propagateComposedEvents: false

        property bool ignoreNextRelease: false

        onPressed: (mouse) => {
            if (ignoreNextRelease) {
                mouse.accepted = true
            }
        }
        onClicked: (mouse) => {
            if (ignoreNextRelease) {
                ignoreNextRelease = false
                return
            }
            menuRoot.isOpen = false
            searchInput.text = ""
        }
    }

    onVisibleChanged: {
        if (visible) {
            scrim.ignoreNextRelease = true
        }
    }

    Rectangle {
        id: menuCanvas
        anchors.verticalCenter: parent.verticalCenter
        // Keep the card inside the output at every resolution/orientation.
        // The grid below owns overflow; the card itself never extends off-screen.
        width: Math.min(720, Math.max(0, parent.width - 32))
        height: Math.min(840, Math.max(0, parent.height - 32))
        // Corner radius comes from the shared Theme singleton (see
        // qml/theme/Theme.qml) -- applied consistently below to the
        // search bar, tiles, and popup too, not just this outer card.
        radius: Theme.cornerRadius
        color: menuRoot.isDarkBackground ? Qt.rgba(0.118, 0.118, 0.118, 0.65) : Qt.rgba(0.941, 0.941, 0.941, 0.75)
        border.color: menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.06)
        border.width: 1
        opacity: menuRoot.isOpen ? 1.0 : 0.0

        Component.onCompleted: LayerShellHelper.trackBlur(menuCanvas, Theme.cornerRadius)

        // Deliberately not using anchors.right here -- anchoring and
        // directly animating x on the same axis conflict (whichever is
        // assigned last silently wins over the other), which breaks the
        // slide animation. Computing x directly gets the same "flush to
        // the right edge, with a small margin" position without that.
        readonly property int rightMargin: Math.min(16, Math.max(8, (parent.width - width) / 2))
        x: menuRoot.isOpen ? parent.width - width - rightMargin
                            : parent.width - width - rightMargin + 24

        Behavior on opacity { NumberAnimation { duration: 200; easing.type: Easing.OutQuad } }
        Behavior on x { NumberAnimation { duration: 250; easing.type: Easing.OutCubic } }

        // Swallows clicks on empty card padding so they don't fall
        // through to the full-window scrim behind menuCanvas and close
        // the menu while the user is still clicking inside it.
        MouseArea {
            anchors.fill: parent
            onClicked: {} // consume, do nothing
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.topMargin: Math.min(32, Math.max(12, menuCanvas.height * 0.045))
            anchors.bottomMargin: Math.min(32, Math.max(12, menuCanvas.height * 0.045))
            anchors.leftMargin: Math.min(40, Math.max(16, menuCanvas.width * 0.055))
            anchors.rightMargin: Math.min(40, Math.max(16, menuCanvas.width * 0.055))
            spacing: Math.min(28, Math.max(12, menuCanvas.height * 0.035))

            Rectangle {
                id: searchBarContainer
                Layout.fillWidth: true
                Layout.preferredHeight: 56
                radius: Theme.cornerRadius
                color: menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.05)
                border.color: menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.03)
                border.width: 1

                TextInput {
                    id: searchInput
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 24
                    verticalAlignment: TextInput.AlignVCenter
                    font.family: "Inter"
                    font.pixelSize: 16
                    color: menuRoot.foregroundColor
                    focus: menuRoot.isOpen

                    Text {
                        text: qsTr("Type to search")
                        color: menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.4) : Qt.rgba(0, 0, 0, 0.4)
                        font: parent.font
                        visible: parent.text === ""
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                GridView {
                    id: appGrid
                    anchors.fill: parent
                    anchors.rightMargin: 20
                    clip: true
                    model: AppLauncherModel
                    cellWidth: 140
                    cellHeight: 145

                    // Correct way to attach a scrollbar to a Flickable-
                    // derived view (GridView included) is the
                    // ScrollBar.vertical attached property, not a
                    // standalone ScrollBar with a "target" property --
                    // that property doesn't exist on ScrollBar and was
                    // the actual cause of this component failing to load.
                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                        contentItem: Rectangle {
                            implicitWidth: 6
                            radius: Theme.cornerRadius
                            color: menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.4) : Qt.rgba(0, 0, 0, 0.25)
                        }
                        background: Rectangle { color: "transparent" }
                    }

                    delegate: Item {
                        width: appGrid.cellWidth
                        height: appGrid.cellHeight
                        visible: appName.toLowerCase().includes(searchInput.text.toLowerCase())

                        Rectangle {
                            id: tileContainer
                            width: 120
                            height: 125
                            anchors.centerIn: parent
                            radius: Theme.cornerRadius
                            color: tileMouse.containsMouse
                                ? (menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.06))
                                : "transparent"

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                Item {
                                    id: iconWrapper
                                    Layout.preferredWidth: 64
                                    Layout.preferredHeight: 64
                                    Layout.alignment: Qt.AlignHCenter

                                    Image {
                                        anchors.fill: parent
                                        source: menuRoot.appIconSource(appIcon)
                                        cache: false
                                        sourceSize: Qt.size(128, 128)
                                        fillMode: Image.PreserveAspectFit
                                        asynchronous: true
                                    }

                                    // Options trigger -- opens the full action
                                    // menu (Pin, Open, More Info, Uninstall).
                                    Rectangle {
                                        id: optionsTrigger
                                        width: 22
                                        height: 22
                                        radius: Theme.cornerRadius
                                        anchors.top: parent.top
                                        anchors.right: parent.right
                                        anchors.topMargin: -4
                                        anchors.rightMargin: -4
                                        color: optionsTriggerMouse.containsMouse
                                            ? (menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.25) : Qt.rgba(0, 0, 0, 0.15))
                                            : (menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.06))
                                        border.color: menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.1) : Qt.rgba(0, 0, 0, 0.04)
                                        border.width: 1

                                        Text {
                                            text: "\u22ee"
                                            anchors.centerIn: parent
                                            color: menuRoot.foregroundColor
                                            font.pixelSize: 13
                                            font.weight: Font.Bold
                                            anchors.verticalCenterOffset: -1
                                        }

                                        MouseArea {
                                            id: optionsTriggerMouse
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            propagateComposedEvents: false
                                            onClicked: (mouse) => {
                                                mouse.accepted = true
                                                optionsDropdown.popup(optionsTrigger, 0, optionsTrigger.height + 4)
                                            }
                                        }
                                    }
                                }

                                Text {
                                    text: appName
                                    color: menuRoot.foregroundColor
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    elide: Text.ElideRight
                                    font.family: "Inter"
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                }
                            }

                            MouseArea {
                                id: tileMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.LeftButton | Qt.RightButton
                                onClicked: (mouse) => {
                                    if (mouse.button === Qt.LeftButton) {
                                        AppSystemModel.launchApplication(appId)
                                        menuRoot.isOpen = false
                                        searchInput.text = ""
                                    } else if (mouse.button === Qt.RightButton) {
                                        optionsDropdown.popup(tileContainer, mouse.x, mouse.y)
                                    }
                                }
                            }

                            Menu {
                                id: optionsDropdown

                                MenuItem {
                                    text: appPinned ? qsTr("Unpin") : qsTr("Pin")
                                    font.weight: Font.Medium
                                    onTriggered: AppSystemModel.togglePinState(appId)
                                }
                                MenuItem {
                                    text: qsTr("Open")
                                    onTriggered: {
                                        AppSystemModel.launchApplication(appId)
                                        menuRoot.isOpen = false
                                        searchInput.text = ""
                                    }
                                }
                                MenuItem {
                                    text: qsTr("More Info")
                                    onTriggered: infoPopup.open()
                                }
                                MenuSeparator {}
                                MenuItem {
                                    // Uninstall isn't implemented yet -- see
                                    // DesktopDaemon::triggerUninstall for why
                                    // (needs a safe, allowlisted mechanism,
                                    // not a bare shell-out with UI-supplied
                                    // input). This currently just shows a
                                    // console message rather than pretending
                                    // to work.
                                    contentItem: Text {
                                        text: qsTr("Uninstall")
                                        color: "#e63946"
                                        font.family: "Inter"
                                        font.pixelSize: 13
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                    onTriggered: console.log("Uninstall not yet implemented for:", appId)
                                }
                            }

                            // "More Info" details popup -- shows the raw metadata
                            // read from this app's .desktop entry. Rendered via
                            // Popup's own overlay layer, so it isn't clipped by
                            // the GridView's clip:true like a plain child Item
                            // would be.
                            Popup {
                                id: infoPopup
                                modal: true
                                focus: true
                                anchors.centerIn: Overlay.overlay
                                width: 320
                                padding: 24

                                background: Rectangle {
                                    radius: Theme.cornerRadius
                                    color: menuRoot.isDarkBackground ? "#2b2b2b" : "#f5f5f5"
                                    border.color: menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.08)
                                    border.width: 1
                                }

                                contentItem: ColumnLayout {
                                    spacing: 14

                                    RowLayout {
                                        spacing: 12
                                        Image {
                                            Layout.preferredWidth: 40
                                            Layout.preferredHeight: 40
                                            source: menuRoot.appIconSource(appIcon)
                                            cache: false
                                            sourceSize: Qt.size(96, 96)
                                            fillMode: Image.PreserveAspectFit
                                        }
                                        Text {
                                            text: appName
                                            color: menuRoot.foregroundColor
                                            font.family: "Inter"
                                            font.pixelSize: 17
                                            font.weight: Font.DemiBold
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true
                                        height: 1
                                        color: menuRoot.isDarkBackground ? Qt.rgba(1, 1, 1, 0.1) : Qt.rgba(0, 0, 0, 0.08)
                                    }

                                    ColumnLayout {
                                        spacing: 6
                                        Layout.fillWidth: true

                                        Text {
                                            text: qsTr("Application ID: ") + appId
                                            color: menuRoot.foregroundColor
                                            font.family: "Inter"
                                            font.pixelSize: 13
                                            wrapMode: Text.Wrap
                                            Layout.fillWidth: true
                                        }
                                        Text {
                                            text: qsTr("Command: ") + appExec
                                            color: menuRoot.foregroundColor
                                            font.family: "Inter"
                                            font.pixelSize: 13
                                            wrapMode: Text.Wrap
                                            Layout.fillWidth: true
                                        }
                                        Text {
                                            text: qsTr("Pinned to dock: ") + (appPinned ? qsTr("Yes") : qsTr("No"))
                                            color: menuRoot.foregroundColor
                                            font.family: "Inter"
                                            font.pixelSize: 13
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

            }
        }
    }

    Shortcut {
        sequence: "Escape"
        onActivated: {
            menuRoot.isOpen = false
            searchInput.text = ""
        }
    }
}
