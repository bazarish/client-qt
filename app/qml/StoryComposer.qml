// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import Bazarish

WindowPopup {
    id: root
    bottomMargin: typing ? App.keyboardInset : 0
    property var session: null
    property string fileUrl: ""
    property string previewUrl: ""
    property bool video: false
    property int step: 0
    property int lifeDays: 1
    property bool only: false
    property var except: ({})
    property var chosen: ({})
    property var contacts: []
    property real zoom: 1
    readonly property int kFrameWide: 9
    readonly property int kFrameTall: 16
    readonly property real kMaxZoom: 4
    readonly property real kWheelStep: 1.1
    readonly property int kWheelNotch: 120
    readonly property int kPreviewEdge: 2048
    readonly property int kFrameEdge: 2
    readonly property real kShade: 0.6
    readonly property int kCaptionHeight: 96
    readonly property int kPlayBadge: 56
    readonly property int kMinTrimMs: 1000
    // Stories.md: kMaxStoryVideoSeconds
    readonly property int kMaxStoryMs: 60000

    function start(url, preview) {
        root.fileUrl = url
        root.previewUrl = preview
        root.step = 0
        root.lifeDays = 1
        root.video = root.session.storyIsVideo(url)
        root.contacts = root.session.storyContacts()
        const last = root.session.lastStoryAudience
        root.only = last.only === true
        const remembered = {}
        for (const fingerprint of (last.contacts || [])) {
            remembered[fingerprint] = true
        }
        root.except = root.only ? {} : remembered
        root.chosen = root.only ? remembered : {}
        caption.text = ""
        root.zoom = 1
        root.centre()
        trim.reset(0)
        player.source = ""
        player.source = root.video ? url : ""
        root.open()
    }
    function picked(map) {
        return Object.keys(map).filter(key => map[key])
    }
    readonly property var audience: root.picked(root.only ? root.chosen : root.except)

    function cropPart() {
        return Qt.rect(-picture.x / picture.width, -picture.y / picture.height,
            frame.width / picture.width, frame.height / picture.height)
    }
    function publish() {
        const edit = root.video
            ? { fromMs: Math.round(trim.from), lengthMs: trim.to < trim.duration ? Math.round(trim.span) : 0 }
            : { part: root.cropPart() }
        root.session.publishStory(root.fileUrl, caption.text, root.lifeDays, root.only, root.audience, edit)
        root.close()
    }

    function keepCovered() {
        picture.x = Math.max(frame.width - picture.width, Math.min(0, picture.x))
        picture.y = Math.max(frame.height - picture.height, Math.min(0, picture.y))
    }
    function zoomTo(next, aroundX, aroundY) {
        const clamped = Math.max(1, Math.min(root.kMaxZoom, next))
        const ratio = clamped / root.zoom
        const x = aroundX - (aroundX - picture.x) * ratio
        const y = aroundY - (aroundY - picture.y) * ratio
        root.zoom = clamped
        picture.x = x
        picture.y = y
        root.keepCovered()
    }
    function zoomCentred(next) {
        root.zoomTo(next, frame.width / 2, frame.height / 2)
    }
    function centre() {
        picture.x = (frame.width - picture.width) / 2
        picture.y = (frame.height - picture.height) / 2
    }

    onClosed: {
        player.stop()
        root.previewUrl = ""
        App.dropStoryPick()
    }
    closePolicy: root.step === 1 ? Popup.CloseOnPressOutside : Popup.CloseOnEscape | Popup.CloseOnPressOutside
    Shortcut {
        sequences: [StandardKey.Cancel, "Back"]
        enabled: root.opened && root.step === 1 && !audienceWindow.opened
        onActivated: root.step = 0
    }

    StoryAudienceWindow {
        id: audienceWindow
        onChanged: picked => {
            if (root.only) {
                root.chosen = picked
            } else {
                root.except = picked
            }
        }
    }

    MediaPlayer {
        id: player
        videoOutput: output
        audioOutput: AudioOutput { }
        loops: MediaPlayer.Infinite
        onDurationChanged: if (player.duration > 0 && trim.duration === 0) { trim.reset(player.duration) }
        onMediaStatusChanged: if (mediaStatus === MediaPlayer.LoadedMedia && root.opened && root.step === 0) { player.play() }
        onPositionChanged: {
            if (!trim.dragging && trim.duration > 0 && (player.position >= trim.to || player.position < trim.from)) {
                player.position = trim.from
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("New story")
            showBack: root.step === 1
            onBackClicked: root.step = 0
            onCloseClicked: root.close()
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.step
            onCurrentIndexChanged: {
                if (!root.video) {
                    return
                }
                if (currentIndex === 0) {
                    player.play()
                } else {
                    player.pause()
                }
            }

            ColumnLayout {
                spacing: Theme.spacing

                Item {
                    id: stage
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.topMargin: Theme.contentInset
                    Layout.leftMargin: Theme.contentInset
                    Layout.rightMargin: Theme.contentInset
                    clip: true

                    Item {
                        id: frame
                        visible: !root.video
                        readonly property real tallest: Math.min(stage.height, stage.width * root.kFrameTall / root.kFrameWide)
                        width: tallest * root.kFrameWide / root.kFrameTall
                        height: tallest
                        anchors.centerIn: parent
                        onWidthChanged: root.centre()
                        onHeightChanged: root.centre()

                        Image {
                            id: picture
                            objectName: "storyPicture"
                            autoTransform: true
                            asynchronous: true
                            smooth: true
                            source: root.video ? "" : root.previewUrl
                            sourceSize: Qt.size(root.kPreviewEdge, root.kPreviewEdge)
                            readonly property real cover: implicitWidth > 0 && implicitHeight > 0
                                ? Math.max(frame.width / implicitWidth, frame.height / implicitHeight) : 0
                            width: implicitWidth * cover * root.zoom
                            height: implicitHeight * cover * root.zoom
                            onStatusChanged: if (status === Image.Ready) { root.centre() }
                            DragHandler {
                                target: picture
                                xAxis.minimum: frame.width - picture.width
                                xAxis.maximum: 0
                                yAxis.minimum: frame.height - picture.height
                                yAxis.maximum: 0
                            }
                        }
                        PinchHandler {
                            target: null
                            property real began: 1
                            onActiveChanged: if (active) { began = root.zoom }
                            onActiveScaleChanged: if (active) {
                                root.zoomTo(began * activeScale, centroid.position.x, centroid.position.y)
                            }
                        }
                        WheelHandler {
                            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                            onWheel: event => root.zoomTo(root.zoom * Math.pow(root.kWheelStep, event.angleDelta.y / root.kWheelNotch),
                                point.position.x, point.position.y)
                        }
                    }
                    Rectangle {
                        visible: frame.visible
                        x: 0
                        width: frame.x
                        height: stage.height
                        color: Theme.bg
                        opacity: root.kShade
                    }
                    Rectangle {
                        visible: frame.visible
                        x: frame.x + frame.width
                        width: stage.width - x
                        height: stage.height
                        color: Theme.bg
                        opacity: root.kShade
                    }
                    Rectangle {
                        visible: frame.visible
                        x: frame.x
                        y: frame.y
                        width: frame.width
                        height: frame.height
                        color: "transparent"
                        border.width: root.kFrameEdge
                        border.color: Theme.greenFill
                    }

                    VideoOutput {
                        id: output
                        visible: root.video
                        anchors.fill: parent
                        fillMode: VideoOutput.PreserveAspectFit
                        TapHandler {
                            onTapped: player.playbackState === MediaPlayer.PlayingState ? player.pause() : player.play()
                        }
                        Rectangle {
                            visible: player.playbackState !== MediaPlayer.PlayingState
                            anchors.centerIn: parent
                            width: root.kPlayBadge
                            height: width
                            radius: width / 2
                            color: Theme.greenFill
                            Icon {
                                anchors.centerIn: parent
                                name: "play"
                                color: Theme.greenInk
                            }
                        }
                    }
                }

                RowLayout {
                    visible: !root.video
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.contentInset
                    Layout.rightMargin: Theme.contentInset
                    spacing: Theme.rowInset
                    Icon { name: "search"; color: Theme.textDim; size: Theme.iconInline }
                    Slider {
                        Layout.fillWidth: true
                        Accessible.name: qsTr("Zoom")
                        from: 1
                        to: root.kMaxZoom
                        value: root.zoom
                        onMoved: root.zoomCentred(value)
                    }
                }

                StoryTrimBar {
                    id: trim
                    visible: root.video
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.contentInset
                    Layout.rightMargin: Theme.contentInset
                    longest: root.kMaxStoryMs
                    shortest: root.kMinTrimMs
                    position: player.position
                    onSeekTo: ms => player.position = ms
                    onDraggingChanged: if (dragging) { player.pause() } else { player.play() }
                }

                Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.contentInset
                    Layout.rightMargin: Theme.contentInset
                    visible: root.session !== null && !root.session.canPublishStory
                    text: qsTr("At most 24 stories at a time, delete one to publish")
                    color: Theme.danger
                    wrapMode: Text.Wrap
                }
                Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.contentInset
                    Layout.rightMargin: Theme.contentInset
                    visible: root.video && root.session !== null && !root.session.storySeederReady
                    text: qsTr("A video story needs a seeder")
                    color: Theme.danger
                    wrapMode: Text.Wrap
                }
            }

            ScrollView {
                id: details
                contentWidth: availableWidth
                clip: true
                ColumnLayout {
                    width: details.availableWidth
                    spacing: Theme.spacing

                    TextArea {
                        id: caption
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.contentInset
                        Layout.leftMargin: Theme.contentInset
                        Layout.rightMargin: Theme.contentInset
                        Layout.preferredHeight: root.kCaptionHeight
                        wrapMode: TextArea.Wrap
                        placeholderText: qsTr("Caption")
                        color: Theme.text
                        placeholderTextColor: Theme.textDim
                        selectByMouse: true
                        background: Rectangle { radius: Theme.radiusSmall; color: Theme.control; border.color: caption.activeFocus ? Theme.green : Theme.controlEdge }
                    }
                    Caption { text: qsTr("Shown for") }
                    TabBar {
                        Layout.fillWidth: true
                        Layout.leftMargin: Theme.contentInset
                        Layout.rightMargin: Theme.contentInset
                        currentIndex: root.lifeDays - 1
                        onCurrentIndexChanged: root.lifeDays = currentIndex + 1
                        background: Rectangle { radius: Theme.radius; color: Theme.surface; border.color: Theme.border }
                        ModeTab { text: qsTr("1 day") }
                        ModeTab { text: qsTr("2 days") }
                        ModeTab { text: qsTr("3 days") }
                    }
                    Caption { text: qsTr("Who sees it") }
                    TabBar {
                        Layout.fillWidth: true
                        Layout.leftMargin: Theme.contentInset
                        Layout.rightMargin: Theme.contentInset
                        currentIndex: root.only ? 1 : 0
                        onCurrentIndexChanged: root.only = currentIndex === 1
                        background: Rectangle { radius: Theme.radius; color: Theme.surface; border.color: Theme.border }
                        ModeTab { text: qsTr("Everyone") }
                        ModeTab { text: qsTr("Only") }
                    }
                    ItemDelegate {
                        id: audienceRow
                        Layout.fillWidth: true
                        leftPadding: Theme.contentInset
                        rightPadding: Theme.contentInset
                        readonly property string label: root.only ? qsTr("Contacts") : qsTr("Exceptions")
                        background: Rectangle { color: audienceRow.hovered ? Theme.surfaceAlt : "transparent" }
                        onClicked: audienceWindow.openWith(audienceRow.label, root.contacts, root.only ? root.chosen : root.except)
                        contentItem: RowLayout {
                            spacing: Theme.spacing
                            Icon { name: "people"; color: Theme.textDim; size: Theme.iconInline }
                            Label {
                                Layout.fillWidth: true
                                text: audienceRow.label
                                color: Theme.text
                            }
                            Label {
                                text: root.audience.length
                                color: root.only && root.audience.length === 0 ? Theme.danger : Theme.textDim
                            }
                            Icon { name: "forward"; color: Theme.textDim; size: Theme.iconInline }
                        }
                    }
                }
            }
        }

        MenuButton {
            Layout.fillWidth: true
            Layout.margins: Theme.contentInset
            green: true
            text: root.step === 0 ? qsTr("Next") : qsTr("Publish")
            enabled: root.session !== null && root.session.canPublishStory
                && (!root.video || (root.session.storySeederReady && trim.duration > 0))
                && (root.step === 0 || !root.only || root.audience.length > 0)
            onClicked: {
                if (root.step === 0) {
                    root.step = 1
                } else {
                    root.publish()
                }
            }
        }
    }

    component Caption: Label {
        Layout.leftMargin: Theme.contentInset
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }
}
