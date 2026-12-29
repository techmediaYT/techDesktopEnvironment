import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Controls
import TDEMoonlight.Files

Window {
    id: root
    visible: true
    width: 920; height: 600
    minimumWidth: 560; minimumHeight: 360
    title: qsTr("Files")
    color: Theme.surfaceColor
    flags: Qt.Window | Qt.FramelessWindowHint

    property string selected: ""
    readonly property color tint: Qt.rgba(Theme.accentColor.r, Theme.accentColor.g, Theme.accentColor.b, 0.24)
    Connections { target: Files; function onPathChanged() { root.selected = "" } }

    function ask(heading, value, action) {
        prompt.title = heading
        prompt.action = action
        field.text = value
        prompt.open()
        field.forceActiveFocus()
        field.selectAll()
    }

    Shortcut { sequence: "Alt+Left"; onActivated: Files.back() }
    Shortcut { sequence: "Alt+Up"; onActivated: Files.up() }
    Shortcut { sequence: "Ctrl+H"; onActivated: Files.showHidden = !Files.showHidden }
    Shortcut { sequence: "Delete"; enabled: root.selected !== "" && !prompt.visible && !pathField.activeFocus; onActivated: { Files.trash(root.selected); root.selected = "" } }
    Shortcut { sequence: "F2"; enabled: root.selected !== ""; onActivated: root.ask(qsTr("Rename"), root.selected, n => Files.rename(root.selected, n)) }

    readonly property color control: Theme.effectiveLight ? "#e4e2ec" : "#34323f"

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        palette.button: root.control
        palette.buttonText: Theme.textColor
        palette.base: root.control
        palette.text: Theme.textColor
        palette.mid: root.control
        palette.highlight: Theme.accentColor
        TitleBar {
            Layout.fillWidth: true
            title: root.title
            targetWindow: root
            backgroundColor: root.color
            cornerRadius: Theme.cornerRadius
            iconSource: "image://icontheme/tfiles?accent=" + Theme.accentColor.toString().replace("#", "")
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 10
            spacing: 6
            Button { text: "‹"; enabled: Files.canGoBack; onClicked: Files.back() }
            Button { text: "↑"; enabled: Files.path !== "/"; onClicked: Files.up() }
            TextField {
                id: pathField
                Layout.fillWidth: true
                onAccepted: { Files.go(text); text = Files.path; focus = false }
                Component.onCompleted: text = Files.path
                Connections { target: Files; function onPathChanged() { pathField.text = Files.path } }
            }
            Button { text: qsTr("New folder"); onClicked: root.ask(qsTr("New folder"), qsTr("Untitled"), n => Files.newFolder(n)) }
            Button { text: qsTr("Rename"); enabled: root.selected !== ""; onClicked: root.ask(qsTr("Rename"), root.selected, n => Files.rename(root.selected, n)) }
            Button { text: qsTr("Trash"); enabled: root.selected !== ""; onClicked: { Files.trash(root.selected); root.selected = "" } }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            ListView {
                Layout.preferredWidth: 180
                Layout.fillHeight: true
                Layout.leftMargin: 10
                model: Files.places
                clip: true
                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width; height: 36; radius: Theme.cornerRadius
                    color: Files.path === modelData.path ? root.tint : "transparent"
                    Text { x: 12; anchors.verticalCenter: parent.verticalCenter; text: parent.modelData.name; color: Theme.textColor; font.pixelSize: 14 }
                    MouseArea { anchors.fill: parent; onClicked: Files.go(parent.modelData.path) }
                }
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.rightMargin: 10
                model: Files
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: row
                    required property string name
                    required property bool isDir
                    required property string detail
                    width: ListView.view.width; height: 44; radius: Theme.cornerRadius
                    color: root.selected === name ? root.tint : "transparent"
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 14; spacing: 12
                        // Drawn here so it follows the accent and needs no icon theme.
                        Item {
                            Layout.preferredWidth: 28; Layout.preferredHeight: 28
                            Rectangle { visible: row.isDir; x: 1; y: 4; width: 13; height: 8; radius: 3; color: Qt.darker(Theme.accentColor, 1.25) }
                            Rectangle { visible: row.isDir; x: 1; y: 8; width: 26; height: 17; radius: 4; color: Theme.accentColor }
                            Rectangle { visible: !row.isDir; x: 5; y: 2; width: 18; height: 24; radius: 3; color: "#e9e6f4" }
                            Repeater {
                                model: row.isDir ? 0 : 3
                                Rectangle { required property int index; x: 8; y: 9 + index * 5; width: 12; height: 2; radius: 1; color: "#8c87a3" }
                            }
                        }
                        Text { Layout.fillWidth: true; text: row.name; color: Theme.textColor; font.pixelSize: 14; elide: Text.ElideMiddle }
                        Text { text: row.detail; color: Theme.mutedTextColor; font.pixelSize: 12 }
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: { pathField.focus = false; root.selected = row.name }
                        onDoubleClicked: Files.open(row.name)
                    }
                }
            }
        }
        Text {
            Layout.margins: 8
            text: Files.error
            visible: text !== ""
            color: "#f0506e"
        }
    }

    Dialog {
        id: prompt
        property var action
        anchors.centerIn: parent
        modal: true
        palette.window: Theme.surfaceColor
        palette.windowText: Theme.textColor
        palette.button: root.control
        palette.buttonText: Theme.textColor
        palette.base: root.control
        palette.text: Theme.textColor
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: action(field.text)
        TextField { id: field; implicitWidth: 320; onAccepted: prompt.accept() }
    }
}
