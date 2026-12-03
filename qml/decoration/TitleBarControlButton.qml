import QtQuick

// One minimize/maximize/close button. Every real desktop (GNOME,
// Windows, macOS) gives these three identical button geometry and a
// consistent hover affordance -- this is what the previous bare-glyph
// implementation (a plain Rectangle dash, a bordered square, a plain
// Text glyph, three different sizes with no background at all) was
// missing, which read as a rough mock rather than a real titlebar.
Item {
    id: button

    property string glyph: ""
    property color foregroundColor: "white"
    // Close gets the standard universal red hover treatment every
    // mainstream desktop uses for this one button specifically --
    // distinguishing "this one ends the app" from the other two, which
    // are both reversible/non-destructive.
    property bool isClose: false

    signal clicked()

    // Fixed, equal size for all three buttons -- this uniformity (not
    // any single button's own size) is the main visible fix: previously
    // each control had an entirely different implicit size (16x2,
    // 14x14, a bare 16px glyph with no box at all).
    implicitWidth: 32
    implicitHeight: 28

    Rectangle {
        anchors.fill: parent
        radius: 4
        color: {
            if (!mouseArea.containsMouse) return "transparent"
            if (button.isClose) return "#e0483c"
            return button.foregroundColor === "white" ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(0, 0, 0, 0.08)
        }
        Behavior on color { ColorAnimation { duration: 100 } }

        Text {
            anchors.centerIn: parent
            text: button.glyph
            // White glyph on hover specifically when close is
            // highlighted red -- otherwise the normal foreground color,
            // so the glyph stays legible against either background.
            color: (button.isClose && mouseArea.containsMouse) ? "white" : button.foregroundColor
            font.pixelSize: 14
            font.family: "Inter"
            renderType: Text.NativeRendering
        }
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        onClicked: button.clicked()
    }
}
