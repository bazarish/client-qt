// Bazarish project (c) 2026
import QtQuick
import QtQuick.Shapes
import Bazarish

// A beam running round a ring, bright at its head, its length and pace never the same for long.
Shape {
    id: root
    property bool running: true
    property real beam: 4
    property color color: Theme.green
    readonly property real kTurn: 360
    readonly property real kShortest: root.kTurn / 3
    readonly property real kLongest: root.kTurn * 4 / 5
    readonly property int kTurnMs: 1300
    readonly property int kStretchMs: 1700
    readonly property real outer: Math.min(root.width, root.height) / 2
    readonly property real inner: Math.max(0, root.outer - root.beam)
    property real sweep: root.kShortest
    implicitWidth: 32
    implicitHeight: 32
    preferredRendererType: Shape.CurveRenderer

    SequentialAnimation on sweep {
        running: root.running && root.visible
        loops: Animation.Infinite
        NumberAnimation { to: root.kLongest; duration: root.kStretchMs; easing.type: Easing.InOutQuad }
        NumberAnimation { to: root.kShortest; duration: root.kStretchMs; easing.type: Easing.InOutQuad }
    }
    // On the render thread, so the beam keeps turning while the window builds a page.
    RotationAnimator on rotation {
        running: root.running && root.visible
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
            GradientStop { position: 1 - root.sweep / root.kTurn; color: root.color }
            GradientStop { position: 1; color: Qt.rgba(root.color.r, root.color.g, root.color.b, 0) }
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
