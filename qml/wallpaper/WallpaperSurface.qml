import QtQuick
import QtQuick.Window

// Background-layer surface covering the whole screen. Shows the wallpaper
// chosen in tSettings (Appearance): tde-daemon holds the choice and
// WallpaperClient relays it here over D-Bus. Changing it crossfades from
// the old image to the new one; the old image is only dropped once the
// new one is fully opaque, so the screen never dips to the fill colour.
//
// The dark fill shows while the first image is still loading, and stays
// if no wallpaper file can be found. isDarkBackground-driven acrylic
// tinting elsewhere in the DE samples the real screen, so it follows the
// wallpaper automatically.
Window {
    id: wallpaperWindow
    visible: false
    color: "transparent"
    flags: Qt.FramelessWindowHint

    Rectangle {
    id: root
    anchors.fill: parent
    color: "#060607"

    property Image front: imgA   // fully visible image
    property Image back: imgB    // image fading in
    property url pending

    function show(url) {
        if (url.toString() === "")
            return
        if (front.source.toString() === "") {        // first image: no fade
            front.opacity = 1
            front.source = url
            return
        }
        if (fade.running)
            fade.complete()                           // finish the previous change first
        if (url.toString() === front.source.toString())
            return
        pending = url
        back.opacity = 0
        back.z = 1
        front.z = 0
        back.source = url
        if (back.status === Image.Ready)
            fade.restart()
    }

    function refresh() {
        const imageUrl = WallpaperClient.sourceFor(WallpaperClient.current)
        if (imageUrl.toString() === "") {
            console.warn("tde-wallpaper: no image found for", WallpaperClient.current,
                         "(check /usr/local/share/backgrounds/tde-moonlight)")
            return
        }
        show(imageUrl)
    }

    Component.onCompleted: refresh()

    Connections {
        target: WallpaperClient
        function onCurrentChanged() { root.refresh() }
    }

    Image {
        id: imgA
        anchors.fill: parent
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        smooth: true
        mipmap: true
        opacity: 0
        onStatusChanged: {
            if (status === Image.Ready)
                console.info("tde-wallpaper: image ready", source)
            else if (status === Image.Error)
                console.error("tde-wallpaper: failed to load", source, errorString)
        }
    }

    Image {
        id: imgB
        anchors.fill: parent
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        smooth: true
        mipmap: true
        opacity: 0
        onStatusChanged: {
            if (status === Image.Error)
                console.error("tde-wallpaper: failed to load", source, errorString)
        }
    }

    // A restrained neutral scrim tames the brightest sky/water highlights
    // without changing the source wallpaper or applying a second gamma curve.
    // Keeping it above both crossfade images makes the treatment consistent
    // while wallpapers transition.
    Rectangle {
        id: wallpaperToneScrim
        anchors.fill: parent
        color: "#18000000"
        z: 2
    }

    // Seasonal styling is deliberately a restrained tint, not a replacement
    // wallpaper. It is driven by the same shared preferences as tSettings,
    // the top bar and dock, and disappears immediately when Seasonal is off.
    Rectangle {
        anchors.fill: parent
        z: 3
        visible: Theme.seasonalEnabled
        color: Qt.rgba(Theme.accentColor.r, Theme.accentColor.g, Theme.accentColor.b, 0.075)
    }

    Connections {
        target: root.back
        function onStatusChanged() {
            if (root.back.status === Image.Ready
                    && root.back.source.toString() === root.pending.toString()
                    && !fade.running)
                fade.restart()
        }
    }

    NumberAnimation {
        id: fade
        target: root.back
        property: "opacity"
        from: 0
        to: 1
        duration: 1300
        easing.type: Easing.InOutQuad
        onFinished: {
            const old = root.front
            root.front = root.back
            root.back = old
            old.opacity = 0
            old.source = ""
        }
    }
    }
}
