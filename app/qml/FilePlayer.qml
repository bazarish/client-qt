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
    // An encrypted file fetched into the account's store and read from there.
    property bool stored: false
    signal saveRequested()

    // Played once this much is in from the start, or the whole of a smaller file.
    readonly property real kStartBytes: 1048576
    readonly property int kPollMs: 500
    readonly property int kBusySize: 28
    readonly property real size: root.entry.attSize || 0
    property var stream: ({path: "", have: 0, whole: false})
    property bool waiting: false
    property bool asked: false
    property bool attached: false
    property bool refusalShown: false
    readonly property real buffered: root.size > 0 ? root.stream.have / root.size : 0
    readonly property bool fetching: !root.entry.outgoing
        && (root.entry.downloading === true || (root.entry.transferStage || "").length > 0)
    // Nothing of it here yet and nothing asked for: the button fetches instead of playing.
    readonly property bool idle: !root.entry.outgoing && !root.fetching && !root.asked && !root.stream.whole
        && root.stream.have === 0 && (root.stored || root.stream.path.length === 0)
    readonly property bool busy: !root.stream.whole && !root.ready() && (root.asked || root.fetching || root.waiting)
    spacing: 4

    function refresh() {
        if (!root.session) {
            return
        }
        if (root.stored) {
            const info = root.session.mediaState(root.entry.e2eId, root.size)
            root.stream = {path: "", have: info.have, whole: info.whole}
        } else {
            root.stream = root.session.fileStream(root.entry.e2eId, root.size, root.entry.localPath || "")
        }
    }
    function ready() {
        return root.stream.whole || ((root.stored || root.stream.path.length > 0)
            && root.stream.have >= Math.min(root.size, root.kStartBytes))
    }
    function fetch() {
        if (root.stored) {
            root.asked = true
            root.session.fetchMedia(root.entry.e2eId)
        } else {
            root.saveRequested()
        }
    }
    function begin() {
        root.refresh()
        if (root.idle) {
            root.fetch()
            return
        }
        if (root.ready()) {
            root.play()
        } else {
            root.waiting = true
        }
    }
    function play() {
        if (root.video) {
            videoLoader.active = true
            return
        }
        if (!root.attached) {
            root.attached = root.stored
                ? root.session.attachMedia(player, root.entry.e2eId, root.size, root.entry.attName)
                : root.session.attachFile(player, root.entry.e2eId, root.size, root.entry.attName,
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
    onFetchingChanged: root.refresh()

    Timer {
        interval: root.kPollMs
        repeat: true
        running: !root.stream.whole && (root.asked || root.fetching || root.waiting)
        onTriggered: {
            root.refresh()
            if (root.waiting && root.ready()) {
                root.waiting = false
                root.play()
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
            asFile: !root.stored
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
        startIcon: root.idle ? "save" : "play"
        busy: root.busy
        onPlayRequested: root.begin()
    }
    BusyIndicator {
        visible: root.video && root.busy
        running: visible
        implicitWidth: root.kBusySize
        implicitHeight: root.kBusySize
    }
    Button {
        visible: root.video && !root.busy
        focusPolicy: Theme.pressFocus
        text: root.idle ? qsTr("Download") : qsTr("Play")
        onClicked: root.begin()
        background: Rectangle { radius: 8; color: Theme.surface; border.color: Theme.border }
        contentItem: IconLabel { name: root.idle ? "save" : "play"; color: Theme.accent }
    }
}
