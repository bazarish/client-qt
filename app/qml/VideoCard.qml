// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

Rectangle {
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
    property string poster: ""
    property bool sending: false
    property real progress: -1
    property string stage: ""
    property var stream: ({path: "", have: 0, whole: false})
    property bool asked: false
    property real room: root.kMaxEdge
    readonly property int kMaxEdge: 320
    readonly property real kWide: 16 / 9
    readonly property int kPlay: 56
    readonly property real kShade: 0.55
    readonly property int kRing: 64
    readonly property int kBeam: 3
    readonly property int kBarHeight: 4
    readonly property int kBandPadding: 6
    readonly property int kPollMs: 500
    readonly property bool idle: !root.outgoing && !root.fetching && !root.asked && !root.stream.whole
        && root.stream.have === 0 && (root.stored || root.stream.path.length === 0)
    readonly property bool loading: !root.outgoing && !root.stream.whole && (root.fetching || root.asked)
    readonly property real aspect: shot.status === Image.Ready && shot.implicitHeight > 0
        ? shot.implicitWidth / shot.implicitHeight : root.kWide
    signal saveRequested()
    signal refused()
    implicitWidth: Math.min(root.kMaxEdge, root.room, root.kMaxEdge * root.aspect)
    implicitHeight: Math.round(root.implicitWidth / root.aspect)
    radius: Theme.radiusSmall
    color: Theme.deep
    border.color: Theme.border
    clip: true

    Image {
        id: shot
        anchors.fill: parent
        visible: root.poster.length > 0 && status === Image.Ready
        source: root.poster
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
    }
    BeamSpinner {
        anchors.centerIn: parent
        width: root.kRing
        height: root.kRing
        visible: root.sending && !(root.progress >= 0)
        beam: root.kBeam
    }
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: root.sending && root.stage.length > 0
        height: stageLabel.implicitHeight + 2 * root.kBandPadding + root.kBarHeight
        color: Qt.rgba(0, 0, 0, root.kShade)
        Label {
            id: stageLabel
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: root.kBandPadding
            text: root.stage
            color: "white"
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
    }
    ProgressBar {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: root.kBarHeight
        visible: root.sending && root.progress >= 0
        from: 0
        to: 1
        value: root.progress
    }
    MouseArea {
        anchors.fill: parent
        onClicked: root.idle ? root.fetch() : videoLoader.active = true
    }
    Rectangle {
        anchors.centerIn: parent
        width: root.kPlay
        height: width
        radius: width / 2
        color: Qt.rgba(0, 0, 0, root.kShade)
        BeamSpinner {
            anchors.fill: parent
            visible: root.loading
            beam: root.kBeam
        }
        Icon {
            anchors.centerIn: parent
            name: root.idle ? "save" : root.loading ? "close" : "play"
            color: "white"
            size: Theme.iconInline * 2
        }
        MouseArea {
            anchors.fill: parent
            onClicked: {
                if (root.idle) {
                    root.fetch()
                } else if (root.loading) {
                    root.asked = false
                    root.session.cancelTransfer(root.e2eId)
                } else {
                    videoLoader.active = true
                }
            }
        }
    }
    Accessible.role: Accessible.Button
    Accessible.name: root.idle ? qsTr("Download") : root.loading ? qsTr("Stop") : qsTr("Play")

    function refresh() {
        if (!root.session || root.outgoing) {
            return
        }
        if (root.stored) {
            const info = root.session.mediaState(root.e2eId, root.size)
            root.stream = {path: "", have: info.have, whole: info.whole}
        } else {
            root.stream = root.session.fileStream(root.e2eId, root.size, root.path)
        }
    }
    function fetch() {
        if (root.stored) {
            root.asked = true
            root.session.fetchMedia(root.e2eId, root.peer)
        } else {
            root.saveRequested()
        }
    }

    Component.onCompleted: root.refresh()
    onFetchingChanged: {
        if (root.fetching) {
            root.asked = false
        }
        root.refresh()
    }

    Timer {
        interval: root.kPollMs
        repeat: true
        running: root.loading
        onTriggered: root.refresh()
    }

    Loader {
        id: videoLoader
        active: false
        sourceComponent: VideoWindow {
            session: root.session
            e2eId: root.e2eId
            size: root.size
            name: root.name
            stored: root.stored
            path: root.path
            peer: root.peer
            outgoing: root.outgoing
            fetching: root.fetching
            onClosed: videoLoader.active = false
            onSaveRequested: root.saveRequested()
            onRefused: root.refused()
        }
        onLoaded: item.open()
    }
}
