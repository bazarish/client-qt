// Bazarish project (c) 2026
import QtQuick
import Bazarish

Item {
    id: root
    property string fingerprint: ""
    property string account: App.session ? App.session.accountId : ""
    property int size: Theme.avatar
    property bool enlargeable: false
    property string kind: ""
    readonly property string kindIcon: root.kind === "seeder" ? "cloud"
        : root.kind === "bot" ? "robot" : root.kind === "chat" ? "people" : ""
    readonly property real kBadgeShare: 0.5
    readonly property real kBadgeIconShare: 0.72
    readonly property int kBadgeMin: 20
    readonly property int kBadgeRing: 2
    width: size
    height: size

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: Theme.surfaceAlt
    }
    Image {
        anchors.fill: parent
        // Rounded by the provider: a scene-graph mask is a shader effect the software renderer skips.
        source: root.fingerprint.length > 0
            ? "image://avatar/" + root.account + "/" + root.fingerprint + "?r=" + Avatars.revision + "&round=1" : ""
        sourceSize: Qt.size(root.size, root.size)
        smooth: true
        asynchronous: true
        cache: true
    }
    Rectangle {
        anchors.fill: parent
        radius: width / 2
        visible: Theme.light
        color: "transparent"
        border.color: Theme.border2
        border.width: 1
    }

    Rectangle {
        visible: root.kindIcon.length > 0
        width: Math.max(root.kBadgeMin, Math.round(root.size * root.kBadgeShare))
        height: width
        radius: width / 2
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: -root.kBadgeRing
        anchors.bottomMargin: -root.kBadgeRing
        color: Theme.text
        border.width: root.kBadgeRing
        border.color: Theme.bg
        Icon {
            anchors.centerIn: parent
            name: root.kindIcon
            color: Theme.bg
            size: Math.round(parent.width * root.kBadgeIconShare)
        }
    }

    TapHandler {
        enabled: root.enlargeable && root.fingerprint.length > 0
        onTapped: preview.active = true
    }
    Loader {
        id: preview
        active: false
        sourceComponent: AvatarViewer {
            account: root.account
            fingerprint: root.fingerprint
            onClosed: preview.active = false
        }
        onLoaded: item.open()
    }
}
