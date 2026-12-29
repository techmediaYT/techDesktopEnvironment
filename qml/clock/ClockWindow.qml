import QtQuick
import QtQuick.Window
import TDEMoonlight.Clock

Window {
    id: root
    visible: true
    width: 360
    height: 440
    minimumWidth: 280
    minimumHeight: 340
    title: qsTr("Clock")
    color: Theme.surfaceColor
    flags: Qt.Window | Qt.FramelessWindowHint

    TitleBar {
        width: parent.width
        title: root.title
        targetWindow: root
        backgroundColor: root.color
        cornerRadius: Theme.cornerRadius
        iconSource: "image://icontheme/tclock?accent=" + Theme.accentColor.toString().replace("#", "")
    }

    property date now: new Date()
    Timer { interval: 1000; running: true; repeat: true; onTriggered: root.now = new Date() }

    Column {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: 18
        spacing: 14
        Image {
            width: 240; height: 240
            anchors.horizontalCenter: parent.horizontalCenter
            sourceSize: Qt.size(480, 480)
            cache: false
            source: "image://icontheme/tclock?accent=" + Theme.accentColor.toString().replace("#", "")
                    + "&minute=" + Math.floor(root.now.getTime() / 60000)
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: Qt.formatTime(root.now, "HH:mm:ss")
            color: Theme.textColor; font.pixelSize: 40; font.weight: Font.DemiBold
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: Qt.formatDate(root.now, Qt.locale(), Locale.LongFormat)
            color: Theme.mutedTextColor; font.pixelSize: 15
        }
    }
}
