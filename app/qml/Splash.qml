// Bazarish project (c) 2026
import QtQuick
import Bazarish

Rectangle {
    id: root
    property bool done: false
    readonly property int kLogo: 96
    readonly property int kGap: 6
    readonly property int kBeam: 4
    readonly property int kFadeMs: 220
    // The launcher icon's tile.
    readonly property color kTile: "#f5f6f2"

    color: Theme.bg
    opacity: root.done ? 0 : 1
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: root.kFadeMs } }

    Rectangle {
        anchors.centerIn: parent
        width: root.kLogo
        height: width
        radius: width / 2
        color: root.kTile
        border.color: Theme.border
        Image {
            anchors.fill: parent
            source: "qrc:/icon/mark.svg"
            sourceSize: Qt.size(width * 2, height * 2)
        }
    }
    BeamSpinner {
        anchors.centerIn: parent
        width: root.kLogo + 2 * (root.kGap + root.kBeam)
        height: width
        beam: root.kBeam
        running: root.visible
    }
}
