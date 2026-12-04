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
    property color ink: Theme.text
    // The share of the file already in, from its start.
    property real buffered: 1
    // Shown instead of play until there is something to play.
    property string startIcon: "play"
    property bool busy: false
    property string title: ""
    property real shrink: 1
    readonly property bool playing: root.player !== null && root.player.playbackState === MediaPlayer.PlayingState
    readonly property int kMsPerSecond: 1000
    readonly property int kTrackHeight: 4
    readonly property int kHandle: 12
    readonly property int kHeight: 18
    readonly property int kTrackMinWidth: 96
    readonly property int kButton: 40
    readonly property int kBusySize: 28
    signal playRequested()
    spacing: 8

    Item {
        implicitWidth: root.kButton * root.shrink
        implicitHeight: root.kButton * root.shrink
        IconButton {
            anchors.fill: parent
            shrink: root.shrink
            visible: root.playing || !root.busy
            iconName: root.playing ? "pause" : root.startIcon
            Accessible.name: root.playing ? qsTr("Pause") : root.startIcon === "play" ? qsTr("Play") : qsTr("Download")
            onClicked: root.playing ? root.player.pause() : root.playRequested()
        }
        BusyIndicator {
            anchors.centerIn: parent
            visible: !root.playing && root.busy
            running: visible
            implicitWidth: root.kBusySize * root.shrink
            implicitHeight: root.kBusySize * root.shrink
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
            // Under a title the track takes no more than its handle, so the button sets the height.
            implicitHeight: root.title.length > 0 ? root.kHandle : root.kHeight
            from: 0
            to: root.player !== null && root.player.duration > 0 ? root.player.duration : 1
            value: root.player !== null ? root.player.position : 0
            enabled: root.player !== null && root.player.seekable
            onMoved: root.player.position = value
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
        color: root.ink
        font.pixelSize: Theme.fontSmall
    }
}
