import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TDE.Techconfig
ApplicationWindow {
    width: 760; height: 560; minimumWidth: 620; minimumHeight: 480
    visible: true; title: "techconfig"; color: "transparent"
    UpdateController { id: updater }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 28; spacing: 16
        Image { Layout.alignment: Qt.AlignHCenter; source: "qrc:/qt/qml/TDE/Techconfig/assets/icons/tde-logo.png"; sourceSize.width: 100; sourceSize.height: 70; fillMode: Image.PreserveAspectFit }
        Label { Layout.alignment: Qt.AlignHCenter; text: "techconfig"; color: "#f5f1fa"; font.pixelSize: 26; font.weight: Font.DemiBold }
        Label { Layout.alignment: Qt.AlignHCenter; text: "Manage and maintain your tDE installation"; color: "#aaa5b7" }
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true; radius: 16; color: "#b82b2935"; border.color: "#70454151"
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 22; spacing: 12
                Label { text: "Software updates"; color: "#f5f1fa"; font.pixelSize: 19; font.weight: Font.DemiBold }
                Label { Layout.fillWidth: true; text: "Choose an update source. APT and DNF will be enabled when official package repositories are published."; color: "#bcb7c7"; wrapMode: Text.WordWrap }
                RowLayout {
                    Button { text: "GitHub"; enabled: !updater.running; onClicked: updater.startUpdate("git") }
                    Button { text: "APT"; enabled: false; ToolTip.visible: hovered; ToolTip.text: "Requires the official APT repository" }
                    Button { text: "DNF"; enabled: false; ToolTip.visible: hovered; ToolTip.text: "Requires the official DNF repository" }
                    Item { Layout.fillWidth: true }
                }
                Rectangle { Layout.fillWidth: true; height: 1; color: "#454151" }
                Label { Layout.fillWidth: true; text: updater.running ? "techDE is updating. Do not shut off your computer." : updater.status; color: "#f5f1fa"; font.pixelSize: 15; wrapMode: Text.WordWrap }
                BusyIndicator { running: updater.running; visible: running; Layout.alignment: Qt.AlignHCenter }
                ScrollView { Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                    TextArea { readOnly: true; text: updater.output; color: "#d6d1df"; wrapMode: TextEdit.Wrap; background: Rectangle { color: "#88211f2a"; radius: 8 } }
                }
            }
        }
        Label { Layout.fillWidth: true; text: "Moonlight • tDE system utility"; color: "#777282"; horizontalAlignment: Text.AlignHCenter; font.pixelSize: 12 }
    }
}