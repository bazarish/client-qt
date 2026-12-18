// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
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
    property real received: 0
    property real total: 0
    property string stage: ""
    property real room: root.kMaxEdge
    readonly property int kMaxEdge: 320
    readonly property real kWide: 16 / 9
    readonly property int kPlay: 56
    readonly property real kShade: 0.55
    readonly property int kRing: 64
    readonly property int kBeam: 3
    readonly property int kBarHeight: 4
    readonly property int kBandPadding: 6
    readonly property int kStopEdge: 22
    readonly property bool backgroundFetch: root.fetching && !root.sending && !videoLoader.active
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
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: root.backgroundFetch
        height: fetchRow.implicitHeight + 2 * root.kBandPadding
        color: Qt.rgba(0, 0, 0, root.kShade)
        z: 1
        RowLayout {
            id: fetchRow
            anchors.fill: parent
            anchors.margins: root.kBandPadding
            spacing: root.kBandPadding
            ProgressBar {
                Layout.fillWidth: true
                Layout.preferredHeight: root.kBarHeight
                from: 0
                to: 1
                indeterminate: root.total <= 0
                value: root.total > 0 ? root.received / root.total : 0
            }
            Label {
                text: root.total > 0 ? App.humanBytes(root.received) + " / " + App.humanBytes(root.total) : ""
                color: "white"
                font.pixelSize: Theme.fontSmall
            }
            Button {
                id: stopFetch
                focusPolicy: Theme.pressFocus
                implicitWidth: root.kStopEdge
                implicitHeight: root.kStopEdge
                padding: 0
                hoverEnabled: true
                Accessible.name: qsTr("Stop")
                onClicked: root.session.cancelTransfer(root.e2eId)
                background: Rectangle {
                    radius: 4
                    color: stopFetch.hovered ? Qt.rgba(1, 1, 1, root.kShade / 2) : "transparent"
                    border.color: "white"
                }
                contentItem: Icon { name: "close"; color: "white"; size: 10 }
            }
        }
    }
    Rectangle {
        anchors.centerIn: parent
        width: root.kPlay
        height: width
        radius: width / 2
        color: Qt.rgba(0, 0, 0, root.kShade)
        Icon {
            anchors.centerIn: parent
            name: "play"
            color: "white"
            size: Theme.iconInline * 2
        }
    }
    TapHandler {
        onTapped: videoLoader.active = true
    }
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Play")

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
