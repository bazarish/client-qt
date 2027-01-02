// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var entry: ({})
    property bool stored: false
    signal saveRequested()

    readonly property real kStartBytes: 262144
    readonly property int kPollMs: 500
    readonly property real size: root.entry.attSize || 0
    property var stream: ({path: "", have: 0, whole: false})
    property bool waiting: false
    property bool asked: false
    property bool refusalShown: false
    property bool needsWhole: false
    readonly property real buffered: root.size > 0 ? root.stream.have / root.size : 0
    readonly property bool fetching: !root.entry.outgoing
        && (root.entry.downloading === true || (root.entry.transferStage || "").length > 0)
    readonly property bool idle: !root.entry.outgoing && !root.fetching && !root.asked && !root.stream.whole
        && root.stream.have === 0 && (root.stored || root.stream.path.length === 0)
    readonly property bool preparing: root.entry.outgoing === true && (root.entry.transferStage || "").length > 0
        && !(root.entry.uploadProgress >= 0)
    readonly property bool loading: root.preparing
        || (!root.stream.whole && (root.asked || root.fetching || root.waiting))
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
        return root.stream.whole || (!root.needsWhole && (root.stored || root.stream.path.length > 0)
            && root.stream.have >= Math.min(root.size, root.kStartBytes))
    }
    function fetch() {
        if (root.stored) {
            root.asked = true
            root.session.fetchMedia(root.entry.e2eId, root.entry.peer || "")
        } else if (root.stream.path.length > 0) {
            root.asked = true
            root.session.resumeDownload(root.entry.e2eId)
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
        if (!root.entry.outgoing && !root.stream.whole && !root.fetching && !root.asked) {
            root.fetch()
        }
        if (root.ready()) {
            root.play()
        } else {
            root.waiting = true
        }
    }
    function play() {
        root.session.playTrack(root.entry.e2eId, root.size, root.entry.attName, root.stored,
            root.entry.localPath || "", root.entry.peer || "")
    }
    function refuse() {
        if (root.refusalShown || root.stream.whole) {
            return
        }
        root.refusalShown = true
        root.needsWhole = true
        root.waiting = true
        window.showToast(qsTr("The audio format does not suit streaming"))
    }

    readonly property string e2eId: root.entry.e2eId || ""
    // The chat hands this player another message with the row it reuses.
    onE2eIdChanged: {
        root.waiting = false
        root.asked = false
        root.refusalShown = false
        root.needsWhole = false
        root.refresh()
    }
    onStoredChanged: root.refresh()
    Component.onCompleted: root.refresh()
    readonly property bool arrived: root.stream.whole
    onArrivedChanged: {
        if (root.arrived && root.session) {
            root.session.trackArrived(root.entry.e2eId, root.size, root.entry.attName, root.stored,
                root.entry.localPath || "")
        }
    }
    onFetchingChanged: {
        root.asked = false
        root.refresh()
        if (!root.fetching && !root.stream.whole) {
            root.waiting = false
        }
    }

    Timer {
        interval: root.kPollMs
        repeat: true
        running: root.waiting || (!root.stream.whole && (root.asked || root.fetching))
        onTriggered: {
            root.refresh()
            if (root.waiting && root.ready()) {
                root.waiting = false
                root.play()
            }
        }
    }

    Connections {
        target: root.session
        function onTrackRefused(e2eId) {
            if (e2eId === root.entry.e2eId) {
                root.refuse()
            }
        }
    }

    MediaControls {
        Layout.fillWidth: true
        player: root.session && root.session.trackPlaying === root.entry.e2eId ? root.session.track : null
        buffered: root.stream.whole ? 1 : root.buffered
        startIcon: root.idle ? "save" : "play"
        loading: root.loading
        pending: root.waiting
        onPlayRequested: root.begin()
        onCancelRequested: root.waiting = false
    }
}
