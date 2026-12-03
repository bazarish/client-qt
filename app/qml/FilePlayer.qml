// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import Bazarish

// A sound or video sent as a file, played where it is kept, while it still comes in.
ColumnLayout {
    id: root
    property var session: null
    property var entry: ({})
    property bool video: false
    signal saveRequested()

    // Played once this much is in from the start, or the whole of a smaller file.
    readonly property real kStartBytes: 1048576
    readonly property int kPollMs: 500
    readonly property real size: root.entry.attSize || 0
    property var stream: ({path: "", have: 0, whole: false})
    property bool waiting: false
    property bool attached: false
    property bool refusalShown: false
    readonly property real buffered: root.size > 0 ? root.stream.have / root.size : 0
    spacing: 4

    function refresh() {
        if (root.session) {
            root.stream = root.session.fileStream(root.entry.e2eId, root.size, root.entry.localPath || "")
        }
    }
    function ready() {
        return root.stream.whole || (root.stream.path.length > 0 && root.stream.have >= Math.min(root.size, root.kStartBytes))
    }
    function begin() {
        root.refresh()
        if (root.stream.path.length === 0 && !root.entry.outgoing && !root.entry.downloading) {
            root.saveRequested()
        }
        if (root.ready()) {
            root.play()
        } else {
            root.waiting = true
        }
        if (!root.stream.whole) {
            poll.start()
        }
    }
    function play() {
        if (root.video) {
            videoLoader.active = true
            return
        }
        if (!root.attached) {
            root.attached = root.session.attachFile(player, root.entry.e2eId, root.size, root.entry.attName,
                root.entry.localPath || "")
        }
        if (root.attached) {
            root.session.playingMedia = root.entry.e2eId
            player.play()
        }
    }
    function refuse() {
        if (root.refusalShown || root.stream.whole) {
            return
        }
        root.refusalShown = true
        window.showToast(root.video ? qsTr("The video format does not suit streaming")
            : qsTr("The audio format does not suit streaming"))
    }

    Component.onCompleted: root.refresh()

    Timer {
        id: poll
        interval: root.kPollMs
        repeat: true
        onTriggered: {
            root.refresh()
            if (root.waiting && root.ready()) {
                root.waiting = false
                root.play()
            }
            if (root.stream.whole) {
                stop()
            }
        }
    }

    MediaPlayer {
        id: player
        audioOutput: AudioOutput {}
        onErrorOccurred: root.refuse()
    }
    Connections {
        target: root.session
        function onPlayingMediaChanged() {
            if (root.session.playingMedia !== root.entry.e2eId && player.playbackState === MediaPlayer.PlayingState) {
                player.pause()
            }
        }
    }

    Loader {
        id: videoLoader
        active: false
        sourceComponent: VideoWindow {
            session: root.session
            e2eId: root.entry.e2eId
            size: root.size
            name: root.entry.attName
            asFile: true
            path: root.entry.localPath || ""
            buffered: root.stream.whole ? 1 : root.buffered
            onClosed: videoLoader.active = false
            onRefused: root.refuse()
        }
        onLoaded: item.open()
    }

    MediaControls {
        visible: !root.video
        Layout.fillWidth: true
        player: player
        buffered: root.stream.whole ? 1 : root.buffered
        onPlayRequested: root.begin()
    }
    Button {
        visible: root.video
        focusPolicy: Theme.pressFocus
        text: qsTr("Play")
        onClicked: root.begin()
        background: Rectangle { radius: 8; color: Theme.surface; border.color: Theme.border }
        contentItem: IconLabel { name: "play"; color: Theme.accent }
    }
}
