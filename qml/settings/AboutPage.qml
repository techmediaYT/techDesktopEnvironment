import QtQuick
import QtQuick.Layouts
import TDEMoonlight.Settings

// About: hero with the tDE logo and version, live resource meters,
// hardware tiles and a full details list. Data comes from SystemInfo.
ColumnLayout {
    id: pg
    spacing: 16

    readonly property color tile: Theme.effectiveLight ? Qt.rgba(0, 0, 0, 0.05) : Qt.rgba(1, 1, 1, 0.07)
    readonly property color line: Theme.effectiveLight ? Qt.rgba(0, 0, 0, 0.10) : Qt.rgba(1, 1, 1, 0.10)
    readonly property string iconDir: "qrc:/qt/qml/TDEMoonlight/Settings/assets/icons/settings/"
    property bool copied: false

    Timer { interval: 5000; running: true; repeat: true; onTriggered: SystemInfo.refresh() }
    Timer { id: copiedReset; interval: 2000; onTriggered: pg.copied = false }

    // ---- hero ----
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 188
        radius: Theme.cornerRadius
        clip: true
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Qt.rgba(Theme.accentColor.r, Theme.accentColor.g, Theme.accentColor.b, 0.38) }
            GradientStop { position: 1.0; color: Qt.rgba(0.25, 0.1, 0.45, 0.30) }
        }
        border.width: 1
        border.color: pg.line

        RowLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 24
            Image {
                Layout.preferredWidth: 128; Layout.preferredHeight: 128
                source: "qrc:/qt/qml/TDEMoonlight/Settings/assets/icons/tde-logo.png"
                sourceSize: Qt.size(256, 256)
                fillMode: Image.PreserveAspectFit
                smooth: true
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                Text { text: "tDE Moonlight"; color: Theme.textColor; font.family: "Inter"; font.pixelSize: 30; font.weight: Font.DemiBold }
                Text { text: qsTr("A modular, Wayland-first Linux desktop environment"); color: Theme.mutedTextColor
                       font.family: "Inter"; font.pixelSize: 13; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                Flow {
                    Layout.fillWidth: true; Layout.topMargin: 6; spacing: 8
                    Repeater {
                        model: [qsTr("Version %1").arg(SystemInfo.tdeVersion), qsTr("Build %1").arg(SystemInfo.tdeBuild),
                                SystemInfo.session, "Qt " + SystemInfo.qtVersion, SystemInfo.architecture]
                        delegate: Rectangle {
                            required property string modelData
                            implicitHeight: 24; implicitWidth: chip.implicitWidth + 20; radius: Theme.cornerRadius
                            color: Theme.effectiveLight ? Qt.rgba(1, 1, 1, 0.65) : Qt.rgba(0, 0, 0, 0.28)
                            Text { id: chip; anchors.centerIn: parent; text: parent.modelData; color: Theme.textColor
                                   font.family: "Inter"; font.pixelSize: 11; font.weight: Font.Medium }
                        }
                    }
                }
            }
        }
    }

    // ---- resource meters ----
    GridLayout {
        Layout.fillWidth: true
        columns: width > 560 ? 2 : 1
        columnSpacing: 12; rowSpacing: 12
        Repeater {
            model: [
                { title: qsTr("Memory"), value: SystemInfo.memory, frac: SystemInfo.memoryUsedFraction, icon: "gauge" },
                { title: qsTr("Storage"), value: SystemInfo.disk, frac: SystemInfo.diskUsedFraction, icon: "devices" }
            ]
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true; implicitHeight: 92; radius: Theme.cornerRadius; color: pg.tile
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 14; spacing: 6
                    RowLayout {
                        spacing: 8
                        Image { Layout.preferredWidth: 20; Layout.preferredHeight: 20; sourceSize: Qt.size(40, 40)
                                source: pg.iconDir + modelData.icon + ".png" }
                        Text { text: modelData.title; color: Theme.mutedTextColor; font.family: "Inter"; font.pixelSize: 12; font.weight: Font.DemiBold }
                        Item { Layout.fillWidth: true }
                        Text { text: Math.round(modelData.frac * 100) + "%"; color: Theme.textColor; font.family: "Inter"; font.pixelSize: 12; font.weight: Font.DemiBold }
                    }
                    Text { text: modelData.value; color: Theme.textColor; font.family: "Inter"; font.pixelSize: 13; elide: Text.ElideRight; Layout.fillWidth: true }
                    Rectangle {
                        Layout.fillWidth: true; implicitHeight: 6; radius: Theme.cornerRadius; color: pg.line
                        Rectangle { width: parent.width * Math.min(1, modelData.frac); height: parent.height; radius: Theme.cornerRadius
                                    color: modelData.frac > 0.9 ? "#f0506e" : Theme.accentColor
                                    Behavior on width { NumberAnimation { duration: 300 } } }
                    }
                }
            }
        }
    }

    // ---- hardware tiles ----
    GridLayout {
        Layout.fillWidth: true
        columns: width > 560 ? 2 : 1
        columnSpacing: 12; rowSpacing: 12
        Repeater {
            model: [
                { k: qsTr("Processor"), v: SystemInfo.cpu + " · " + qsTr("%1 threads").arg(SystemInfo.cpuThreads), icon: "gauge" },
                { k: qsTr("Graphics"), v: SystemInfo.gpu, icon: "display" },
                { k: qsTr("Display"), v: SystemInfo.screens, icon: "resolution" },
                { k: qsTr("Uptime"), v: SystemInfo.uptime, icon: "clock" }
            ]
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true; implicitHeight: 70; radius: Theme.cornerRadius; color: pg.tile
                RowLayout {
                    anchors.fill: parent; anchors.margins: 14; spacing: 12
                    Image { Layout.preferredWidth: 26; Layout.preferredHeight: 26; sourceSize: Qt.size(52, 52)
                            source: pg.iconDir + modelData.icon + ".png" }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 2
                        Text { text: modelData.k; color: Theme.mutedTextColor; font.family: "Inter"; font.pixelSize: 11 }
                        Text { text: modelData.v; color: Theme.textColor; font.family: "Inter"; font.pixelSize: 13; font.weight: Font.DemiBold
                               Layout.fillWidth: true; elide: Text.ElideRight }
                    }
                }
            }
        }
    }

    // ---- details list ----
    Text { text: qsTr("Details"); color: Theme.mutedTextColor; font.family: "Inter"; font.pixelSize: 12; font.weight: Font.DemiBold; Layout.leftMargin: 4 }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: det.implicitHeight
        radius: Theme.cornerRadius; color: pg.tile; clip: true
        ColumnLayout {
            id: det
            anchors.left: parent.left; anchors.right: parent.right
            spacing: 0
            Repeater {
                id: detRep
                model: [
                    { k: qsTr("Device name"), v: SystemInfo.hostname },
                    { k: qsTr("User"), v: SystemInfo.fullName + " (" + SystemInfo.userName + ")" },
                    { k: qsTr("Operating system"), v: SystemInfo.osName },
                    { k: qsTr("Kernel"), v: SystemInfo.kernel },
                    { k: qsTr("Architecture"), v: SystemInfo.architecture },
                    { k: qsTr("Desktop"), v: SystemInfo.desktop },
                    { k: qsTr("Session"), v: SystemInfo.session },
                    { k: qsTr("Qt version"), v: SystemInfo.qtVersion },
                    { k: qsTr("tDE version"), v: SystemInfo.tdeVersion + " (" + SystemInfo.tdeBuild + ")" },
                    { k: qsTr("Developer"), v: "tCorporation" },
                    { k: qsTr("License"), v: "GPL-3.0" }
                ]
                delegate: Item {
                    id: dr
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true; implicitHeight: 40
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: 12
                        Text { text: dr.modelData.k; color: Theme.mutedTextColor; font.family: "Inter"; font.pixelSize: 13; Layout.preferredWidth: 150 }
                        Text { text: dr.modelData.v; color: Theme.textColor; font.family: "Inter"; font.pixelSize: 13
                               Layout.fillWidth: true; elide: Text.ElideRight; horizontalAlignment: Text.AlignRight }
                    }
                    Rectangle { visible: dr.index < detRep.count - 1; anchors.bottom: parent.bottom
                                anchors.left: parent.left; anchors.right: parent.right
                                anchors.leftMargin: 16; height: 1; color: pg.line }
                }
            }
        }
    }

    // ---- actions ----
    RowLayout {
        Layout.fillWidth: true; spacing: 10
        Repeater {
            model: [
                { t: pg.copied ? qsTr("Copied!") : qsTr("Copy system info"), primary: true, act: "copy" },
                { t: qsTr("Website"), primary: false, act: "web" },
                { t: qsTr("Source code"), primary: false, act: "src" }
            ]
            delegate: Rectangle {
                id: btn
                required property var modelData
                implicitHeight: 34; implicitWidth: bl.implicitWidth + 30; radius: Theme.cornerRadius
                color: modelData.primary ? Theme.accentColor : (bm.containsMouse ? Qt.rgba(0.5, 0.5, 0.5, 0.25) : pg.tile)
                Text { id: bl; anchors.centerIn: parent; text: btn.modelData.t; font.family: "Inter"; font.pixelSize: 12; font.weight: Font.Medium
                       color: btn.modelData.primary ? "white" : Theme.textColor }
                MouseArea {
                    id: bm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (btn.modelData.act === "copy") { SystemInfo.copyToClipboard(SystemInfo.summaryText()); pg.copied = true; copiedReset.restart() }
                        else if (btn.modelData.act === "web") Qt.openUrlExternally("https://techdesktopenvironment.github.io")
                        else Qt.openUrlExternally("https://github.com/techmediaYT/techdesktopenvironment")
                    }
                }
            }
        }
        Item { Layout.fillWidth: true }
    }
    Text { text: qsTr("tDE is in early development — some integrations are still being built."); color: Theme.mutedTextColor
           font.family: "Inter"; font.pixelSize: 11; Layout.bottomMargin: 8 }
}
