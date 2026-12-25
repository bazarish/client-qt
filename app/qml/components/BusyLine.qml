// Bazarish project (c) 2026
import QtQuick
import Bazarish

Item {
    id: root
    property bool busy: false
    property bool shown: false
    readonly property int kThickness: 3
    readonly property int kShowAfterMs: 300
    readonly property int kShowAtLeastMs: 500
    readonly property int kSweepMs: 1400
    readonly property real kBeamShare: 0.38
    implicitHeight: root.kThickness
    clip: true

    onBusyChanged: if (root.busy !== root.shown) { settle.restart() } else { settle.stop() }
    Component.onCompleted: if (root.busy) { settle.restart() }

    Timer {
        id: settle
        interval: root.busy ? root.kShowAfterMs : root.kShowAtLeastMs
        onTriggered: root.shown = root.busy
    }

    Rectangle {
        anchors.fill: parent
        visible: root.shown
        color: Theme.selected
    }
    Rectangle {
        id: beam
        visible: root.shown
        width: root.width * root.kBeamShare
        height: root.height
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Theme.selected }
            GradientStop { position: 0.5; color: Theme.green }
            GradientStop { position: 1; color: Theme.selected }
        }
        XAnimator {
            target: beam
            running: root.shown && root.visible
            from: -beam.width
            to: root.width
            duration: root.kSweepMs
            loops: Animation.Infinite
        }
    }
}
