import QtQuick
import TDEMoonlight.TopBar

// Generic rounded pill, used for both the clock and the notification
// pill in the top bar. Despite the "pill" name/history, per the actual
// mockup (Affinity's own "9%" corner-radius readout on these shapes)
// this is a modest, mostly-square corner -- not the fully-rounded
// stadium shape the name and the old default (height/2) implied.
Rectangle {
    id: pill

    property alias label: pillText.text
    property color textColor: "white"
    property bool isDarkBackground: true
    property real backgroundOpacity: 1.0
    // Translucent (not opacity:0.85, which also faded the text) so the
    // compositor blur behind the pill is actually visible.
    property color pillColor: isDarkBackground ? Qt.rgba(0.23, 0.23, 0.23, 0.55 * backgroundOpacity)
                                               : Qt.rgba(0.96, 0.96, 0.96, 0.6 * backgroundOpacity)
    property real pillRadius: Theme.cornerRadius
    property real fontPixelSize: 15

    readonly property int horizontalPadding: 18

    implicitWidth: pillText.implicitWidth + horizontalPadding * 2
    implicitHeight: 40
    radius: pillRadius
    color: pillColor
    Component.onCompleted: LayerShellHelper.trackBlur(pill, Math.min(pillRadius, height / 2))

    Text {
        id: pillText
        anchors.centerIn: parent
        color: pill.textColor
        font.pixelSize: pill.fontPixelSize
        font.weight: Font.Medium
        font.family: "Inter"
    }

    MouseArea {
        anchors.fill: parent
        onClicked: {
            // Will open the notification center popup once that surface
            // exists. Left as a no-op hook for now.
        }
    }
}
