// Bazarish project (c) 2026
import QtQuick
import QtQuick.Shapes
import Bazarish

Item {
    id: root
    property var stories: []
    property real thickness: 2
    readonly property real kFullTurn: 360
    readonly property real kTop: -90
    readonly property real kGapDegrees: 8
    readonly property int count: root.stories.length
    readonly property real gap: root.count > 1 ? root.kGapDegrees : 0
    readonly property real sweep: root.count > 0 ? root.kFullTurn / root.count - root.gap : 0
    readonly property real radius: (Math.min(width, height) - root.thickness) / 2

    Repeater {
        model: root.count
        delegate: Shape {
            id: arc
            required property int index
            readonly property var story: root.stories[arc.index]
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: root.thickness
                strokeColor: arc.story && !arc.story.mine && !arc.story.seen ? Theme.green : Theme.border2
                fillColor: "transparent"
                capStyle: ShapePath.FlatCap
                PathAngleArc {
                    centerX: root.width / 2
                    centerY: root.height / 2
                    radiusX: root.radius
                    radiusY: root.radius
                    startAngle: root.kTop + root.gap / 2 + arc.index * (root.sweep + root.gap)
                    sweepAngle: root.sweep
                    moveToStart: true
                }
            }
        }
    }
}
