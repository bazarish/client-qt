// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import Bazarish

Rectangle {
    id: root
    property var session: null
    property bool noteInSight: false
    readonly property int kPadding: 8
    readonly property int kSideMargin: 12
    readonly property int kAvatarSize: 36
    readonly property real kShrink: 0.8

    readonly property bool track: !!root.session && root.session.trackPlaying.length > 0
    readonly property bool active: !!root.session && (root.session.voicePlaying.length > 0 || root.track)
    readonly property bool sounding: root.track
        ? !!root.session.track && root.session.track.playbackState === MediaPlayer.PlayingState
        : root.active && !root.session.voicePaused
    // Taken up only by what leaves sight while it sounds; a pause in the bar keeps it.
    property bool shown: false
    function settle() {
        if (!root.active || root.noteInSight) {
            root.shown = false
        } else if (root.sounding) {
            root.shown = true
        }
    }
    onActiveChanged: root.settle()
    onSoundingChanged: root.settle()
    onNoteInSightChanged: root.settle()
    visible: root.shown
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
            size: Math.round(root.kAvatarSize * root.kShrink)
            Layout.alignment: Qt.AlignVCenter
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Show the file in its chat")
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.session.openPlayingTrack() }
        }
        MediaControls {
            Layout.fillWidth: true
            title: root.session ? root.session.trackPlayingName : ""
            shrink: root.kShrink
            player: root.track ? root.session.track : null
            onPlayRequested: root.session.resumeTrack()
        }
        IconButton {
            shrink: root.kShrink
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
            size: Math.round(root.kAvatarSize * root.kShrink)
            Layout.alignment: Qt.AlignVCenter
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Show the voice message in its chat")
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.session.openPlayingVoice() }
        }
        IconButton {
            id: playPause
            shrink: root.kShrink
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
            speedHeight: playPause.implicitHeight
            durationMs: root.session ? root.session.voicePlayingDurationMs : 0
            wave: root.session ? root.session.voicePlayingWave : ""
        }
        IconButton {
            shrink: root.kShrink
            iconName: "close"
            Accessible.name: qsTr("Stop playback")
            onClicked: root.session.stopVoice()
        }
    }
}
