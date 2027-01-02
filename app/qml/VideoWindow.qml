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
    property bool stored: true
    property string path: ""
    property string peer: ""
    property bool outgoing: false
    property bool fetching: false
    readonly property int kBarHeight: 56
    readonly property real kStartBytes: 1048576
    readonly property int kPollMs: 500
    readonly property int kBusySize: 56
    readonly property int kBeam: 4
    property var stream: ({path: "", have: 0, whole: false})
    property bool attached: false
    property bool needsWhole: false
    property real resumeAt: 0
    property bool asked: false
    readonly property bool coming: root.stream.whole || root.fetching || root.asked
    readonly property real buffered: root.stream.whole ? 1 : root.size > 0 ? root.stream.have / root.size : 0
    readonly property bool waiting: root.opened && root.coming && (!root.attached
        || player.mediaStatus === MediaPlayer.LoadingMedia || player.mediaStatus === MediaPlayer.StalledMedia
        || player.mediaStatus === MediaPlayer.BufferingMedia)
    readonly property bool onDisk: root.session !== null && root.path.length > 0 && root.session.fileExists(root.path)
    readonly property bool downloading: !root.outgoing && root.fetching && !root.stream.whole
    signal refused()
    signal saveRequested()
    signal saveAsRequested()
    parent: Overlay.overlay
    x: 0
    y: 0
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0
    modal: true
    padding: 0
    background: Rectangle { color: "black" }

    function refresh() {
        if (!root.session) {
            return
        }
        if (root.stored) {
            const info = root.session.mediaState(root.e2eId, root.size)
            root.stream = {path: "", have: info.have, whole: info.whole}
        } else {
            root.stream = root.session.fileStream(root.e2eId, root.size, root.path)
        }
    }
    function ready() {
        return root.stream.whole || (!root.needsWhole && (root.stored || root.stream.path.length > 0)
            && root.stream.have >= Math.min(root.size, root.kStartBytes))
    }
    function fetch() {
        if (root.outgoing || root.coming) {
            return
        }
        if (root.stored) {
            root.asked = true
            root.session.fetchMedia(root.e2eId, root.peer)
        } else if (root.stream.path.length > 0) {
            root.asked = true
            root.session.resumeDownload(root.e2eId)
        } else {
            root.saveRequested()
        }
    }
    function attach() {
        return root.stored ? root.session.attachMedia(player, root.e2eId, root.size, root.name)
            : root.session.attachFile(player, root.e2eId, root.size, root.name, root.path)
    }
    function resume() {
        if (player.playbackState === MediaPlayer.PausedState && player.seekable) {
            // Qt 6.8's FFmpeg player resumes a long pause silent while its clock runs on; a seek restarts the sound.
            player.position = player.position
        }
        player.play()
    }
    function tryPlay() {
        if (root.attached || !root.ready()) {
            return
        }
        root.attached = root.attach()
        if (root.attached) {
            root.session.playingMedia = root.e2eId
            player.play()
        }
    }

    readonly property bool arrived: root.stream.whole
    onArrivedChanged: {
        if (!root.arrived || !root.opened) {
            return
        }
        if (root.attached && root.session.flowsIn(player)) {
            const playing = player.playbackState === MediaPlayer.PlayingState
            const at = player.position
            root.attach()
            // Set only now: letting the old source go also passes through LoadedMedia.
            root.resumeAt = at
            if (playing) {
                player.play()
            } else {
                player.pause()
            }
        } else {
            root.tryPlay()
        }
    }
    onFetchingChanged: root.asked = false
    onOpened: {
        root.refresh()
        root.fetch()
        root.tryPlay()
    }
    onClosed: player.stop()
    Component.onDestruction: if (root.session) {
        root.session.releaseMedia(player)
    }

    Timer {
        interval: root.kPollMs
        repeat: true
        running: root.opened && !root.stream.whole
        onTriggered: {
            root.refresh()
            root.tryPlay()
        }
    }

    MediaPlayer {
        id: player
        videoOutput: video
        audioOutput: AudioOutput {}
        onMediaStatusChanged: {
            if (mediaStatus === MediaPlayer.LoadedMedia && root.resumeAt > 0) {
                const at = root.resumeAt
                root.resumeAt = 0
                player.position = at
            }
            if (mediaStatus === MediaPlayer.InvalidMedia && !root.stream.whole) {
                root.needsWhole = true
                root.attached = false
                root.refused()
            }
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
                enabled: root.attached
                onTapped: player.playbackState === MediaPlayer.PlayingState ? player.pause() : root.resume()
            }
            BeamSpinner {
                anchors.centerIn: parent
                visible: root.waiting && player.mediaStatus !== MediaPlayer.InvalidMedia
                implicitWidth: root.kBusySize
                implicitHeight: root.kBusySize
                beam: root.kBeam
            }
            PhotoButton {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: Theme.contentInset
                visible: root.onDisk || (root.stored && root.stream.whole)
                iconName: root.onDisk ? "folder" : "save"
                Accessible.name: root.onDisk ? qsTr("Open") : qsTr("Save as")
                onClicked: root.onDisk ? root.session.showInFolder(root.path) : root.saveAsRequested()
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: Theme.contentInset
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                visible: player.mediaStatus === MediaPlayer.InvalidMedia
                text: root.buffered < 1 ? qsTr("The video format does not suit streaming")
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
                    player: root.attached ? player : null
                    buffered: root.buffered
                    title: root.stream.whole ? App.humanBytes(root.size)
                        : App.humanBytes(root.stream.have) + " / " + App.humanBytes(root.size)
                    loading: root.waiting
                    stoppable: root.downloading
                    onPlayRequested: {
                        root.fetch()
                        if (root.attached) {
                            root.resume()
                        } else {
                            root.tryPlay()
                        }
                    }
                    onStopRequested: root.session.cancelTransfer(root.e2eId)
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
