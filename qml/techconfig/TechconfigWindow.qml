import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TDE.Techconfig

ApplicationWindow {
    id: root
    width: 1040; height: 720; minimumWidth: 820; minimumHeight: 600
    visible: true
    title: "techconfig — tDE Control Center"
    color: "#17151e"

    property int page: 0
    property var sections: ["Overview", "Appearance", "Wallpaper", "Seasonal", "Components", "Updates", "Reinstall", "Diagnostics", "Session", "Preferences", "Advanced"]
    UpdateController { id: controller }

    function invoke(args) { controller.runCommand(args) }
    function refreshAll() {
        invoke(["diagnostics"])
    }

    Component.onCompleted: refreshAll()

    header: Rectangle {
        height: 76; color: "#211e2a"
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 24; anchors.rightMargin: 24
            Image { source: "qrc:/qt/qml/TDE/Techconfig/assets/icons/tde-logo.png"; sourceSize.width: 58; sourceSize.height: 48; fillMode: Image.PreserveAspectFit }
            ColumnLayout {
                spacing: 2
                Label { text: "techconfig"; color: "#f5f1fa"; font.pixelSize: 23; font.weight: Font.DemiBold }
                Label { text: "tDE Control Center"; color: "#aaa5b7"; font.pixelSize: 12 }
            }
            Item { Layout.fillWidth: true }
            Label { text: controller.running ? "Working…" : "System management"; color: controller.running ? "#d7a8ff" : "#aaa5b7" }
            BusyIndicator { running: controller.running; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
        }
    }

    RowLayout {
        anchors.fill: parent; spacing: 0
        Rectangle {
            Layout.preferredWidth: 218; Layout.fillHeight: true; color: "#1d1a25"
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 12; spacing: 5
                Label { text: "MANAGEMENT"; color: "#81798f"; font.pixelSize: 10; font.bold: true; leftPadding: 12; topPadding: 12; bottomPadding: 8 }
                Repeater {
                    model: root.sections
                    delegate: Button {
                        required property string modelData
                        required property int index
                        Layout.fillWidth: true
                        text: modelData
                        checkable: true; checked: root.page === index
                        enabled: !controller.running
                        onClicked: root.page = index
                        horizontalPadding: 14
                        background: Rectangle {
                            radius: 9
                            color: checked ? "#493653" : (parent.hovered ? "#302b39" : "transparent")
                        }
                        contentItem: Label {
                            text: parent.text
                            color: parent.checked ? "#f7eaff" : "#c2bdcb"
                            verticalAlignment: Text.AlignVCenter
                            leftPadding: 4
                            font.pixelSize: 13
                        }
                    }
                }
                Item { Layout.fillHeight: true }
                Label { text: "Moonlight • tDE"; color: "#756e80"; font.pixelSize: 11; leftPadding: 12; bottomPadding: 10 }
            }
        }

        Rectangle { Layout.fillHeight: true; width: 1; color: "#393342" }

        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0
            ScrollView {
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                StackLayout {
                    width: parent.width
                    currentIndex: root.page

                    // Overview
                    ColumnLayout {
                        width: parent.width; spacing: 18
                        Label { text: "Welcome to tDE"; color: "#f5f1fa"; font.pixelSize: 28; font.weight: Font.DemiBold }
                        Label { text: "Manage your desktop environment from one place."; color: "#aaa5b7"; font.pixelSize: 14 }
                        GridLayout {
                            Layout.fillWidth: true; columns: 2; columnSpacing: 14; rowSpacing: 14
                            Repeater {
                                model: [
                                    ["Installed components", "components"],
                                    ["System diagnostics", "diagnostics"],
                                    ["Desktop session", "session"],
                                    ["Saved preferences", "get"]
                                ]
                                delegate: Rectangle {
                                    required property var modelData
                                    Layout.fillWidth: true; Layout.preferredHeight: 112
                                    radius: 14; color: "#262230"; border.color: "#40394b"
                                    ColumnLayout {
                                        anchors.fill: parent; anchors.margins: 16
                                        Label { text: modelData[0]; color: "#eee9f5"; font.pixelSize: 16; font.weight: Font.DemiBold }
                                        Button { text: "Open"; onClicked: { root.page = modelData[1] === "components" ? 4 : modelData[1] === "diagnostics" ? 7 : modelData[1] === "session" ? 8 : 9; controller.runCommand([modelData[1]]) } }
                                    }
                                }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true; radius: 12; color: "#30283a"; border.color: "#574363"
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 16
                                Label { text: "Command status"; color: "#d9c6eb"; font.bold: true }
                                Label { text: controller.status; color: "#e9e3ef"; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            }
                        }
                    }

                    // Appearance
                    ColumnLayout {
                        width: parent.width; spacing: 16
                        Label { text: "Appearance"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
                        Label { text: "Change the shared tDE appearance preferences."; color: "#aaa5b7" }
                        Rectangle {
                            Layout.fillWidth: true; radius: 12; color: "#262230"; border.color: "#40394b"
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 18
                                Label { text: "Color theme"; color: "#eee9f5"; font.bold: true }
                                RowLayout {
                                    ComboBox { id: themeChoice; model: ["dark", "light", "system"]; currentIndex: 0 }
                                    Button { text: "Apply"; onClicked: invoke(["theme", themeChoice.currentText]) }
                                    Button { text: "Read current"; onClicked: invoke(["theme"]) }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#40394b" }
                                Label { text: "Accent color (hex)"; color: "#eee9f5"; font.bold: true }
                                RowLayout {
                                    TextField { id: accentValue; placeholderText: "#D85BD5"; text: "#D85BD5"; Layout.preferredWidth: 180 }
                                    Button { text: "Apply accent"; onClicked: invoke(["set", "appearance/accent", accentValue.text]) }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#40394b" }
                                Label { text: "Background blur"; color: "#eee9f5"; font.bold: true }
                                RowLayout {
                                    Switch { id: blurSwitch; checked: true }
                                    Label { text: blurSwitch.checked ? "Enabled" : "Disabled"; color: "#c2bdcb" }
                                    Button { text: "Apply"; onClicked: invoke(["set", "appearance/blurEnabled", blurSwitch.checked ? "true" : "false"]) }
                                }
                                Button { text: "Read all appearance preferences"; onClicked: invoke(["get"]) }
                            }
                        }
                    }

                    // Wallpaper
                    ColumnLayout {
                        width: parent.width; spacing: 16
                        Label { text: "Wallpaper"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
                        Label { text: "Choose one of the bundled wallpapers or enter an absolute image path."; color: "#aaa5b7"; wrapMode: Text.WordWrap }
                        Rectangle {
                            Layout.fillWidth: true; radius: 12; color: "#262230"; border.color: "#40394b"
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 18
                                Label { text: "Built-in wallpapers"; color: "#eee9f5"; font.bold: true }
                                RowLayout {
                                    Button { text: "Moonlight"; onClicked: invoke(["wallpaper", "moonlight"]) }
                                    Button { text: "Dusk"; onClicked: invoke(["wallpaper", "dusk"]) }
                                    Button { text: "Aurora"; onClicked: invoke(["wallpaper", "aurora"]) }
                                }
                                Label { text: "Custom image"; color: "#eee9f5"; font.bold: true }
                                TextField { id: wallpaperPath; Layout.fillWidth: true; placeholderText: "/absolute/path/to/image.png" }
                                Button { text: "Apply custom wallpaper"; onClicked: invoke(["wallpaper", wallpaperPath.text]) ; enabled: wallpaperPath.text.length > 0 }
                                Button { text: "Show current wallpaper"; onClicked: invoke(["wallpaper"]) }
                            }
                        }
                    }

                    // Seasonal
                    ColumnLayout {
                        width: parent.width; spacing: 16
                        Label { text: "Seasonal themes"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
                        Label { text: "Seasonal appearance is opt-in. The CLI currently stores the enable flag and selected theme."; color: "#aaa5b7"; wrapMode: Text.WordWrap }
                        Rectangle {
                            Layout.fillWidth: true; radius: 12; color: "#262230"; border.color: "#40394b"
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 18
                                RowLayout {
                                    Label { text: "Enable seasonal themes"; color: "#eee9f5"; font.bold: true; Layout.fillWidth: true }
                                    Switch { id: seasonalSwitch }
                                }
                                Button { text: "Apply enable setting"; onClicked: invoke(["set", "seasonal/enabled", seasonalSwitch.checked ? "true" : "false"]) }
                                Label { text: "Selected seasonal theme"; color: "#eee9f5"; font.bold: true }
                                ComboBox { id: seasonalChoice; model: ["new-year", "christmas", "tde-anniversary", "tos-release"]; Layout.fillWidth: true }
                                Button { text: "Apply theme"; onClicked: invoke(["set", "seasonal/theme", seasonalChoice.currentText]) }
                                Button { text: "Read seasonal preferences"; onClicked: invoke(["get"]) }
                                Label { text: "Automatic calendar scheduling and the date override are not yet exposed by the current CLI."; color: "#d3b9e8"; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            }
                        }
                    }

                    // Components
                    ColumnLayout {
                        width: parent.width; spacing: 16
                        Label { text: "Components"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
                        Label { text: "Inspect installed components and launch tDE applications."; color: "#aaa5b7" }
                        RowLayout {
                            ComboBox { id: launchChoice; model: ["settings", "about", "clock", "files", "terminal", "dock", "topbar", "wallpaper", "compositor"]; Layout.fillWidth: true }
                            Button { text: "Launch"; onClicked: invoke(["launch", launchChoice.currentText]) }
                            Button { text: "Refresh"; onClicked: invoke(["components"]) }
                        }
                        Button { text: "Show component status"; onClicked: invoke(["components"]) }
                    }

                    // Updates
                    ColumnLayout {
                        width: parent.width; spacing: 16
                        Label { text: "Software updates"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
                        Label { text: "The current Git backend rebuilds and installs the shared tDE set. Package repositories are not published yet."; color: "#aaa5b7"; wrapMode: Text.WordWrap }
                        Rectangle {
                            Layout.fillWidth: true; radius: 12; color: "#262230"; border.color: "#40394b"
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 18
                                Label { text: "Update target"; color: "#eee9f5"; font.bold: true }
                                ComboBox { id: updateComponent; model: ["techDE", "techCompositor", "techDM", "tde-daemon", "tde-dock", "tde-topbar", "tde-wallpaper", "tsettings", "about-tde", "tclock", "tfiles", "tterminal"]; Layout.fillWidth: true }
                                RowLayout {
                                    Button { text: "Update from GitHub"; enabled: !controller.running; onClicked: controller.startUpdate("git", updateComponent.currentText) }
                                    Button { text: "APT unavailable"; enabled: false }
                                    Button { text: "DNF unavailable"; enabled: false }
                                }
                            }
                        }
                    }

                    // Reinstall
                    ColumnLayout {
                        width: parent.width; spacing: 16
                        Label { text: "Reinstall"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
                        Label { text: "Reinstalling techDE currently rebuilds the complete tDE install set. A full tOS reinstall is not implemented by techconfig."; color: "#d3b9e8"; wrapMode: Text.WordWrap }
                        Rectangle {
                            Layout.fillWidth: true; radius: 12; color: "#262230"; border.color: "#40394b"
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 18
                                Label { text: "Component"; color: "#eee9f5"; font.bold: true }
                                ComboBox { id: reinstallComponent; model: ["techDE"]; Layout.fillWidth: true }
                                Button { text: "Reinstall selected component…"; onClicked: reinstallDialog.open() }
                                Button { text: "Full tOS reinstall (not available)"; enabled: false }
                            }
                        }
                    }

                    // Diagnostics
                    ColumnLayout {
                        width: parent.width; spacing: 16
                        Label { text: "Diagnostics"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
                        Label { text: "Inspect the current tDE environment and installed binaries."; color: "#aaa5b7" }
                        Button { text: "Run diagnostics"; onClicked: invoke(["diagnostics"]) }
                        Button { text: "List components"; onClicked: invoke(["components"]) }
                        Button { text: "Show version"; onClicked: invoke(["version"]) }
                    }

                    // Session
                    ColumnLayout {
                        width: parent.width; spacing: 16
                        Label { text: "Session"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
                        Label { text: "Current desktop session details."; color: "#aaa5b7" }
                        Button { text: "Inspect session"; onClicked: invoke(["session"]) }
                        Button { text: "Run full diagnostics"; onClicked: invoke(["diagnostics"]) }
                    }

                    // Preferences
                    ColumnLayout {
                        width: parent.width; spacing: 16
                        Label { text: "Preferences"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
                        Label { text: "Read, modify, and reset the same preferences used by the CLI."; color: "#aaa5b7"; wrapMode: Text.WordWrap }
                        Button { text: "Read all preferences"; onClicked: invoke(["get"]) }
                        RowLayout {
                            TextField { id: prefKey; placeholderText: "appearance/theme"; Layout.fillWidth: true }
                            TextField { id: prefValue; placeholderText: "dark"; Layout.fillWidth: true }
                            Button { text: "Set"; onClicked: invoke(["set", prefKey.text, prefValue.text]) }
                        }
                        RowLayout {
                            TextField { id: resetKey; placeholderText: "Key to reset (blank = all)"; Layout.fillWidth: true }
                            Button { text: "Reset…"; onClicked: resetDialog.open() }
                        }
                    }

                    // Advanced
                    ColumnLayout {
                        width: parent.width; spacing: 16
                        Label { text: "Advanced CLI"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
                        Label { text: "Run any techconfig command without leaving the control center. Do not include the executable name."; color: "#aaa5b7"; wrapMode: Text.WordWrap }
                        TextField {
                            id: cliInput; Layout.fillWidth: true
                            placeholderText: "e.g. get appearance/theme   •   components   •   launch settings"
                            onAccepted: runAdvanced()
                        }
                        Button { text: "Run command"; enabled: cliInput.text.trim().length > 0 && !controller.running; onClicked: runAdvanced() }
                        Label { text: "For privileged update/reinstall operations, techconfig will request PolicyKit authorization."; color: "#d3b9e8"; wrapMode: Text.WordWrap }
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: "#393342" }
            ColumnLayout {
                Layout.fillWidth: true; spacing: 0
                RowLayout {
                    Layout.fillWidth: true; Layout.leftMargin: 18; Layout.rightMargin: 18; Layout.topMargin: 10
                    Label { text: controller.status; color: "#c9c2d2"; Layout.fillWidth: true; elide: Text.ElideRight }
                    Button { text: "Clear log"; enabled: !controller.running; onClicked: controller.clearOutput() }
                }
                ScrollView {
                    Layout.fillWidth: true; Layout.preferredHeight: 138; clip: true
                    TextArea {
                        readOnly: true; text: controller.output
                        color: "#d6d1df"; wrapMode: TextEdit.Wrap
                        background: Rectangle { color: "#211e2a" }
                        font.family: "monospace"; font.pixelSize: 11
                    }
                }
            }
        }
    }

    function runAdvanced() {
        var args = cliInput.text.trim().split(/\\s+/)
        if (args.length && args[0] === "techconfig") args.shift()
        if (args.length) invoke(args)
    }

    Dialog {
        id: reinstallDialog
        title: "Confirm reinstall"
        modal: true; anchors.centerIn: parent
        standardButtons: Dialog.Yes | Dialog.Cancel
        Label { text: "This operation rebuilds and reinstalls the complete tDE set, not just one isolated binary. Continue?"; wrapMode: Text.WordWrap }
        onAccepted: controller.runCommand(["reinstall", reinstallComponent.currentText, "--yes"])
    }
    Dialog {
        id: resetDialog
        title: "Confirm preference reset"
        modal: true; anchors.centerIn: parent
        standardButtons: Dialog.Yes | Dialog.Cancel
        Label { text: resetKey.text.trim().length ? "Reset " + resetKey.text + "?" : "Reset ALL saved tDE preferences?"; wrapMode: Text.WordWrap }
        onAccepted: resetKey.text.trim().length ? invoke(["reset", resetKey.text.trim()]) : invoke(["reset", "--yes"])
    }
}
