// Bazarish project (c) 2026
import QtQuick
import QtQuick.Shapes
import Bazarish

Rectangle {
    id: root
    property bool done: false
    readonly property int kLogo: 96
    readonly property int kGap: 6
    readonly property int kBeam: 4
    readonly property real kTurn: 360
    readonly property real kShortest: root.kTurn / 3
    readonly property real kLongest: root.kTurn * 4 / 5
    readonly property int kTurnMs: 1300
    readonly property int kStretchMs: 1700
    readonly property int kFadeMs: 220
    // The launcher icon's tile.
    readonly property color kTile: "#f5f6f2"
    readonly property real outer: root.kLogo / 2 + root.kGap + root.kBeam
    readonly property real inner: root.kLogo / 2 + root.kGap
    property real sweep: root.kShortest

    color: Theme.bg
    opacity: root.done ? 0 : 1
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: root.kFadeMs } }

    SequentialAnimation on sweep {
        running: root.visible
        loops: Animation.Infinite
        NumberAnimation { to: root.kLongest; duration: root.kStretchMs; easing.type: Easing.InOutQuad }
        NumberAnimation { to: root.kShortest; duration: root.kStretchMs; easing.type: Easing.InOutQuad }
    }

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

    Shape {
        id: beam
        anchors.centerIn: parent
        width: 2 * root.outer
        height: width
        preferredRendererType: Shape.CurveRenderer
        // On the render thread, so the beam keeps turning while the window builds its page.
        RotationAnimator on rotation {
            running: root.visible
            from: 0
            to: root.kTurn
            duration: root.kTurnMs
            loops: Animation.Infinite
            easing.type: Easing.InOutSine
        }
        ShapePath {
            strokeColor: "transparent"
            strokeWidth: 0
            // The gradient runs against the arc: its head, at the sweep's end, is the bright one.
            fillGradient: ConicalGradient {
                centerX: root.outer
                centerY: root.outer
                angle: 0
                GradientStop { position: 1 - root.sweep / root.kTurn; color: Theme.green }
                GradientStop { position: 1; color: "transparent" }
            }
            PathAngleArc {
                centerX: root.outer
                centerY: root.outer
                radiusX: root.outer
                radiusY: root.outer
                startAngle: 0
                sweepAngle: root.sweep
                moveToStart: true
            }
            PathAngleArc {
                centerX: root.outer
                centerY: root.outer
                radiusX: root.inner
                radiusY: root.inner
                startAngle: root.sweep
                sweepAngle: -root.sweep
                moveToStart: false
            }
        }
    }
}
