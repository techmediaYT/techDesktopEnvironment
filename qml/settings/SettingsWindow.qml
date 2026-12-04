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
    height: 600
    minimumWidth: 640
    minimumHeight: 420
    title: qsTr("Settings")
    color: Qt.rgba(0.12, 0.12, 0.12, 0.6)
    flags: Qt.Window | Qt.FramelessWindowHint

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
        { id: "network",         name: qsTr("Network & Wi-Fi"), group: qsTr("Connectivity"),
          desc: qsTr("Wi-Fi, Ethernet and VPN"),
          rows: [qsTr("Wi-Fi"), qsTr("Ethernet"), qsTr("VPN"), qsTr("Hotspot")] },
        { id: "bluetooth",       name: qsTr("Bluetooth"), group: "",
          desc: qsTr("Pair and manage devices"),
          rows: [qsTr("Bluetooth"), qsTr("Paired devices"), qsTr("Nearby devices")] },
        { id: "display",         name: qsTr("Display"), group: qsTr("System"),
          desc: qsTr("Resolution, scale and night light"),
          rows: [qsTr("Resolution"), qsTr("Scale"), qsTr("Refresh rate"), qsTr("Night light")] },
        { id: "display-sharing", name: qsTr("Screen sharing"), group: "",
          desc: qsTr("Mirror or cast your screen"),
          rows: [qsTr("Mirror display"), qsTr("Cast to device")] },
        { id: "sound",           name: qsTr("Sound"), group: "",
          desc: qsTr("Output, input and volume"),
          rows: [qsTr("Output device"), qsTr("Input device"), qsTr("System volume"), qsTr("Alert sounds")] },
        { id: "power",           name: qsTr("Power & Battery"), group: "",
          desc: qsTr("Sleep, lid and battery"),
          rows: [qsTr("Power mode"), qsTr("Screen off"), qsTr("Suspend"), qsTr("Battery percentage")] },
        { id: "appearance",      name: qsTr("Appearance"), group: qsTr("Personalization"),
          desc: qsTr("Theme, accent and wallpaper"),
          rows: [qsTr("Theme"), qsTr("Accent colour"), qsTr("Wallpaper"), qsTr("Blur effects")] },
        { id: "dock",            name: qsTr("Dock & Top bar"), group: "",
          desc: qsTr("Layout and behaviour"),
          rows: [qsTr("Dock position"), qsTr("Icon size"), qsTr("Auto-hide"), qsTr("Clock format")] },
        { id: "switch-user",     name: qsTr("Users"), group: qsTr("Accounts"),
          desc: qsTr("Accounts and login"),
          rows: [qsTr("Your account"), qsTr("Add user"), qsTr("Automatic login")] },
        { id: "about",           name: qsTr("About"), group: qsTr("tDE"),
          desc: qsTr("Version and system info"),
          rows: [qsTr("tDE version"), qsTr("Device name"), qsTr("Check for updates")] }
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
            || p.rows.some(r => r.toLowerCase().indexOf(q) >= 0)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TitleBar {
            Layout.fillWidth: true
            title: root.title
            targetWindow: root
            backgroundColor: root.color
            cornerRadius: Theme.cornerRadius
            iconSource: "qrc:/qt/qml/TDEMoonlight/Settings/assets/icons/tsettings.png"
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ---------------- Sidebar ----------------
            Rectangle {
                Layout.preferredWidth: 250
                Layout.fillHeight: true
                color: Qt.rgba(0, 0, 0, 0.18)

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
                                text: navItem.modelData.group.toUpperCase()
                                color: Qt.rgba(1, 1, 1, 0.4)
                                font.family: "Inter"
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                font.letterSpacing: 1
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
                                Rectangle {
                                    id: badge
                                    width: 22; height: 22; radius: 6
                                    anchors.verticalCenter: parent.verticalCenter
                                    x: 12
                                    gradient: Gradient {
                                        orientation: Gradient.Horizontal
                                        GradientStop { position: 0; color: "#C000A8" }
                                        GradientStop { position: 1; color: "#F0A8DC" }
                                    }
                                    Text {
                                        anchors.centerIn: parent
                                        text: navItem.modelData.name.charAt(0)
                                        color: "white"
                                        font.family: "Inter"
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                    }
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

                    Text {
                        text: content.page.name
                        color: "white"
                        font.family: "Inter"
                        font.pixelSize: 26
                        font.weight: Font.DemiBold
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
                            required property string modelData
                            Layout.fillWidth: true
                            implicitHeight: 56
                            radius: Theme.cornerRadius
                            color: Qt.rgba(1, 1, 1, rowMouse.containsMouse ? 0.10 : 0.06)

                            Text {
                                anchors.left: parent.left
                                anchors.leftMargin: 16
                                anchors.verticalCenter: parent.verticalCenter
                                text: row.modelData
                                color: "white"
                                font.family: "Inter"
                                font.pixelSize: 14
                            }
                            Text {
                                anchors.right: parent.right
                                anchors.rightMargin: 16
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
