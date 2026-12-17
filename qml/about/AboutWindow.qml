import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import TDEMoonlight.About

// Matches tDE-Moonlight-Interface-AppBar.png: dark window, standard tDE
// titlebar ("About tDE...", minimize/maximize/close), and a purple-to-
// magenta gradient body with the product name and developer credit
// centered on it.
Window {
    id: aboutRoot
    // Unlike TopBar.qml/Dock.qml, this is a plain application window,
    // not a layer-shell surface -- there's no C++ code in
    // src/about-tde/main.cpp calling window->show() after some later
    // setup step, so nothing else will ever make this window visible
    // if this property doesn't. Its earlier omission (copied from the
    // layer-shell windows' pattern without also copying the show()
    // call those windows' own main.cpp performs) meant the app ran
    // and sat in its event loop with a perfectly valid but invisible
    // window -- no crash, no error, just nothing on screen.
    visible: true
    width: 900
    height: 560
    minimumWidth: 480
    minimumHeight: 320
    // Acrylic-style translucency for tDE-native app windows: the
    // window's own background carries real alpha (black at ~60% opacity
    // here, within the requested 50-70% range) so the compositor blur
    // requested in main.cpp (applyPanelBlur) has something to actually
    // show through -- a fully opaque color would make the blur request
    // invisible even though it's still being sent.
    color: Qt.rgba(0, 0, 0, 0.6)
    title: qsTr("About tDE...")
    flags: Qt.Window | Qt.FramelessWindowHint

    // Workaround for a confirmed bug: at initial floating size, the
    // ColumnLayout below renders too small for the actual window
    // surface, leaving a black void around it, even though the QML
    // layout itself is correct -- confirmed by maximizing the window,
    // which renders correctly every time. A maximize-then-restore
    // cycle immediately on first show forces Qt to recompute the real
    // geometry the same way a user's own maximize does. This masks the
    // bug rather than fixing its actual cause (unknown -- possibly a
    // FramelessWindowHint-specific Qt/QPA quirk on initial frameless
    // geometry), so if a future Qt version fixes the underlying issue,
    // this becomes a harmless no-op flicker rather than something that
    // needs to be ripped out urgently.
    Component.onCompleted: {
        restoreSizeTimer.start()
    }
    // Nudge the size by 1px and back instead of maximize+restore: a maximize
    // request made techCompositor answer with a 0x0 maximized configure, which
    // Qt rejects ("Configure event with maximized or fullscreen state contains
    // invalid width: 0"), leaving the window mis-sized and deaf to input.
    property int nudgeW: 0
    property int nudgeH: 0
    Timer {
        id: restoreSizeTimer
        interval: 1
        onTriggered: {
            aboutRoot.nudgeW = aboutRoot.width
            aboutRoot.nudgeH = aboutRoot.height
            aboutRoot.width = aboutRoot.nudgeW + 1
            aboutRoot.height = aboutRoot.nudgeH + 1
            nudgeBackTimer.start()
        }
    }
    Timer {
        id: nudgeBackTimer
        interval: 16
        onTriggered: {
            aboutRoot.width = aboutRoot.nudgeW
            aboutRoot.height = aboutRoot.nudgeH
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TitleBar {
            id: titleBar
            Layout.fillWidth: true
            title: aboutRoot.title
            targetWindow: aboutRoot
            backgroundColor: aboutRoot.color
            cornerRadius: Theme.cornerRadius
            // Real icon (provided asset, assets/icons/about-tde.png --
            // see CMakeLists.txt's RESOURCES entry for about-tde)
            // instead of TitleBar's own generic gradient-square
            // fallback.
            iconSource: "qrc:/qt/qml/TDEMoonlight/About/assets/icons/about-tde.png"
        }

        // Gradient body -- colors sampled from the mockup (purple on
        // the left grading to magenta/pink on the right).
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 16
            radius: Theme.cornerRadius
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#9b1fd6" }
                GradientStop { position: 0.55; color: "#c92be0" }
                GradientStop { position: 1.0; color: "#e055e8" }
            }

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 8

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("techDesktopEnvironment")
                    color: "#1a1a1a"
                    font.family: "Inter"
                    font.pixelSize: 42
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Developed by tCorporation")
                    color: "#1a1a1a"
                    opacity: 0.75
                    font.family: "Inter"
                    font.pixelSize: 20
                }

                // Real build metadata, from CMake-injected compile
                // definitions (see src/about-tde/main.cpp) -- not shown
                // in the original mockup, added below the credit line
                // since "version info, build release, etc" was
                // explicitly asked for.
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 24
                    text: qsTr("Version %1").arg(tdeVersionString)
                    color: "#1a1a1a"
                    opacity: 0.6
                    font.family: "Inter"
                    font.pixelSize: 14
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Build %1").arg(tdeBuildInfo)
                    color: "#1a1a1a"
                    opacity: 0.6
                    font.family: "Inter"
                    font.pixelSize: 14
                }
            }
        }
    }
}
