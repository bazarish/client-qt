// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Rectangle {
    id: root
    property var session: null
    property bool noteInSight: false
    readonly property int kPadding: 8
    readonly property int kSideMargin: 12
    readonly property int kAvatarSize: 36

    readonly property bool track: !!root.session && root.session.trackPlaying.length > 0
    visible: !!root.session && (root.session.voicePlaying.length > 0 || root.track) && !root.noteInSight
    implicitHeight: (root.track ? trackRow.implicitHeight : row.implicitHeight) + 2 * root.kPadding
    color: Theme.surface

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Theme.border
    }

    RowLayout {
        id: trackRow
        visible: root.track
        anchors.fill: parent
        anchors.leftMargin: root.kSideMargin
        anchors.rightMargin: root.kSideMargin / 2
        spacing: 10

        Avatar {
            fingerprint: root.session ? root.session.trackPlayingPeer : ""
            size: root.kAvatarSize
            Layout.alignment: Qt.AlignVCenter
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Show the file in its chat")
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.session.openPlayingTrack() }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label {
                Layout.fillWidth: true
                text: root.session ? root.session.trackPlayingName : ""
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
            }
            MediaControls {
                Layout.fillWidth: true
                player: root.track ? root.session.track : null
                onPlayRequested: root.session.track.play()
            }
        }
        IconButton {
            iconName: "close"
            Accessible.name: qsTr("Stop playback")
            onClicked: root.session.stopTrack()
        }
    }

    RowLayout {
        id: row
        visible: !root.track
        anchors.fill: parent
        anchors.leftMargin: root.kSideMargin
        anchors.rightMargin: root.kSideMargin / 2
        spacing: 10

        Avatar {
            fingerprint: root.session ? root.session.voicePlayingPeer : ""
            size: root.kAvatarSize
            Layout.alignment: Qt.AlignVCenter
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Show the voice message in its chat")
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.session.openPlayingVoice() }
        }
        IconButton {
            readonly property bool paused: !!root.session && root.session.voicePaused
            iconName: paused ? "play" : "pause"
            Accessible.name: paused ? qsTr("Resume playback") : qsTr("Pause playback")
            onClicked: root.session.toggleVoicePause()
        }
        VoiceTrack {
            Layout.fillWidth: true
            stretched: true
            session: root.session
            e2eId: root.session ? root.session.voicePlaying : ""
            durationMs: root.session ? root.session.voicePlayingDurationMs : 0
            wave: root.session ? root.session.voicePlayingWave : ""
        }
        IconButton {
            iconName: "close"
            Accessible.name: qsTr("Stop playback")
            onClicked: root.session.stopVoice()
        }
    }
}
