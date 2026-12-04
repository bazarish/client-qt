// Bazarish project (c) 2026
import QtQuick
import Bazarish

// Whole dots come and go around the ring: a dot is either there or not.
Item {
    id: root
    property bool running: true
    property color color: Theme.green
    readonly property int kDots: 8
    readonly property int kLit: 5
    readonly property int kStepMs: 110
    readonly property real kDotShare: 0.2
    property int head: 0
    implicitWidth: 24
    implicitHeight: 24

    Timer {
        interval: root.kStepMs
        repeat: true
        running: root.running && root.visible
        onTriggered: root.head = (root.head + 1) % root.kDots
    }

    Repeater {
        model: root.kDots
        Rectangle {
            required property int index
            readonly property real angle: 2 * Math.PI * index / root.kDots
            readonly property real reach: (Math.min(root.width, root.height) - width) / 2
            width: Math.min(root.width, root.height) * root.kDotShare
            height: width
            radius: width / 2
            color: root.color
            x: root.width / 2 + reach * Math.cos(angle) - width / 2
            y: root.height / 2 + reach * Math.sin(angle) - height / 2
            visible: (root.head - index + root.kDots) % root.kDots < root.kLit
        }
    }
}
