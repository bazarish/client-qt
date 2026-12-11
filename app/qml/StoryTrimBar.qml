// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property real duration: 0
    property real from: 0
    property real to: 0
    property real position: 0
    property real longest: 0
    property real shortest: 0
    readonly property real span: root.to - root.from
    readonly property bool dragging: trackDrag.active && trackDrag.part !== root.kNone
    readonly property int kTrackHeight: 40
    readonly property int kHandleWidth: 14
    readonly property int kGripHeight: 14
    readonly property int kGripWidth: 2
    readonly property int kEdge: 3
    readonly property int kPlayhead: 2
    readonly property real kShade: 0.55
    readonly property int kMsPerSecond: 1000
    readonly property int kSecondsPerMinute: 60
    readonly property int kSecondsDigits: 2
    readonly property int kReach: 24
    readonly property int kNone: 0
    readonly property int kStart: 1
    readonly property int kEnd: 2
    readonly property int kBoth: 3

    signal seekTo(real ms)

    function clock(ms) {
        const seconds = Math.floor(ms / root.kMsPerSecond)
        return Math.floor(seconds / root.kSecondsPerMinute) + ":"
            + String(seconds % root.kSecondsPerMinute).padStart(root.kSecondsDigits, "0")
    }
    function reset(duration) {
        root.duration = duration
        root.from = 0
        root.to = Math.min(duration, root.longest)
    }
    function moveStart(ms) {
        root.from = Math.max(0, Math.min(ms, root.to - root.shortest))
        root.to = Math.min(root.to, root.from + root.longest)
        root.seekTo(root.from)
    }
    function moveEnd(ms) {
        root.to = Math.min(root.duration, Math.max(ms, root.from + root.shortest))
        root.from = Math.max(root.from, root.to - root.longest)
        root.seekTo(root.to)
    }
    function partAt(x) {
        const start = track.startX + root.kHandleWidth / 2
        const end = track.endX - root.kHandleWidth / 2
        const toStart = Math.abs(x - start)
        const toEnd = Math.abs(x - end)
        if (Math.min(toStart, toEnd) <= root.kReach) {
            return toStart < toEnd ? root.kStart : root.kEnd
        }
        return x > start && x < end ? root.kBoth : root.kNone
    }
    function moveBoth(ms) {
        const span = root.span
        root.from = Math.max(0, Math.min(ms, root.duration - span))
        root.to = root.from + span
        root.seekTo(root.from)
    }

    spacing: Theme.rowInset

    Item {
        id: track
        Layout.fillWidth: true
        implicitHeight: root.kTrackHeight
        readonly property real room: width - 2 * root.kHandleWidth
        readonly property real perMs: root.duration > 0 ? room / root.duration : 0
        readonly property real startX: root.from * perMs
        readonly property real endX: root.to * perMs + 2 * root.kHandleWidth

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusSmall
            color: Theme.surfaceAlt
        }
        Rectangle {
            x: track.startX
            width: track.endX - track.startX
            height: parent.height
            radius: Theme.radiusSmall
            color: Theme.selected
            border.width: root.kEdge
            border.color: Theme.greenFill
        }
        Rectangle {
            x: Math.max(track.startX + root.kHandleWidth,
                Math.min(track.endX - root.kHandleWidth, root.kHandleWidth + root.position * track.perMs))
            width: root.kPlayhead
            height: parent.height
            color: Theme.text
            visible: !root.dragging && root.duration > 0
        }
        Rectangle {
            x: 0
            width: track.startX
            height: parent.height
            radius: Theme.radiusSmall
            color: Theme.bg
            opacity: root.kShade
        }
        Rectangle {
            x: track.endX
            width: parent.width - track.endX
            height: parent.height
            radius: Theme.radiusSmall
            color: Theme.bg
            opacity: root.kShade
        }
        Handle { x: track.startX }
        Handle { x: track.endX - root.kHandleWidth }
        DragHandler {
            id: trackDrag
            target: null
            xAxis.enabled: true
            yAxis.enabled: false
            property int part: root.kNone
            property real began: 0
            onActiveChanged: {
                if (!active) {
                    part = root.kNone
                    return
                }
                part = root.partAt(centroid.pressPosition.x)
                began = part === root.kEnd ? root.to : root.from
            }
            onTranslationChanged: {
                if (!active || track.perMs <= 0) {
                    return
                }
                const ms = began + translation.x / track.perMs
                if (part === root.kStart) {
                    root.moveStart(ms)
                } else if (part === root.kEnd) {
                    root.moveEnd(ms)
                } else if (part === root.kBoth) {
                    root.moveBoth(ms)
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Label {
            text: root.clock(root.from)
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: root.clock(root.span)
            color: Theme.text
            font.weight: Font.DemiBold
        }
        Label {
            text: root.clock(root.to)
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
    }

    component Handle: Rectangle {
        width: root.kHandleWidth
        height: track.height
        radius: Theme.radiusSmall
        color: Theme.greenFill
        Rectangle {
            anchors.centerIn: parent
            width: root.kGripWidth
            height: root.kGripHeight
            radius: width / 2
            color: Theme.greenInk
        }
        HoverHandler { cursorShape: Qt.SizeHorCursor }
    }
}
