// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import Bazarish

Popup {
    id: root
    property var session: null
    property string e2eId: ""
    property real size: 0
    property string name: ""
    property bool asFile: false
    property string path: ""
    property real buffered: 1
    readonly property int kBarHeight: 56
    signal refused()
    parent: Overlay.overlay
    x: 0
    y: 0
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0
    modal: true
    padding: 0
    background: Rectangle { color: "black" }

    onOpened: if (root.session && (root.asFile
            ? root.session.attachFile(player, root.e2eId, root.size, root.name, root.path)
            : root.session.attachMedia(player, root.e2eId, root.size, root.name))) {
        root.session.playingMedia = root.e2eId
        player.play()
    }
    onClosed: player.stop()
    Component.onDestruction: if (root.session) {
        root.session.releaseMedia(player)
    }

    MediaPlayer {
        id: player
        videoOutput: video
        audioOutput: AudioOutput {}
        onErrorOccurred: if (root.asFile && root.buffered < 1) {
            root.refused()
        }
    }

    contentItem: ColumnLayout {
        spacing: 0
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            VideoOutput {
                id: video
                anchors.fill: parent
            }
            TapHandler {
                onTapped: player.playbackState === MediaPlayer.PlayingState ? player.pause() : player.play()
            }
            Label {
                anchors.centerIn: parent
                visible: player.error !== MediaPlayer.NoError
                text: root.asFile && root.buffered < 1 ? qsTr("The video format does not suit streaming")
                    : qsTr("This video cannot be played here")
                color: "white"
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: root.kBarHeight
            color: Theme.surface
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.contentInset
                anchors.rightMargin: Theme.contentInset
                spacing: 8
                MediaControls {
                    Layout.fillWidth: true
                    player: player
                    buffered: root.buffered
                    onPlayRequested: player.play()
                }
                IconButton {
                    iconName: "close"
                    Accessible.name: qsTr("Close")
                    onClicked: root.close()
                }
            }
        }
    }
}
