import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import TDEMoonlight.Terminal

Window {
    id: root
    visible: true
    width: 820; height: 520
    minimumWidth: 420; minimumHeight: 240
    title: qsTr("Terminal")
    color: "#141220"
    flags: Qt.Window | Qt.FramelessWindowHint

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        TitleBar {
            Layout.fillWidth: true
            title: root.title
            targetWindow: root
            backgroundColor: root.color
            cornerRadius: Theme.cornerRadius
            iconSource: "image://icontheme/tterminal?accent=" + Theme.accentColor.toString().replace("#", "")
        }
        Terminal {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 8
            focus: true
            accent: Theme.accentColor
            onExited: root.close()
        }
    }
}
