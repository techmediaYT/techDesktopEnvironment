import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Effects
import TDEMoonlight.Settings

// tSettings main window: sidebar (search + page list) and a content pane.
// Pages are data-driven (see `pages`); the `id` values match what
// SettingsLauncher passes via `tsettings --page <id>`.
Window {
    id: root
    visible: true
    width: 900
    height: 680
    minimumWidth: 640
    minimumHeight: 420
    title: qsTr("Settings")
    // Transparent window; the rounded, translucent frame below is what
    // the compositor blurs (main.cpp passes Theme.cornerRadius to
    // applyPanelBlur so the blur region has the same rounded corners).
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint

    readonly property color frameColor: Qt.rgba(Theme.surfaceColor.r, Theme.surfaceColor.g, Theme.surfaceColor.b, 0.92)
    readonly property string iconBase: "qrc:/qt/qml/TDEMoonlight/Settings/assets/icons/settings/"

    // Explicit tDE control styling: Qt's Basic fallback can otherwise expose
    // platform/light-style button surfaces despite the application's palette.
    component TDEButton: Button {
        id: control
        implicitHeight: 36
        leftPadding: 14
        rightPadding: 14
        spacing: 7
        palette.buttonText: Theme.textColor
        palette.button: Qt.darker(Theme.surfaceColor, 1.12)
        contentItem: Text {
            text: control.text
            font: control.font
            color: control.enabled ? Theme.textColor : Theme.mutedTextColor
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: Theme.cornerRadius
            color: !control.enabled
                ? Qt.rgba(Theme.textColor.r, Theme.textColor.g, Theme.textColor.b, 0.045)
                : control.down
                    ? Qt.rgba(Theme.accentColor.r, Theme.accentColor.g, Theme.accentColor.b, 0.28)
                    : control.hovered
                        ? Qt.rgba(Theme.accentColor.r, Theme.accentColor.g, Theme.accentColor.b, 0.16)
                        : Qt.rgba(Theme.textColor.r, Theme.textColor.g, Theme.textColor.b, 0.075)
            border.width: 1
            border.color: control.down || control.hovered
                ? Qt.rgba(Theme.accentColor.r, Theme.accentColor.g, Theme.accentColor.b, 0.58)
                : Qt.rgba(Theme.textColor.r, Theme.textColor.g, Theme.textColor.b, 0.11)
        }
    }

    // Same floating-window black-void workaround as AboutWindow.qml.
    Component.onCompleted: {
        restoreSizeTimer.start()
        root.openPage(root.requestedPage)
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
            root.nudgeW = root.width
            root.nudgeH = root.height
            root.width = root.nudgeW + 1
            root.height = root.nudgeH + 1
            nudgeBackTimer.start()
        }
    }
    Timer {
        id: nudgeBackTimer
        interval: 16
        onTriggered: {
            root.width = root.nudgeW
            root.height = root.nudgeH
        }
    }

    property string requestedPage: ""
    property string currentPage: "network"

    // group: section header shown above the first page of that group.
    readonly property var pages: [
        { id: "network", icon: "network", name: qsTr("Network & Wi-Fi"), group: qsTr("Connectivity"),
          desc: qsTr("Wi-Fi networks and Ethernet status"),
          rows: [ { name: qsTr("Wi-Fi"), icon: "wifi" }, { name: qsTr("Ethernet"), icon: "ethernet" },
                  { name: qsTr("VPN"), icon: "vpn" }, { name: qsTr("Hotspot"), icon: "hotspot" } ] },
        { id: "bluetooth", icon: "bluetooth", name: qsTr("Bluetooth"), group: "",
          desc: qsTr("Pair and manage devices"),
          rows: [ { name: qsTr("Bluetooth"), icon: "bluetooth" }, { name: qsTr("Paired devices"), icon: "devices" },
                  { name: qsTr("Nearby devices"), icon: "nearby" } ] },
        { id: "display", icon: "display", name: qsTr("Display"), group: qsTr("System"),
          desc: qsTr("Resolution, scaling, refresh rate and brightness"),
          rows: [ { name: qsTr("Resolution"), icon: "resolution" }, { name: qsTr("Scale"), icon: "scale" },
                  { name: qsTr("Refresh rate"), icon: "refresh" }, { name: qsTr("Night light"), icon: "moon" } ] },
        { id: "display-sharing", icon: "cast", name: qsTr("Screen sharing"), group: "",
          desc: qsTr("Screen sharing integration not available yet"),
          rows: [ { name: qsTr("Mirror display"), icon: "mirror" }, { name: qsTr("Cast to device"), icon: "cast" } ] },
        { id: "sound", icon: "sound", name: qsTr("Sound"), group: "",
          desc: qsTr("Output, input and volume"),
          rows: [ { name: qsTr("Output device"), icon: "speaker" }, { name: qsTr("Input device"), icon: "mic" },
                  { name: qsTr("System volume"), icon: "volume" }, { name: qsTr("Alert sounds"), icon: "bell" } ] },
        { id: "power", icon: "power", name: qsTr("Power & Battery"), group: "",
          desc: qsTr("Battery status and session power actions"),
          rows: [ { name: qsTr("Power mode"), icon: "gauge" }, { name: qsTr("Screen off"), icon: "clock" },
                  { name: qsTr("Suspend"), icon: "sleep" }, { name: qsTr("Battery percentage"), icon: "percent" } ] },
        { id: "appearance", icon: "appearance", name: qsTr("Appearance"), group: qsTr("Personalization"),
          desc: qsTr("Theme, accent, wallpaper and seasonal celebrations"),
          rows: [ { name: qsTr("Theme"), icon: "theme" }, { name: qsTr("Accent colour"), icon: "accent" },
                  { name: qsTr("Wallpaper"), icon: "wallpaper" }, { name: qsTr("Seasonal themes"), icon: "theme" },
                  { name: qsTr("Blur effects"), icon: "blur" } ] },
        { id: "dock", icon: "dock", name: qsTr("Dock & Top bar"), group: "",
          desc: qsTr("Dock size and top bar preferences"),
          rows: [ { name: qsTr("Dock position"), icon: "dockpos" }, { name: qsTr("Icon size"), icon: "iconsize" },
                  { name: qsTr("Auto-hide"), icon: "autohide" }, { name: qsTr("Clock format"), icon: "clock" } ] },
        { id: "switch-user", icon: "user", name: qsTr("Users"), group: qsTr("Accounts"),
          desc: qsTr("User management integration not available yet"),
          rows: [ { name: qsTr("Your account"), icon: "user" }, { name: qsTr("Add user"), icon: "useradd" },
                  { name: qsTr("Automatic login"), icon: "lock" } ] },
        { id: "about", icon: "about", name: qsTr("About"), group: "tDE",
          desc: qsTr("Version and system info"),
          rows: [ { name: qsTr("tDE version"), icon: "tag" }, { name: qsTr("Device name"), icon: "laptop" },
                  { name: qsTr("Check for updates"), icon: "update" } ] }
    ]

    // Wallpaper picker shown at the top of Appearance. Talks to
    // tde-daemon through WallpaperClient; tde-wallpaper reacts and
    // crossfades to the new image.
    Component {
        id: wallpaperPicker
        ColumnLayout {
            spacing: 10

            RowLayout {
                spacing: 10
                Image {
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                    source: root.iconBase + "wallpaper.png"
                    sourceSize: Qt.size(44, 44)
                    smooth: true
                }
                Text {
                    text: qsTr("Wallpaper")
                    color: Theme.textColor
                    font.family: "Inter"
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Repeater {
                    model: WallpaperClient.builtin

                    delegate: Item {
                        id: card
                        required property string modelData
                        readonly property bool selected: WallpaperClient.current === modelData

                        Layout.fillWidth: true
                        Layout.preferredHeight: 142

                        Item {
                            id: maskItem
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.right: parent.right
                            height: 112
                            visible: false
                            layer.enabled: true
                            Rectangle { anchors.fill: parent; radius: Theme.cornerRadius }
                        }
                        Image {
                            id: thumb
                            anchors.fill: maskItem
                            source: WallpaperClient.sourceFor(card.modelData)
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            sourceSize: Qt.size(480, 270)
                            smooth: true
                            visible: false
                        }
                        MultiEffect {
                            anchors.fill: maskItem
                            source: thumb
                            maskEnabled: true
                            maskSource: maskItem
                            opacity: thumbMouse.containsMouse || card.selected ? 1 : 0.8
                        }
                        Rectangle {
                            anchors.fill: maskItem
                            radius: Theme.cornerRadius
                            color: "transparent"
                            border.width: card.selected ? 2 : 0
                            border.color: Theme.accentColor
                        }
                        Text {
                            anchors.top: maskItem.bottom
                            anchors.topMargin: 8
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: WallpaperClient.displayName(card.modelData)
                            color: card.selected ? "white" : Qt.rgba(1, 1, 1, 0.65)
                            font.family: "Inter"
                            font.pixelSize: 12
                            font.weight: card.selected ? Font.DemiBold : Font.Normal
                        }
                        MouseArea {
                            id: thumbMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: WallpaperClient.set(card.modelData)
                        }
                    }
                }
            }
        }
    }


    Component { id: networkControls; ColumnLayout {
        spacing: 12
        id: networkPanel
        property string selectedSsid: ""
        property string selectedSecurity: ""
        RowLayout { Layout.fillWidth: true
            ColumnLayout { Layout.fillWidth: true
                Text { text: qsTr("Wi-Fi"); color: Theme.textColor; font.pixelSize: 15 }
                Text { text: !NetworkStatus.available ? qsTr("NetworkManager unavailable") : !NetworkStatus.wifiHardwareEnabled ? qsTr("Off") : NetworkStatus.wifiConnected ? NetworkStatus.wifiSsid : qsTr("Not connected"); color: Theme.mutedTextColor; font.pixelSize: 12 }
            }
            TDEButton { text: NetworkStatus.scanning ? qsTr("Scanning…") : qsTr("Scan networks"); enabled: NetworkStatus.available && NetworkStatus.wifiHardwareEnabled && !NetworkStatus.scanning; onClicked: NetworkStatus.scanWifi() }
            TDEButton { text: qsTr("Disconnect"); visible: NetworkStatus.wifiConnected; enabled: NetworkStatus.available; onClicked: NetworkStatus.disconnectWifi() }
            Switch { checked: NetworkStatus.wifiHardwareEnabled; enabled: NetworkStatus.available; onToggled: NetworkStatus.wifiHardwareEnabled = checked }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Qt.rgba(1,1,1,0.12) }
        Text { text: qsTr("Available networks"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
        Repeater {
            model: NetworkStatus.wifiNetworks || []
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 48
                radius: Theme.cornerRadius
                color: Qt.rgba(1,1,1,0.06)
                RowLayout { anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 10
                    ColumnLayout { Layout.fillWidth: true; spacing: 2
                        Text { text: modelData.ssid; color: Theme.textColor; font.pixelSize: 13; elide: Text.ElideRight }
                        Text { text: ((modelData.security || "").length ? modelData.security : qsTr("Open network")) + " · " + modelData.signal + "%"; color: Theme.mutedTextColor; font.pixelSize: 11 }
                    }
                    TDEButton { text: qsTr("Select"); onClicked: { networkPanel.selectedSsid = modelData.ssid || ""; networkPanel.selectedSecurity = modelData.security || "" } }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            visible: (networkPanel.selectedSsid || "").length > 0
            spacing: 7
            Text { text: qsTr("Connect to %1").arg(networkPanel.selectedSsid || ""); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
            TextField { id: wifiPassword; Layout.fillWidth: true; visible: (networkPanel.selectedSecurity || "").length > 0; placeholderText: qsTr("Network password"); echoMode: TextInput.Password }
            RowLayout { Layout.fillWidth: true
                TDEButton { text: qsTr("Connect"); enabled: NetworkStatus.available && (networkPanel.selectedSsid || "").length > 0; onClicked: { NetworkStatus.connectWifi(networkPanel.selectedSsid || "", wifiPassword.text); wifiPassword.text = "" } }
                TDEButton { text: qsTr("Cancel"); onClicked: networkPanel.selectedSsid = "" }
            }
        }
        Text { text: NetworkStatus.operationMessage || ""; visible: (NetworkStatus.operationMessage || "").length > 0; color: Theme.mutedTextColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        RowLayout {
            Layout.fillWidth: true
            Text { text: NetworkStatus.ethernetConnected ? qsTr("Ethernet · Connected") : qsTr("Ethernet · Disconnected"); color: Theme.textColor; Layout.fillWidth: true }
            TDEButton { text: NetworkStatus.ethernetConnected ? qsTr("Disconnect") : qsTr("Connect"); enabled: NetworkStatus.available && (NetworkStatus.ethernetDevice || "").length > 0; onClicked: NetworkStatus.toggleEthernet() }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Qt.rgba(1,1,1,0.12) }
        Text { text: qsTr("VPN connections"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
        Repeater {
            model: NetworkStatus.vpnConnections || []
            delegate: RowLayout {
                required property var modelData
                Layout.fillWidth: true
                Text { text: modelData.name; color: Theme.textColor; Layout.fillWidth: true; elide: Text.ElideRight }
                TDEButton { text: modelData.active ? qsTr("Disconnect") : qsTr("Connect"); onClicked: modelData.active ? NetworkStatus.deactivateVpn(modelData.name) : NetworkStatus.activateVpn(modelData.name) }
            }
        }
        Text { visible: (NetworkStatus.vpnConnections || []).length === 0; text: qsTr("No saved VPN profiles. Add VPN connections in your network manager; they will appear here."); color: Theme.mutedTextColor; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        TDEButton { text: qsTr("Refresh network profiles"); onClicked: NetworkStatus.refreshConnections() }
        Rectangle { Layout.fillWidth: true; height: 1; color: Qt.rgba(1,1,1,0.12) }
        Text { text: qsTr("Wi-Fi hotspot"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
        RowLayout {
            Layout.fillWidth: true
            TextField { id: hotspotSsid; Layout.fillWidth: true; placeholderText: qsTr("Network name"); text: "tDE-Hotspot" }
            TextField { id: hotspotPassword; Layout.fillWidth: true; placeholderText: qsTr("Password (8+ characters)"); echoMode: TextInput.Password }
        }
        RowLayout {
            Layout.fillWidth: true
            TDEButton { text: NetworkStatus.hotspotActive ? qsTr("Stop hotspot") : qsTr("Start hotspot"); enabled: NetworkStatus.available && (NetworkStatus.hotspotActive || hotspotPassword.text.length >= 8); onClicked: NetworkStatus.hotspotActive ? NetworkStatus.stopHotspot() : NetworkStatus.startHotspot(hotspotSsid.text, hotspotPassword.text) }
        }
        Text { text: qsTr("VPN and hotspot actions use NetworkManager. Your system may ask for authorization or may not support simultaneous Wi-Fi client and hotspot mode."); color: Theme.mutedTextColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    } }
    Component { id: bluetoothControls; ColumnLayout { spacing: 12
        RowLayout { Layout.fillWidth: true
            ColumnLayout { Layout.fillWidth: true
                Text { text: qsTr("Bluetooth"); color: Theme.textColor; font.pixelSize: 15 }
                Text { text: !BluetoothStatus.available ? qsTr("BlueZ unavailable") : BluetoothStatus.deviceConnected ? BluetoothStatus.connectedDeviceName : BluetoothStatus.powered ? qsTr("On · no connected device") : qsTr("Off"); color: Theme.mutedTextColor; font.pixelSize: 12 }
            }
            TDEButton { text: BluetoothStatus.scanning ? qsTr("Scanning…") : qsTr("Find devices"); enabled: BluetoothStatus.available && BluetoothStatus.powered && !BluetoothStatus.scanning; onClicked: BluetoothStatus.discoverDevices() }
            Switch { checked: BluetoothStatus.powered; enabled: BluetoothStatus.available; onToggled: BluetoothStatus.powered = checked }
        }
        Text { text: qsTr("Nearby devices"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
        Repeater {
            model: BluetoothStatus.devices
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 54
                radius: Theme.cornerRadius
                color: Qt.rgba(1,1,1,0.06)
                RowLayout { anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 8
                    ColumnLayout { Layout.fillWidth: true; spacing: 2
                        Text { text: modelData.name; color: Theme.textColor; font.pixelSize: 13; elide: Text.ElideRight }
                        Text { text: modelData.address; color: Theme.mutedTextColor; font.pixelSize: 11 }
                    }
                    TDEButton { text: qsTr("Pair"); onClicked: BluetoothStatus.pairDevice(modelData.address) }
                    TDEButton { text: qsTr("Connect"); onClicked: BluetoothStatus.connectDevice(modelData.address) }
                }
            }
        }
        Text { text: BluetoothStatus.operationMessage || ""; visible: (BluetoothStatus.operationMessage || "").length > 0; color: Theme.mutedTextColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        Text { text: qsTr("Bluetooth discovery and pairing use bluetoothctl and BlueZ. Some devices require confirmation or a PIN through the system Bluetooth agent."); color: Theme.mutedTextColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    } }
    Component { id: displayControls; ColumnLayout { spacing: 12
        RowLayout { Layout.fillWidth: true
            ColumnLayout { Layout.fillWidth: true
                Text { text: qsTr("Connected displays"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
                Text { text: DisplaySettings.available ? DisplaySettings.message : qsTr("Display configuration backend unavailable"); color: Theme.mutedTextColor; font.pixelSize: 12 }
            }
            TDEButton { text: qsTr("Refresh"); onClicked: DisplaySettings.refresh() }
        }
        ColumnLayout {
            Layout.fillWidth: true
            visible: DisplaySettings.brightnessAvailable
            spacing: 6
            RowLayout { Layout.fillWidth: true
                Text { text: qsTr("Screen brightness"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
                Item { Layout.fillWidth: true }
                Text { text: DisplaySettings.brightnessPercent + "%"; color: Theme.mutedTextColor; font.pixelSize: 12 }
            }
            Slider { Layout.fillWidth: true; from: 1; to: 100; stepSize: 1; value: DisplaySettings.brightnessPercent; onMoved: DisplaySettings.setBrightnessPercent(Math.round(value)) }
        }
        ColumnLayout {
            Layout.fillWidth: true
            visible: DisplaySettings.nightLightAvailable
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                Text { text: qsTr("Night light"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold; Layout.fillWidth: true }
                Switch { checked: DisplaySettings.nightLightEnabled; onToggled: DisplaySettings.setNightLightEnabled(checked) }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: qsTr("Warmer"); color: Theme.mutedTextColor; font.pixelSize: 12 }
                Slider { Layout.fillWidth: true; from: 2700; to: 6500; stepSize: 100; value: DisplaySettings.nightLightTemperature; enabled: DisplaySettings.nightLightEnabled; onMoved: DisplaySettings.setNightLightTemperature(Math.round(value / 100) * 100) }
                Text { text: DisplaySettings.nightLightTemperature + " K"; color: Theme.mutedTextColor; font.pixelSize: 12 }
            }
        }
        Repeater {
            model: DisplaySettings.outputs
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 202
                radius: Theme.cornerRadius
                color: Qt.rgba(1,1,1,0.06)
                ColumnLayout { anchors.fill: parent; anchors.margins: 12; spacing: 8
                    RowLayout { Layout.fillWidth: true
                        Text { text: modelData.name; color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
                        Item { Layout.fillWidth: true }
                        Text { text: modelData.enabled ? qsTr("Enabled") : qsTr("Disabled"); color: Theme.mutedTextColor; font.pixelSize: 11 }
                        Switch { checked: modelData.enabled; onToggled: DisplaySettings.setOutputEnabled(modelData.id, checked) }
                    }
                    Text { text: qsTr("Resolution and refresh rate"); color: Theme.mutedTextColor; font.pixelSize: 12 }
                    ComboBox {
                        Layout.fillWidth: true
                        model: modelData.modes || []
                        currentIndex: Math.max(0, modelData.modes.indexOf(modelData.currentMode))
                        onActivated: DisplaySettings.setMode(modelData.id, currentText)
                        enabled: DisplaySettings.available && (modelData.modes || []).length > 0
                    }
                    RowLayout { Layout.fillWidth: true
                        Text { text: qsTr("Scale"); color: Theme.mutedTextColor; font.pixelSize: 12 }
                        ComboBox {
                            Layout.fillWidth: true
                            model: ["1", "1.25", "1.5", "1.75", "2"]
                            currentIndex: Math.max(0, model.indexOf(String(Number(modelData.scale))))
                            onActivated: DisplaySettings.setScale(modelData.id, currentText)
                        }
                        Text { text: qsTr("Orientation"); color: Theme.mutedTextColor; font.pixelSize: 12 }
                        ComboBox {
                            Layout.fillWidth: true
                            model: DisplaySettings.backend === "kscreen" ? ["normal", "90", "180", "270"] : ["normal", "90", "180", "270", "flipped"]
                            currentIndex: Math.max(0, model.indexOf(modelData.transform))
                            onActivated: DisplaySettings.setTransform(modelData.id, currentText)
                        }
                    }
                }
            }
        }
        Text { text: qsTr("Resolution, refresh rate, scaling, orientation and output enable/disable use wlr-randr on wlroots compositors or kscreen-doctor on KDE Plasma. Night light uses gammastep when installed and supported by the compositor. Brightness requires brightnessctl and supported backlight hardware."); color: Theme.mutedTextColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        Text { text: DisplaySettings.message || ""; visible: (DisplaySettings.message || "").length > 0; color: Theme.mutedTextColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    } }
    Component { id: soundControls; ColumnLayout {
        spacing: 12
        Component.onCompleted: Volume.refreshDevices()
        Text { text: Volume.available ? qsTr("Output volume · %1%").arg(Volume.volumePercent) : qsTr("PipeWire / wpctl unavailable"); color: Theme.textColor; font.pixelSize: 15 }
        Slider { Layout.fillWidth: true; from: 0; to: 100; stepSize: 1; enabled: Volume.available; value: Volume.volumePercent; onMoved: Volume.volumePercent = Math.round(value) }
        RowLayout { Layout.fillWidth: true
            Text { text: Volume.muted ? qsTr("Muted") : qsTr("Sound on"); color: Theme.mutedTextColor }
            Item { Layout.fillWidth: true }
            TDEButton { text: Volume.muted ? qsTr("Unmute") : qsTr("Mute"); enabled: Volume.available; onClicked: Volume.toggleMute() }
        }
        RowLayout { Layout.fillWidth: true
            TDEButton { Layout.fillWidth: true; text: qsTr("− 5%"); enabled: Volume.available; onClicked: Volume.decreaseVolume() }
            TDEButton { Layout.fillWidth: true; text: qsTr("+ 5%"); enabled: Volume.available; onClicked: Volume.increaseVolume() }
        }
        Text { text: qsTr("Output device"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
        ComboBox {
            Layout.fillWidth: true
            model: Volume.outputDevices || []
            textRole: "name"
            currentIndex: { for (let i = 0; i < (Volume.outputDevices || []).length; ++i) if (Volume.outputDevices[i].isDefault) return i; return 0 }
            enabled: (Volume.outputDevices || []).length > 0
            onActivated: Volume.setDefaultOutput(Volume.outputDevices[index].id)
        }
        Text { text: qsTr("Input device"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
        ComboBox {
            Layout.fillWidth: true
            model: Volume.inputDevices || []
            textRole: "name"
            currentIndex: { for (let i = 0; i < (Volume.inputDevices || []).length; ++i) if (Volume.inputDevices[i].isDefault) return i; return 0 }
            enabled: (Volume.inputDevices || []).length > 0
            onActivated: Volume.setDefaultInput(Volume.inputDevices[index].id)
        }
        Text { text: qsTr("Microphone input · %1%").arg(Volume.inputVolumePercent); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
        Slider { Layout.fillWidth: true; from: 0; to: 100; stepSize: 1; enabled: Volume.available; value: Volume.inputVolumePercent; onMoved: Volume.setInputVolumePercent(Math.round(value)) }
        RowLayout {
            Layout.fillWidth: true
            Text { text: Volume.inputMuted ? qsTr("Microphone muted") : qsTr("Microphone active"); color: Theme.mutedTextColor; Layout.fillWidth: true }
            TDEButton { text: Volume.inputMuted ? qsTr("Unmute mic") : qsTr("Mute mic"); enabled: Volume.available; onClicked: Volume.setInputMuted(!Volume.inputMuted) }
        }
        Text { text: qsTr("Application audio"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
        Repeater {
            model: Volume.appStreams || []
            delegate: ColumnLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 3
                RowLayout {
                    Layout.fillWidth: true
                    Text { text: modelData.name; color: Theme.textColor; Layout.fillWidth: true; elide: Text.ElideRight }
                    TDEButton { text: modelData.isMuted ? qsTr("Unmute") : qsTr("Mute"); onClicked: Volume.setApplicationMuted(modelData.id, !modelData.isMuted) }
                }
                Slider { Layout.fillWidth: true; from: 0; to: 150; stepSize: 1; value: modelData.volumePercent === undefined ? 100 : modelData.volumePercent; onMoved: Volume.setApplicationVolume(modelData.id, Math.round(value)) }
            }
        }
        Text { visible: (Volume.appStreams || []).length === 0; text: qsTr("No active application audio streams."); color: Theme.mutedTextColor; font.pixelSize: 12 }
        TDEButton { text: qsTr("Refresh audio devices and apps"); enabled: Volume.available; onClicked: Volume.refreshDevices() }
        Text { text: qsTr("Audio controls use WirePlumber wpctl. Application stream controls appear while apps are playing audio."); color: Theme.mutedTextColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    } }
    Component { id: powerControls; ColumnLayout { spacing: 12
        ColumnLayout {
            Layout.fillWidth: true
            visible: PowerManager.profilesAvailable
            spacing: 6
            Text { text: qsTr("Power mode"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
            ComboBox {
                Layout.fillWidth: true
                model: PowerManager.powerProfiles
                currentIndex: Math.max(0, PowerManager.powerProfiles.indexOf(PowerManager.activeProfile))
                onActivated: PowerManager.setPowerProfile(currentText)
            }
        }
        Text { visible: BatteryMonitor.present; text: BatteryMonitor.charging ? qsTr("Battery · %1% · Charging").arg(BatteryMonitor.percentage) : qsTr("Battery · %1%").arg(BatteryMonitor.percentage); color: Theme.textColor; font.pixelSize: 15 }
        Text { text: PowerManager.available ? qsTr("Power actions") : qsTr("systemd-logind unavailable"); color: Theme.textColor; font.pixelSize: 15 }
        GridLayout { Layout.fillWidth: true; columns: 2
            TDEButton { Layout.fillWidth: true; text: qsTr("Suspend"); enabled: PowerManager.canSuspend; onClicked: { confirmPower.action = "suspend"; confirmPower.title = qsTr("Suspend this session?"); confirmPower.open() } }
            TDEButton { Layout.fillWidth: true; text: qsTr("Hibernate"); enabled: PowerManager.canHibernate; onClicked: { confirmPower.action = "hibernate"; confirmPower.title = qsTr("Hibernate this system?"); confirmPower.open() } }
            TDEButton { Layout.fillWidth: true; text: qsTr("Restart"); enabled: PowerManager.canReboot; onClicked: { confirmPower.action = "reboot"; confirmPower.title = qsTr("Restart this system?"); confirmPower.open() } }
            TDEButton { Layout.fillWidth: true; text: qsTr("Shut down"); enabled: PowerManager.canPowerOff; onClicked: { confirmPower.action = "poweroff"; confirmPower.title = qsTr("Shut down this system?"); confirmPower.open() } }
            TDEButton { Layout.fillWidth: true; text: qsTr("Log out"); enabled: PowerManager.canLock; onClicked: { confirmPower.action = "logout"; confirmPower.title = qsTr("Log out of this session?"); confirmPower.open() } }
            TDEButton { Layout.fillWidth: true; text: qsTr("Lock session"); enabled: PowerManager.canLock; onClicked: { confirmPower.action = "lock"; confirmPower.title = qsTr("Lock this session?"); confirmPower.open() } }
        }
        ColumnLayout {
            Layout.fillWidth: true
            visible: PowerManager.idleActionsAvailable
            spacing: 7
            Rectangle { Layout.fillWidth: true; height: 1; color: Qt.rgba(1,1,1,0.12) }
            Text { text: qsTr("Automatic session actions"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
            Text { text: qsTr("Lock after inactivity"); color: Theme.mutedTextColor; font.pixelSize: 12 }
            ComboBox {
                Layout.fillWidth: true
                model: [{label:qsTr("Never"),seconds:0},{label:qsTr("1 minute"),seconds:60},{label:qsTr("5 minutes"),seconds:300},{label:qsTr("10 minutes"),seconds:600},{label:qsTr("15 minutes"),seconds:900},{label:qsTr("30 minutes"),seconds:1800},{label:qsTr("1 hour"),seconds:3600}]
                textRole: "label"
                currentIndex: { for (let i=0;i<model.length;++i) if (model[i].seconds===PowerManager.idleLockSeconds) return i; return 0 }
                onActivated: PowerManager.setIdleTimeouts(model[index].seconds, PowerManager.screenOffSeconds)
            }
            Text { text: qsTr("Turn off display after inactivity"); color: Theme.mutedTextColor; font.pixelSize: 12; visible: PowerManager.screenOffAvailable }
            ComboBox {
                Layout.fillWidth: true
                visible: PowerManager.screenOffAvailable
                model: [{label:qsTr("Never"),seconds:0},{label:qsTr("1 minute"),seconds:60},{label:qsTr("5 minutes"),seconds:300},{label:qsTr("10 minutes"),seconds:600},{label:qsTr("15 minutes"),seconds:900},{label:qsTr("30 minutes"),seconds:1800}]
                textRole: "label"
                currentIndex: { for (let i=0;i<model.length;++i) if (model[i].seconds===PowerManager.screenOffSeconds) return i; return 0 }
                onActivated: PowerManager.setIdleTimeouts(PowerManager.idleLockSeconds, model[index].seconds)
            }
            Text { text: qsTr("These timers use swayidle; display blanking also requires wlopm. They apply to the current Wayland session and may not be available under every compositor."); color: Theme.mutedTextColor; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        }
        Dialog {
            id: confirmPower
            property string action: ""
            modal: true
            standardButtons: Dialog.Yes | Dialog.No
            onAccepted: {
                if (action === "suspend") PowerManager.suspend()
                else if (action === "hibernate") PowerManager.hibernate()
                else if (action === "reboot") PowerManager.reboot()
                else if (action === "poweroff") PowerManager.powerOff()
                else if (action === "logout") PowerManager.logOut()
                else if (action === "lock") PowerManager.lockSession()
            }
        }
        Text { text: qsTr("Power actions use systemd-logind; power modes use power-profiles-daemon when installed. Battery state is read from Linux sysfs."); color: Theme.mutedTextColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    } }

    Component { id: displaySharingNotice; ColumnLayout {
        spacing: 10
        Text { text: qsTr("Screen sharing and wireless display"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        Text { text: qsTr("Installed screen-sharing and wireless-display applications"); color: Theme.mutedTextColor; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        Repeater {
            model: ScreenSharing.tools
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 76
                radius: Theme.cornerRadius
                color: Qt.rgba(1,1,1,0.06)
                RowLayout {
                    anchors.fill: parent; anchors.margins: 10
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 3
                        Text { text: modelData.name; color: Theme.textColor; font.pixelSize: 13; font.weight: Font.DemiBold }
                        Text { text: modelData.description; color: Theme.mutedTextColor; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                    }
                    TDEButton { text: qsTr("Open"); onClicked: ScreenSharing.launch(modelData.binary) }
                }
            }
        }
        Text { text: ScreenSharing.message; color: Theme.mutedTextColor; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        TDEButton { text: qsTr("Rescan installed applications"); onClicked: ScreenSharing.refresh() }
        Text { text: qsTr("Actual screen capture permissions are still handled by xdg-desktop-portal and your compositor. tSettings only launches installed, user-selected sharing applications."); color: Theme.mutedTextColor; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    } }
    Component { id: accountsControls; ColumnLayout {
        spacing: 12
        Text { text: Accounts.available ? qsTr("User accounts") : qsTr("AccountsService unavailable"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        Repeater {
            model: Accounts.users.filter(function(user) { return !user.systemAccount })
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 66
                radius: Theme.cornerRadius
                color: Qt.rgba(1,1,1,0.06)
                RowLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 8
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 2
                        Text { text: (modelData.realName || "").length ? modelData.realName : (modelData.name || ""); color: Theme.textColor; font.pixelSize: 13; font.weight: Font.DemiBold }
                        Text { text: modelData.name + (modelData.accountType === 1 ? qsTr(" · Administrator") : qsTr(" · Standard")) + (modelData.locked ? qsTr(" · Locked") : ""); color: Theme.mutedTextColor; font.pixelSize: 11 }
                    }
                    TDEButton { text: modelData.locked ? qsTr("Unlock") : qsTr("Lock"); enabled: Accounts.available && !modelData.current; onClicked: Accounts.setLocked(modelData.path, !modelData.locked) }
                    TDEButton { text: qsTr("Delete"); enabled: Accounts.available && !modelData.current; onClicked: { deleteAccountDialog.targetPath = modelData.path; deleteAccountDialog.open() } }
                }
            }
        }
        Text { text: qsTr("Create an account"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
        TextField { id: newUserName; Layout.fillWidth: true; placeholderText: qsTr("Username (lowercase)") }
        TextField { id: newUserRealName; Layout.fillWidth: true; placeholderText: qsTr("Full name") }
        TextField { id: newUserPassword; Layout.fillWidth: true; placeholderText: qsTr("Temporary password (8+ characters)"); echoMode: TextInput.Password }
        CheckBox { id: newUserAdmin; text: qsTr("Administrator account") }
        TDEButton {
            text: qsTr("Create user")
            enabled: Accounts.available && newUserName.text.length > 0 && newUserPassword.text.length >= 8
            onClicked: {
                Accounts.createUser(newUserName.text, newUserRealName.text, newUserPassword.text, newUserAdmin.checked)
                newUserPassword.text = ""
                Accounts.refresh()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Text { text: Accounts.message; color: Theme.mutedTextColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            TDEButton { text: qsTr("Refresh"); enabled: Accounts.available; onClicked: Accounts.refresh() }
        }
        Text { text: qsTr("Account creation, locking and deletion use AccountsService and system authorization. The current account cannot be locked or deleted here. Deleting a user preserves their home folder."); color: Theme.mutedTextColor; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        Dialog {
            id: deleteAccountDialog
            property string targetPath: ""
            title: qsTr("Delete user account?")
            modal: true
            standardButtons: Dialog.Ok | Dialog.Cancel
            onAccepted: Accounts.deleteUser(targetPath, false)
            Text { text: qsTr("This removes the account but keeps its home directory and personal files."); color: Theme.textColor; wrapMode: Text.WordWrap }
        }
    } }
    Component { id: dockControls; ColumnLayout { spacing: 14
        Text { text: qsTr("Dock icon size"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        RowLayout { Layout.fillWidth: true
            Slider { id: dockSizeSlider; Layout.fillWidth: true; from: 36; to: 64; stepSize: 1; value: DesktopPreferences.dockIconSize; onMoved: DesktopPreferences.dockIconSize = Math.round(value) }
            Text { text: DesktopPreferences.dockIconSize + " px"; color: Theme.mutedTextColor; font.pixelSize: 12; Layout.preferredWidth: 48 }
        }
        Text { text: qsTr("Dock spacing"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        RowLayout { Layout.fillWidth: true
            Slider { Layout.fillWidth: true; from: 4; to: 32; stepSize: 1; value: DesktopPreferences.dockSpacing; onMoved: DesktopPreferences.dockSpacing = Math.round(value) }
            Text { text: DesktopPreferences.dockSpacing + " px"; color: Theme.mutedTextColor; font.pixelSize: 12 }
        }
        Text { text: qsTr("The dock icon size is shared with the running dock and updates automatically."); color: Theme.mutedTextColor; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        Text { text: qsTr("Dock background opacity"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        RowLayout { Layout.fillWidth: true
            Slider { Layout.fillWidth: true; from: 10; to: 100; stepSize: 1; value: DesktopPreferences.dockTransparency; onMoved: DesktopPreferences.dockTransparency = Math.round(value) }
            Text { text: DesktopPreferences.dockTransparency + "%"; color: Theme.mutedTextColor; font.pixelSize: 12 }
        }
        CheckBox {
            text: qsTr("Automatically hide the dock")
            checked: DesktopPreferences.dockAutoHide
            onToggled: DesktopPreferences.dockAutoHide = checked
        }
        Text { text: qsTr("The dock retracts toward the bottom edge and reappears when the pointer enters its edge area. Auto-hide also releases the reserved screen space."); color: Theme.mutedTextColor; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        Rectangle { Layout.fillWidth: true; height: 1; color: Qt.rgba(1,1,1,0.12) }
        Text { text: qsTr("Top bar height"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        RowLayout { Layout.fillWidth: true
            Slider { Layout.fillWidth: true; from: 36; to: 96; stepSize: 1; value: DesktopPreferences.topbarHeight; onMoved: DesktopPreferences.topbarHeight = Math.round(value) }
            Text { text: DesktopPreferences.topbarHeight + " px"; color: Theme.mutedTextColor; font.pixelSize: 12 }
        }
        Text { text: qsTr("Top bar background opacity"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        RowLayout { Layout.fillWidth: true
            Slider { Layout.fillWidth: true; from: 10; to: 100; stepSize: 1; value: DesktopPreferences.topbarTransparency; onMoved: DesktopPreferences.topbarTransparency = Math.round(value) }
            Text { text: DesktopPreferences.topbarTransparency + "%"; color: Theme.mutedTextColor; font.pixelSize: 12 }
        }
        CheckBox { text: qsTr("Show clock"); checked: DesktopPreferences.showClock; onToggled: DesktopPreferences.showClock = checked }
        CheckBox { text: qsTr("Show notification summary"); checked: DesktopPreferences.showNotifications; onToggled: DesktopPreferences.showNotifications = checked }
        CheckBox { text: qsTr("Show status indicators"); checked: DesktopPreferences.showStatusIndicators; onToggled: DesktopPreferences.showStatusIndicators = checked }
        CheckBox { text: qsTr("Network indicator"); checked: DesktopPreferences.showNetworkIndicator; onToggled: DesktopPreferences.showNetworkIndicator = checked }
        CheckBox { text: qsTr("Bluetooth indicator"); checked: DesktopPreferences.showBluetoothIndicator; onToggled: DesktopPreferences.showBluetoothIndicator = checked }
        CheckBox { text: qsTr("Battery indicator"); checked: DesktopPreferences.showBatteryIndicator; onToggled: DesktopPreferences.showBatteryIndicator = checked }
        CheckBox { text: qsTr("Volume indicator"); checked: DesktopPreferences.showVolumeIndicator; onToggled: DesktopPreferences.showVolumeIndicator = checked }
        CheckBox { text: qsTr("App overview button"); checked: DesktopPreferences.showOverviewButton; onToggled: DesktopPreferences.showOverviewButton = checked }
        CheckBox { text: qsTr("Show power button"); checked: DesktopPreferences.showPowerButton; onToggled: DesktopPreferences.showPowerButton = checked }
        Text { text: qsTr("Quick settings tiles"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        Text { text: qsTr("Quick settings background opacity"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        RowLayout { Layout.fillWidth: true
            Slider { Layout.fillWidth: true; from: 10; to: 100; stepSize: 1; value: DesktopPreferences.quickSettingsTransparency; onMoved: DesktopPreferences.quickSettingsTransparency = Math.round(value) }
            Text { text: DesktopPreferences.quickSettingsTransparency + "%"; color: Theme.mutedTextColor; font.pixelSize: 12 }
        }
        CheckBox { text: qsTr("Wi-Fi tile"); checked: DesktopPreferences.quickWifi; onToggled: DesktopPreferences.quickWifi = checked }
        CheckBox { text: qsTr("Bluetooth tile"); checked: DesktopPreferences.quickBluetooth; onToggled: DesktopPreferences.quickBluetooth = checked }
        CheckBox { text: qsTr("Ethernet tile"); checked: DesktopPreferences.quickEthernet; onToggled: DesktopPreferences.quickEthernet = checked }
        CheckBox { text: qsTr("Media controls"); checked: DesktopPreferences.quickMedia; onToggled: DesktopPreferences.quickMedia = checked }
        Text { text: qsTr("Top bar clock"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        ComboBox {
            Layout.fillWidth: true
            model: [{value:"12h",label:qsTr("12-hour clock")},{value:"24h",label:qsTr("24-hour clock")}]
            textRole: "label"
            currentIndex: DesktopPreferences.clockFormat === "24h" ? 1 : 0
            onActivated: DesktopPreferences.clockFormat = model[index].value
        }
        CheckBox {
            text: qsTr("Show battery percentage in the top bar")
            checked: DesktopPreferences.showBatteryPercentage
            onToggled: DesktopPreferences.showBatteryPercentage = checked
        }
        Text { text: qsTr("Clock and battery indicator preferences are shared with the running top bar and synchronize automatically."); color: Theme.mutedTextColor; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    } }
    Component { id: appearanceControls; ColumnLayout {
        id: appearancePanel
        spacing: 14
        property real hue: Theme.baseAccentColor.hsvHue < 0 ? 0.62 : Theme.baseAccentColor.hsvHue
        property real saturation: Math.max(0.35, Theme.baseAccentColor.hsvSaturation)
        property real brightness: Math.max(0.55, Theme.baseAccentColor.hsvValue)
        readonly property color pickedColor: Qt.hsva(hue, saturation, brightness, 1)
        readonly property string pickedHex: colorHex(pickedColor)

        Text { text: qsTr("Seasonal themes"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        CheckBox {
            text: qsTr("Enable seasonal themes")
            checked: Theme.seasonalEnabled
            onToggled: Theme.setSeasonalEnabled(checked)
        }
        Text {
            text: qsTr("Optional celebration styling for the desktop. Your normal theme and accent colour are kept unchanged and return when Seasonal is turned off.")
            color: Theme.mutedTextColor
            font.pixelSize: 12
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        ComboBox {
            Layout.fillWidth: true
            enabled: Theme.seasonalEnabled
            model: [
                { id: "new-year", label: qsTr("New Year's") },
                { id: "christmas", label: qsTr("Christmas") },
                { id: "tde-anniversary", label: qsTr("tDE Anniversary") },
                { id: "tos-release", label: qsTr("tOS Release") }
            ]
            textRole: "label"
            currentIndex: {
                for (let i = 0; i < model.length; ++i)
                    if (model[i].id === Theme.seasonalTheme) return i
                return 0
            }
            onActivated: Theme.setSeasonalTheme(model[index].id)
        }
        Text {
            text: Theme.seasonalEnabled
                ? qsTr("Active celebration: %1").arg(Theme.seasonalName)
                : qsTr("Seasonal Off")
            color: Theme.mutedTextColor
            font.pixelSize: 11
        }

        function colorHex(c) {
            function hexByte(v) { return Math.max(0, Math.min(255, Math.round(v * 255))).toString(16).padStart(2, "0") }
            return "#" + hexByte(c.r) + hexByte(c.g) + hexByte(c.b)
        }
        function applyHex(value) {
            var raw = value.trim()
            if (!/^#?[0-9a-fA-F]{6}$/.test(raw)) return
            if (raw.charAt(0) !== "#") raw = "#" + raw
            Theme.setAccent(raw)
            var c = Qt.color(raw)
            hue = c.hsvHue < 0 ? hue : c.hsvHue
            saturation = c.hsvSaturation
            brightness = c.hsvValue
            hueSlider.value = hue
            hexEntry.text = colorHex(c).toUpperCase()
            redEntry.text = Math.round(c.r * 255).toString()
            greenEntry.text = Math.round(c.g * 255).toString()
            blueEntry.text = Math.round(c.b * 255).toString()
        }
        function syncPickedColor() {
            Theme.setAccent(pickedHex)
            hexEntry.text = pickedHex.toUpperCase()
            redEntry.text = Math.round(pickedColor.r * 255).toString()
            greenEntry.text = Math.round(pickedColor.g * 255).toString()
            blueEntry.text = Math.round(pickedColor.b * 255).toString()
        }
        function applyRgb() {
            var r = Number(redEntry.text), g = Number(greenEntry.text), b = Number(blueEntry.text)
            if (!isFinite(r) || !isFinite(g) || !isFinite(b) || r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) return
            applyHex(colorHex(Qt.rgba(r / 255, g / 255, b / 255, 1)))
        }

        Component.onCompleted: {
            hexEntry.text = Theme.accentHex
            redEntry.text = Math.round(Theme.baseAccentColor.r * 255).toString()
            greenEntry.text = Math.round(Theme.baseAccentColor.g * 255).toString()
            blueEntry.text = Math.round(Theme.baseAccentColor.b * 255).toString()
        }

        Text { text: qsTr("Colour theme"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        Rectangle {
            Layout.fillWidth: true
            radius: Theme.cornerRadius
            color: Qt.rgba(Theme.textColor.r, Theme.textColor.g, Theme.textColor.b, 0.045)
            border.color: Qt.rgba(Theme.textColor.r, Theme.textColor.g, Theme.textColor.b, 0.10)
            border.width: 1
            implicitHeight: blurRow.implicitHeight + 20
            RowLayout {
                id: blurRow
                anchors.fill: parent
                anchors.margins: 10
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Text { text: qsTr("System-wide blur"); color: Theme.textColor; font.pixelSize: 13; font.weight: Font.DemiBold }
                    Text { text: qsTr("Controls blur across windows, panels, menus and popups."); color: Theme.mutedTextColor; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                }
                Switch {
                    checked: Theme.blurEnabled
                    onToggled: Theme.setBlurEnabled(checked)
                }
            }
        }
        Text { text: qsTr("Window transparency"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold }
        RowLayout { Layout.fillWidth: true
            Slider { Layout.fillWidth: true; from: 10; to: 100; stepSize: 1; value: DesktopPreferences.windowTransparency; onMoved: DesktopPreferences.windowTransparency = Math.round(value) }
            Text { text: DesktopPreferences.windowTransparency + "%"; color: Theme.mutedTextColor; font.pixelSize: 12; Layout.preferredWidth: 48 }
        }
        Text { text: qsTr("Applies to tApp windows. Window opacity is independent of compositor blur."); color: Theme.mutedTextColor; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        RowLayout { Layout.fillWidth: true; spacing: 8
            Repeater { model: [{id:"dark",label:qsTr("Dark")},{id:"light",label:qsTr("Light")},{id:"system",label:qsTr("System")}]
                delegate: Rectangle { required property var modelData; Layout.fillWidth: true; height: 48; radius: Theme.cornerRadius
                    color: Theme.themeName === modelData.id ? Qt.rgba(Theme.accentColor.r,Theme.accentColor.g,Theme.accentColor.b,0.22) : Qt.rgba(1,1,1,0.07)
                    border.width: Theme.themeName === modelData.id ? 2 : 1; border.color: Theme.themeName === modelData.id ? Theme.accentColor : Qt.rgba(1,1,1,0.08)
                    Text { anchors.centerIn: parent; text: modelData.label; color: Theme.textColor; font.pixelSize: 13 }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Theme.setTheme(modelData.id) }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            radius: Theme.cornerRadius
            color: Qt.rgba(Theme.accentColor.r, Theme.accentColor.g, Theme.accentColor.b, 0.10)
            border.color: Qt.rgba(Theme.accentColor.r, Theme.accentColor.g, Theme.accentColor.b, 0.34)
            border.width: 1
            implicitHeight: 82
            RowLayout {
                anchors.fill: parent; anchors.margins: 12; spacing: 12
                Rectangle { width: 48; height: 48; radius: 14; color: Theme.accentColor
                    Text { anchors.centerIn: parent; text: "t"; color: "#FFFFFF"; font.pixelSize: 27; font.weight: Font.DemiBold }
                }
                ColumnLayout { Layout.fillWidth: true; spacing: 3
                    Text { text: qsTr("Suggested accent"); color: Theme.textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
                    Text {
                        readonly property string wallpaperName: WallpaperClient.current === "aurora" ? qsTr("Aurora") : WallpaperClient.current === "dusk" ? qsTr("Dusk") : qsTr("Moonlight")
                        text: qsTr("A colour picked to complement %1").arg(wallpaperName)
                        color: Theme.mutedTextColor; font.pixelSize: 12
                    }
                }
                Rectangle {
                    width: 30; height: 30; radius: 15
                    color: WallpaperClient.current === "aurora" ? "#55C6D9" : WallpaperClient.current === "dusk" ? "#9876E8" : "#718DFF"
                    border.color: Theme.textColor; border.width: 1
                }
                TDEButton {
                    text: qsTr("Use suggestion")
                    onClicked: {
                        var suggestion = WallpaperClient.current === "aurora" ? "#55C6D9" : WallpaperClient.current === "dusk" ? "#9876E8" : "#718DFF"
                        appearancePanel.applyHex(suggestion)
                    }
                }
            }
        }

        Text { text: qsTr("Choose your own accent"); color: Theme.textColor; font.pixelSize: 15; font.weight: Font.DemiBold; Layout.topMargin: 2 }
        Text { text: qsTr("Pick a hue, then choose its saturation and brightness."); color: Theme.mutedTextColor; font.pixelSize: 12 }

        RowLayout { Layout.fillWidth: true; spacing: 16
            Rectangle {
                Layout.preferredWidth: 250; Layout.preferredHeight: 150
                radius: 8; clip: true
                color: Qt.hsva(appearancePanel.hue, 1, 1, 1)
                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0; color: "#FFFFFF" }
                        GradientStop { position: 1; color: "#00FFFFFF" }
                    }
                }
                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        orientation: Gradient.Vertical
                        GradientStop { position: 0; color: "#00000000" }
                        GradientStop { position: 1; color: "#FF000000" }
                    }
                }
                Rectangle {
                    x: appearancePanel.saturation * (parent.width - width)
                    y: (1 - appearancePanel.brightness) * (parent.height - height)
                    width: 14; height: 14; radius: 7
                    color: "transparent"; border.width: 2; border.color: "#FFFFFF"
                    Rectangle { anchors.centerIn: parent; width: 4; height: 4; radius: 2; color: "#202026" }
                }
                MouseArea {
                    anchors.fill: parent
                    onPressed: (mouse) => updatePoint(mouse)
                    onPositionChanged: (mouse) => { if (pressed) updatePoint(mouse) }
                    function updatePoint(mouse) {
                        appearancePanel.saturation = Math.max(0, Math.min(1, mouse.x / width))
                        appearancePanel.brightness = 1 - Math.max(0, Math.min(1, mouse.y / height))
                        appearancePanel.syncPickedColor()
                    }
                }
            }
            ColumnLayout { Layout.fillWidth: true; spacing: 8
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 42; radius: 8
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.00; color: "#FF0000" }
                        GradientStop { position: 0.17; color: "#FFFF00" }
                        GradientStop { position: 0.33; color: "#00FF00" }
                        GradientStop { position: 0.50; color: "#00FFFF" }
                        GradientStop { position: 0.67; color: "#0000FF" }
                        GradientStop { position: 0.83; color: "#FF00FF" }
                        GradientStop { position: 1.00; color: "#FF0000" }
                    }
                    Rectangle { x: hueSlider.visualPosition * (parent.width - width); y: -3; width: 12; height: parent.height + 6; radius: 6; color: "transparent"; border.width: 2; border.color: "#FFFFFF" }
                    Slider { id: hueSlider; anchors.fill: parent; from: 0; to: 1; value: appearancePanel.hue
                        background: Item {}
                        handle: Item { width: 1; height: 1 }
                        onMoved: { appearancePanel.hue = value; appearancePanel.syncPickedColor() }
                    }
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 42; radius: 8; color: appearancePanel.pickedColor }
                Text { text: appearancePanel.pickedHex.toUpperCase(); color: Theme.mutedTextColor; font.pixelSize: 12; font.family: "monospace" }
            }
        }

        Text { text: qsTr("HEX"); color: Theme.textColor; font.pixelSize: 13; font.weight: Font.DemiBold }
        RowLayout { Layout.fillWidth: true
            TextField { id: hexEntry; Layout.fillWidth: true; placeholderText: "#579CFF"; text: Theme.accentHex
                validator: RegularExpressionValidator { regularExpression: /^#?[0-9a-fA-F]{6}$/ }
                onEditingFinished: appearancePanel.applyHex(text)
            }
            TDEButton { text: qsTr("Apply"); onClicked: appearancePanel.applyHex(hexEntry.text) }
        }
        Text { text: qsTr("RGB"); color: Theme.textColor; font.pixelSize: 13; font.weight: Font.DemiBold }
        RowLayout { Layout.fillWidth: true; spacing: 8
            TextField { id: redEntry; Layout.fillWidth: true; placeholderText: "R"; validator: IntValidator { bottom: 0; top: 255 } }
            TextField { id: greenEntry; Layout.fillWidth: true; placeholderText: "G"; validator: IntValidator { bottom: 0; top: 255 } }
            TextField { id: blueEntry; Layout.fillWidth: true; placeholderText: "B"; validator: IntValidator { bottom: 0; top: 255 } }
            TDEButton { text: qsTr("Apply RGB"); onClicked: appearancePanel.applyRgb() }
        }
        Text { text: qsTr("Your accent is saved automatically and updates tDE surfaces and tDE application icons. Third-party application logos and the wallpaper icon keep their own colours."); color: Theme.mutedTextColor; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    } }

    Component { id: aboutPanel; AboutPage { } }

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
            || p.rows.some(r => r.name.toLowerCase().indexOf(q) >= 0)
    }

    Rectangle {
        id: frame
        anchors.fill: parent
        radius: Theme.cornerRadius
        color: root.frameColor

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TitleBar {
            Layout.fillWidth: true
            title: root.title
            targetWindow: root
            backgroundColor: root.frameColor
            cornerRadius: Theme.cornerRadius
            iconSource: "image://icontheme/tsettings?accent=" + Theme.accentColor.toString().replace("#", "")
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ---------------- Sidebar ----------------
            Item {
                Layout.preferredWidth: 250
                Layout.fillHeight: true

                // Plain divider instead of a darker fill: a filled sidebar
                // would need its own rounded bottom-left corner.
                Rectangle { anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
                            width: 1; color: Qt.rgba(1, 1, 1, 0.08) }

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
                        border.color: Theme.accentColor

                        TextInput {
                            id: search
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            verticalAlignment: Text.AlignVCenter
                            color: Theme.textColor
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
                                visible: (navItem.modelData.group || "").length > 0
                                         && search.text.trim().length === 0
                                text: navItem.modelData.group
                                color: Qt.rgba(1, 1, 1, 0.4)
                                font.family: "Inter"
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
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
                                    color: Theme.accentColor
                                }
                                Image {
                                    id: badge
                                    width: 22; height: 22
                                    anchors.verticalCenter: parent.verticalCenter
                                    x: 12
                                    source: root.iconBase + navItem.modelData.icon + ".png"
                                    sourceSize: Qt.size(44, 44)
                                    smooth: true
                                }
                                Image {
                                    width: 14; height: 14
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.right: parent.right
                                    anchors.rightMargin: 10
                                    source: root.iconBase + "chevron.png"
                                    sourceSize: Qt.size(28, 28)
                                    smooth: true
                                }
                                Text {
                                    anchors.left: badge.right
                                    anchors.leftMargin: 10
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: navItem.modelData.name
                                    color: Theme.textColor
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

                    RowLayout {
                        spacing: 12
                        Image {
                            Layout.preferredWidth: 30
                            Layout.preferredHeight: 30
                            source: root.iconBase + content.page.icon + ".png"
                            sourceSize: Qt.size(60, 60)
                            smooth: true
                        }
                        Text {
                            text: content.page.name
                            color: Theme.textColor
                            font.family: "Inter"
                            font.pixelSize: 26
                            font.weight: Font.DemiBold
                        }
                    }
                    Text {
                        text: content.page.desc
                        color: Qt.rgba(1, 1, 1, 0.55)
                        font.family: "Inter"
                        font.pixelSize: 13
                        Layout.bottomMargin: 14
                    }

                    Loader {
                        Layout.fillWidth: true
                        Layout.bottomMargin: 12
                        active: content.page.id === "appearance"
                        visible: active
                        sourceComponent: wallpaperPicker
                    }

                    Loader { Layout.fillWidth: true; active: content.page.id === "network"; visible: active; sourceComponent: networkControls }
                    Loader { Layout.fillWidth: true; active: content.page.id === "bluetooth"; visible: active; sourceComponent: bluetoothControls }
                    Loader { Layout.fillWidth: true; active: content.page.id === "display"; visible: active; sourceComponent: displayControls }
                    Loader { Layout.fillWidth: true; active: content.page.id === "sound"; visible: active; sourceComponent: soundControls }
                    Loader { Layout.fillWidth: true; active: content.page.id === "power"; visible: active; sourceComponent: powerControls }
                    Loader { Layout.fillWidth: true; active: content.page.id === "dock"; visible: active; sourceComponent: dockControls }
                    Loader { Layout.fillWidth: true; active: content.page.id === "display-sharing"; visible: active; sourceComponent: displaySharingNotice }
                    Loader { Layout.fillWidth: true; active: content.page.id === "switch-user"; visible: active; sourceComponent: accountsControls }
                    Loader { Layout.fillWidth: true; active: content.page.id === "appearance"; visible: active; sourceComponent: appearanceControls }
                    Loader { Layout.fillWidth: true; active: content.page.id === "about"; visible: active; sourceComponent: aboutPanel }

                    Repeater {
                        // Functional panels above replace the placeholder rows.
                        model: ["appearance", "about", "network", "bluetooth", "display", "sound", "power", "dock", "display-sharing", "switch-user"].indexOf(content.page.id) >= 0 ? [] : content.page.rows
                        delegate: Rectangle {
                            id: row
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: 56
                            radius: Theme.cornerRadius
                            color: Qt.rgba(1, 1, 1, rowMouse.containsMouse ? 0.10 : 0.06)

                            Image {
                                id: rowIcon
                                width: 24; height: 24
                                anchors.left: parent.left
                                anchors.leftMargin: 16
                                anchors.verticalCenter: parent.verticalCenter
                                source: root.iconBase + row.modelData.icon + ".png"
                                sourceSize: Qt.size(48, 48)
                                smooth: true
                            }
                            Text {
                                anchors.left: rowIcon.right
                                anchors.leftMargin: 14
                                anchors.verticalCenter: parent.verticalCenter
                                text: row.modelData.name
                                color: Theme.textColor
                                font.family: "Inter"
                                font.pixelSize: 14
                            }
                            Image {
                                id: rowChevron
                                width: 16; height: 16
                                anchors.right: parent.right
                                anchors.rightMargin: 14
                                anchors.verticalCenter: parent.verticalCenter
                                source: root.iconBase + "chevron.png"
                                sourceSize: Qt.size(32, 32)
                                smooth: true
                            }
                            Text {
                                anchors.right: rowChevron.left
                                anchors.rightMargin: 10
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
}
