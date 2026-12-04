import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Controls
import TDEMoonlight.Settings

// tSettings main window: sidebar (search + page list) and a content pane.
// Pages are data-driven (see `pages`); the `id` values match what
// SettingsLauncher passes via `tsettings --page <id>`.
Window {
    id: root
    visible: true
    width: 900
    height: 680
    minimumWidth: 640
    minimumHeight: 420
    title: qsTr("Settings")
    // Transparent window; the rounded, translucent frame below is what
    // the compositor blurs (main.cpp passes Theme.cornerRadius to
    // applyPanelBlur so the blur region has the same rounded corners).
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint

    readonly property color frameColor: Qt.rgba(0.12, 0.12, 0.12, 0.6)
    readonly property string iconBase: "qrc:/qt/qml/TDEMoonlight/Settings/assets/icons/settings/"

    // Same floating-window black-void workaround as AboutWindow.qml.
    Component.onCompleted: {
        root.visibility = Window.Maximized
        restoreSizeTimer.start()
        root.openPage(root.requestedPage)
    }
    Timer {
        id: restoreSizeTimer
        interval: 1
        onTriggered: root.visibility = Window.Windowed
    }

    property string requestedPage: ""
    property string currentPage: "network"

    // group: section header shown above the first page of that group.
    readonly property var pages: [
        { id: "network", icon: "network", name: qsTr("Network & Wi-Fi"), group: qsTr("Connectivity"),
          desc: qsTr("Wi-Fi, Ethernet and VPN"),
          rows: [ { name: qsTr("Wi-Fi"), icon: "wifi" }, { name: qsTr("Ethernet"), icon: "ethernet" },
                  { name: qsTr("VPN"), icon: "vpn" }, { name: qsTr("Hotspot"), icon: "hotspot" } ] },
        { id: "bluetooth", icon: "bluetooth", name: qsTr("Bluetooth"), group: "",
          desc: qsTr("Pair and manage devices"),
          rows: [ { name: qsTr("Bluetooth"), icon: "bluetooth" }, { name: qsTr("Paired devices"), icon: "devices" },
                  { name: qsTr("Nearby devices"), icon: "nearby" } ] },
        { id: "display", icon: "display", name: qsTr("Display"), group: qsTr("System"),
          desc: qsTr("Resolution, scale and night light"),
          rows: [ { name: qsTr("Resolution"), icon: "resolution" }, { name: qsTr("Scale"), icon: "scale" },
                  { name: qsTr("Refresh rate"), icon: "refresh" }, { name: qsTr("Night light"), icon: "moon" } ] },
        { id: "display-sharing", icon: "cast", name: qsTr("Screen sharing"), group: "",
          desc: qsTr("Mirror or cast your screen"),
          rows: [ { name: qsTr("Mirror display"), icon: "mirror" }, { name: qsTr("Cast to device"), icon: "cast" } ] },
        { id: "sound", icon: "sound", name: qsTr("Sound"), group: "",
          desc: qsTr("Output, input and volume"),
          rows: [ { name: qsTr("Output device"), icon: "speaker" }, { name: qsTr("Input device"), icon: "mic" },
                  { name: qsTr("System volume"), icon: "volume" }, { name: qsTr("Alert sounds"), icon: "bell" } ] },
        { id: "power", icon: "power", name: qsTr("Power & Battery"), group: "",
          desc: qsTr("Sleep, lid and battery"),
          rows: [ { name: qsTr("Power mode"), icon: "gauge" }, { name: qsTr("Screen off"), icon: "clock" },
                  { name: qsTr("Suspend"), icon: "sleep" }, { name: qsTr("Battery percentage"), icon: "percent" } ] },
        { id: "appearance", icon: "appearance", name: qsTr("Appearance"), group: qsTr("Personalization"),
          desc: qsTr("Theme, accent and wallpaper"),
          rows: [ { name: qsTr("Theme"), icon: "theme" }, { name: qsTr("Accent colour"), icon: "accent" },
                  { name: qsTr("Wallpaper"), icon: "wallpaper" }, { name: qsTr("Blur effects"), icon: "blur" } ] },
        { id: "dock", icon: "dock", name: qsTr("Dock & Top bar"), group: "",
          desc: qsTr("Layout and behaviour"),
          rows: [ { name: qsTr("Dock position"), icon: "dockpos" }, { name: qsTr("Icon size"), icon: "iconsize" },
                  { name: qsTr("Auto-hide"), icon: "autohide" }, { name: qsTr("Clock format"), icon: "clock" } ] },
        { id: "switch-user", icon: "user", name: qsTr("Users"), group: qsTr("Accounts"),
          desc: qsTr("Accounts and login"),
          rows: [ { name: qsTr("Your account"), icon: "user" }, { name: qsTr("Add user"), icon: "useradd" },
                  { name: qsTr("Automatic login"), icon: "lock" } ] },
        { id: "about", icon: "about", name: qsTr("About"), group: "tDE",
          desc: qsTr("Version and system info"),
          rows: [ { name: qsTr("tDE version"), icon: "tag" }, { name: qsTr("Device name"), icon: "laptop" },
                  { name: qsTr("Check for updates"), icon: "update" } ] }
    ]

    function openPage(id) {
        for (let p of pages) {
            if (p.id === id) { currentPage = id; return }
        }
    }
    function pageById(id) {
        for (let p of pages) if (p.id === id) return p
        return pages[0]
    }
    function matches(p) {
        const q = search.text.trim().toLowerCase()
        if (q.length === 0) return true
        return p.name.toLowerCase().indexOf(q) >= 0
            || p.desc.toLowerCase().indexOf(q) >= 0
            || p.rows.some(r => r.name.toLowerCase().indexOf(q) >= 0)
    }

    Rectangle {
        id: frame
        anchors.fill: parent
        radius: Theme.cornerRadius
        color: root.frameColor

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TitleBar {
            Layout.fillWidth: true
            title: root.title
            targetWindow: root
            backgroundColor: root.frameColor
            cornerRadius: Theme.cornerRadius
            iconSource: "qrc:/qt/qml/TDEMoonlight/Settings/assets/icons/tsettings.png"
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ---------------- Sidebar ----------------
            Item {
                Layout.preferredWidth: 250
                Layout.fillHeight: true

                // Plain divider instead of a darker fill: a filled sidebar
                // would need its own rounded bottom-left corner.
                Rectangle { anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
                            width: 1; color: Qt.rgba(1, 1, 1, 0.08) }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 36
                        radius: Theme.cornerRadius
                        color: Qt.rgba(1, 1, 1, 0.08)
                        border.width: search.activeFocus ? 1 : 0
                        border.color: Qt.rgba(0.85, 0.35, 0.8, 0.9)

                        TextInput {
                            id: search
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            verticalAlignment: Text.AlignVCenter
                            color: "white"
                            font.family: "Inter"
                            font.pixelSize: 13
                            selectByMouse: true
                            clip: true
                            Text {
                                anchors.fill: parent
                                verticalAlignment: Text.AlignVCenter
                                visible: search.text.length === 0 && !search.activeFocus
                                text: qsTr("Find a setting")
                                color: Qt.rgba(1, 1, 1, 0.45)
                                font: search.font
                            }
                        }
                    }

                    ListView {
                        id: nav
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 2
                        model: root.pages
                        boundsBehavior: Flickable.StopAtBounds

                        delegate: Item {
                            id: navItem
                            required property var modelData
                            readonly property bool shown: root.matches(modelData)
                            readonly property bool selected: root.currentPage === modelData.id
                            width: nav.width
                            height: shown ? (header.visible ? 36 + 30 : 36) : 0
                            visible: shown

                            Text {
                                id: header
                                visible: navItem.modelData.group.length > 0
                                         && search.text.trim().length === 0
                                text: navItem.modelData.group
                                color: Qt.rgba(1, 1, 1, 0.4)
                                font.family: "Inter"
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                anchors.top: parent.top
                                anchors.topMargin: 14
                                anchors.left: parent.left
                                anchors.leftMargin: 10
                            }

                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: 36
                                radius: Theme.cornerRadius
                                color: navItem.selected ? Qt.rgba(1, 1, 1, 0.14)
                                       : navMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.07)
                                       : "transparent"

                                Rectangle {
                                    visible: navItem.selected
                                    width: 3; height: 16; radius: 2
                                    anchors.verticalCenter: parent.verticalCenter
                                    x: 2
                                    color: "#E070D0"
                                }
                                Image {
                                    id: badge
                                    width: 22; height: 22
                                    anchors.verticalCenter: parent.verticalCenter
                                    x: 12
                                    source: root.iconBase + navItem.modelData.icon + ".png"
                                    sourceSize: Qt.size(44, 44)
                                    smooth: true
                                }
                                Image {
                                    width: 14; height: 14
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.right: parent.right
                                    anchors.rightMargin: 10
                                    source: root.iconBase + "chevron.png"
                                    sourceSize: Qt.size(28, 28)
                                    smooth: true
                                }
                                Text {
                                    anchors.left: badge.right
                                    anchors.leftMargin: 10
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: navItem.modelData.name
                                    color: "white"
                                    font.family: "Inter"
                                    font.pixelSize: 13
                                }
                                MouseArea {
                                    id: navMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    onClicked: root.currentPage = navItem.modelData.id
                                }
                            }
                        }
                    }
                }
            }

            // ---------------- Content ----------------
            Flickable {
                id: content
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: width
                contentHeight: pageCol.implicitHeight + 56
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                readonly property var page: root.pageById(root.currentPage)

                ColumnLayout {
                    id: pageCol
                    x: 28
                    y: 24
                    width: Math.min(content.width - 56, 640)
                    spacing: 6

                    RowLayout {
                        spacing: 12
                        Image {
                            Layout.preferredWidth: 30
                            Layout.preferredHeight: 30
                            source: root.iconBase + content.page.icon + ".png"
                            sourceSize: Qt.size(60, 60)
                            smooth: true
                        }
                        Text {
                            text: content.page.name
                            color: "white"
                            font.family: "Inter"
                            font.pixelSize: 26
                            font.weight: Font.DemiBold
                        }
                    }
                    Text {
                        text: content.page.desc
                        color: Qt.rgba(1, 1, 1, 0.55)
                        font.family: "Inter"
                        font.pixelSize: 13
                        Layout.bottomMargin: 14
                    }

                    Repeater {
                        model: content.page.rows
                        delegate: Rectangle {
                            id: row
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: 56
                            radius: Theme.cornerRadius
                            color: Qt.rgba(1, 1, 1, rowMouse.containsMouse ? 0.10 : 0.06)

                            Image {
                                id: rowIcon
                                width: 24; height: 24
                                anchors.left: parent.left
                                anchors.leftMargin: 16
                                anchors.verticalCenter: parent.verticalCenter
                                source: root.iconBase + row.modelData.icon + ".png"
                                sourceSize: Qt.size(48, 48)
                                smooth: true
                            }
                            Text {
                                anchors.left: rowIcon.right
                                anchors.leftMargin: 14
                                anchors.verticalCenter: parent.verticalCenter
                                text: row.modelData.name
                                color: "white"
                                font.family: "Inter"
                                font.pixelSize: 14
                            }
                            Image {
                                id: rowChevron
                                width: 16; height: 16
                                anchors.right: parent.right
                                anchors.rightMargin: 14
                                anchors.verticalCenter: parent.verticalCenter
                                source: root.iconBase + "chevron.png"
                                sourceSize: Qt.size(32, 32)
                                smooth: true
                            }
                            Text {
                                anchors.right: rowChevron.left
                                anchors.rightMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("Coming soon")
                                color: Qt.rgba(1, 1, 1, 0.4)
                                font.family: "Inter"
                                font.pixelSize: 12
                            }
                            MouseArea {
                                id: rowMouse
                                anchors.fill: parent
                                hoverEnabled: true
                            }
                        }
                    }
                }
            }
        }
    }
    }
}
