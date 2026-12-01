// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property string e2eId: ""
    property string name: ""
    property real size: 0
    property bool outgoing: false
    property bool video: false
    // Played once this much is in from the start, or the whole of a smaller file.
    readonly property real kStartBytes: 1048576
    readonly property int kPollMs: 500
    readonly property int kFullPercent: 100
    readonly property int kCardWidth: 260
    property var info: ({stored: false, have: 0, whole: false})
    property bool waiting: false
    property bool attached: false
    readonly property bool whole: root.info.whole === true
    spacing: 4
    implicitWidth: root.kCardWidth

    function refresh() {
        if (root.session) {
            root.info = root.session.mediaState(root.e2eId, root.size)
        }
    }
    function ready() {
        return root.whole || root.info.have >= Math.min(root.size, root.kStartBytes)
    }
    function begin() {
        root.refresh()
        if (root.info.stored && !root.whole && !root.outgoing) {
            root.session.fetchMedia(root.e2eId)
        }
        if (root.ready()) {
            root.play()
        } else {
            root.waiting = true
        }
        if (!root.whole) {
            poll.start()
        }
    }
    function play() {
        if (root.video) {
            videoLoader.active = true
            return
        }
        if (!root.attached) {
            root.attached = root.session.attachMedia(player, root.e2eId, root.size, root.name)
        }
        root.session.playingMedia = root.e2eId
        player.play()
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
            if (root.whole) {
                stop()
            }
        }
    }

    MediaPlayer {
        id: player
        audioOutput: AudioOutput {}
    }
    Connections {
        target: root.session
        function onPlayingMediaChanged() {
            if (root.session.playingMedia !== root.e2eId && player.playbackState === MediaPlayer.PlayingState) {
                player.pause()
            }
        }
    }

    Loader {
        id: videoLoader
        active: false
        sourceComponent: VideoWindow {
            session: root.session
            e2eId: root.e2eId
            size: root.size
            name: root.name
            onClosed: videoLoader.active = false
        }
        onLoaded: item.open()
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        Icon {
            name: root.video ? "image" : "speaker"
            color: Theme.textDim
            size: Theme.iconInline
        }
        Label {
            text: root.name
            color: Theme.text
            font.weight: Font.Medium
            elide: Text.ElideMiddle
            Layout.fillWidth: true
        }
    }
    Label {
        text: App.humanBytes(root.size)
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }
    MediaControls {
        visible: !root.video
        Layout.fillWidth: true
        player: player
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
    Label {
        visible: root.waiting || (root.info.stored && !root.whole && root.info.have > 0)
        text: qsTr("Loading %1%").arg(root.size > 0
            ? Math.floor(root.info.have * root.kFullPercent / root.size) : 0)
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }
}
