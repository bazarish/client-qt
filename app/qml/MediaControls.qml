// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import Bazarish
import "Format.js" as Format

RowLayout {
    id: root
    property var player: null
    property real buffered: 1
    property string startIcon: "play"
    property bool loading: false
    property bool pending: false
    property string title: ""
    property real shrink: 1
    property bool stoppable: false
    readonly property bool playing: root.player !== null && root.player.playbackState === MediaPlayer.PlayingState
    readonly property int kMsPerSecond: 1000
    readonly property int kTrackHeight: 4
    readonly property int kHandle: 12
    readonly property int kHeight: 18
    readonly property int kTrackMinWidth: 96
    readonly property int kButton: 40
    readonly property int kBeam: 3
    signal playRequested()
    signal cancelRequested()
    signal stopRequested()
    spacing: 8

    Item {
        implicitWidth: root.kButton * root.shrink
        implicitHeight: root.kButton * root.shrink
        IconButton {
            anchors.fill: parent
            shrink: root.shrink
            iconName: root.playing || root.pending ? "pause" : root.startIcon
            Accessible.name: root.playing || root.pending ? qsTr("Pause")
                : root.startIcon === "play" ? qsTr("Play") : qsTr("Download")
            onClicked: {
                if (root.playing) {
                    root.player.pause()
                } else if (root.pending) {
                    root.cancelRequested()
                } else {
                    root.playRequested()
                }
            }
        }
        BeamSpinner {
            anchors.fill: parent
            visible: root.loading
            beam: root.kBeam * root.shrink
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: root.kTrackMinWidth
        spacing: 0
        Label {
            Layout.fillWidth: true
            leftPadding: track.leftPadding
            rightPadding: track.rightPadding
            visible: root.title.length > 0
            text: root.title
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
        Slider {
            id: track
            Layout.fillWidth: true
            implicitHeight: root.title.length > 0 ? root.kHandle : root.kHeight
            from: 0
            to: root.player !== null && root.player.duration > 0 ? root.player.duration : 1
            value: root.player !== null ? root.player.position : 0
            enabled: root.player !== null && root.player.seekable
            onMoved: root.player.position = Math.min(value, root.buffered * to)
            background: Rectangle {
                x: track.leftPadding
                y: track.topPadding + (track.availableHeight - height) / 2
                width: track.availableWidth
                height: root.kTrackHeight
                radius: height / 2
                color: Theme.deep
                border.color: Theme.border2
                border.width: 1
                Rectangle {
                    width: Math.max(0, Math.min(1, root.buffered)) * parent.width
                    height: parent.height
                    radius: height / 2
                    color: Theme.border2
                }
                Rectangle {
                    width: track.visualPosition * parent.width
                    height: parent.height
                    radius: height / 2
                    color: Theme.greenFill
                }
            }
            handle: Rectangle {
                x: track.leftPadding + track.visualPosition * (track.availableWidth - width)
                y: track.topPadding + (track.availableHeight - height) / 2
                implicitWidth: root.kHandle
                implicitHeight: root.kHandle
                radius: width / 2
                color: Theme.greenFill
            }
        }
    }
    Label {
        text: root.player === null ? ""
            : Format.minutesSeconds(Math.floor(root.player.position / root.kMsPerSecond)) + " / "
                + Format.minutesSeconds(Math.floor(Math.max(0, root.player.duration) / root.kMsPerSecond))
        color: Theme.text
        font.pixelSize: Theme.fontSmall
    }
    IconButton {
        visible: root.stoppable
        shrink: root.shrink
        iconName: "stop"
        Accessible.name: qsTr("Stop")
        onClicked: root.stopRequested()
    }
}
