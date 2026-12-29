// Bazarish project (c) 2026
import QtQuick
import QtQuick.Shapes
import Bazarish

Shape {
    id: root
    property bool running: true
    property real beam: 4
    property color color: Theme.green
    readonly property real kTurn: 360
    readonly property real kShortest: root.kTurn / 3
    readonly property real kLongest: root.kTurn * 4 / 5
    readonly property int kTurnMs: 6500
    readonly property int kStretchMs: 1700
    readonly property real outer: Math.min(root.width, root.height) / 2
    readonly property real inner: Math.max(0, root.outer - root.beam)
    property real sweep: root.kShortest
    onSweepChanged: tail.position = 1 - root.sweep / root.kTurn
    readonly property real start: Math.random() * root.kTurn
    rotation: root.start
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
        from: root.start
        to: root.start + root.kTurn
        duration: root.kTurnMs
        loops: Animation.Infinite
        easing.type: Easing.InOutSine
    }
    ShapePath {
        strokeColor: "transparent"
        strokeWidth: 0
        fillGradient: ConicalGradient {
            centerX: root.outer
            centerY: root.outer
            angle: 0
            // A literal: Qt 6.8 leaves the position uninitialised until a binding runs, and may draw before that.
            GradientStop { id: tail; position: 0; color: root.color }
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
