// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import Bazarish
import "Stories.js" as Stories

Popup {
    id: root
    property var session: null
    property var groups: []
    property var order: []
    property int groupIndex: 0
    property int storyIndex: 0
    readonly property var group: root.groupIndex >= 0 && root.groupIndex < root.groups.length
        ? root.groups[root.groupIndex] : null
    readonly property var story: root.group && root.storyIndex < root.group.stories.length
        ? root.group.stories[root.storyIndex] : null
    readonly property bool video: root.story !== null && root.story.video
    readonly property bool whole: root.story !== null && Stories.local(root.story)
    property real elapsed: 0
    property bool held: false
    property bool typing: false
    readonly property bool reacting: reactionPicker.visible || storyEmoji.visible
    property bool viewersShown: false
    property real pull: 0
    readonly property bool paused: root.held || root.typing || root.reacting || root.viewersShown
        || linkWarning.visible || confirm.visible || App.uiLocked || !App.inFront
        || storyMenu.visible || swipe.active || root.pull > 0
    readonly property var kRefusalTexts: ({
        [Stories.kNotBuilt]: qsTr("Not published: the file cannot be read"),
        [Stories.kTooLarge]: qsTr("Not published: the file is too large"),
        [Stories.kNoSeeder]: qsTr("Not published: no seeder"),
        [Stories.kNoRoom]: qsTr("Not published: no room on the seeder"),
        [Stories.kRefused]: qsTr("Not published: the seeder refused"),
        [Stories.kEvicted]: qsTr("Not published: the seeder dropped the file"),
        [Stories.kInterrupted]: qsTr("Not published: the app closed while the file was being prepared")
    })
    readonly property bool replyable: root.story !== null && !root.story.mine && root.whole

    readonly property int kPhotoMs: 7500
    readonly property int kTickMs: 50
    readonly property int kSegmentHeight: 3
    readonly property int kSegmentGap: 4
    readonly property int kEdge: 12
    readonly property real kReasonShare: 0.6
    readonly property int kHeaderAvatar: 32
    readonly property int kDownloadButton: 64
    readonly property int kSwipeClose: 80
    readonly property int kSwipeTurn: 60
    readonly property int kPullMs: 180
    readonly property real kTapShare: 0.33
    readonly property real kFaintWhite: 0.45
    readonly property real kHintWhite: 0.85
    readonly property int kShadeFade: 32
    readonly property int kReactionSize: 24
    readonly property int kViewersHeight: 240

    function showStory(id) {
        const groups = Stories.groups(root.session.stories, App.storiesInBackground)
        for (let at = 0; at < groups.length; ++at) {
            const index = groups[at].stories.findIndex(story => story.id === id)
            if (index >= 0) {
                root.order = Stories.withOrder([], groups)
                root.groups = groups
                root.groupIndex = at
                root.storyIndex = index
                root.open()
                root.begin()
                return true
            }
        }
        return false
    }

    function sendReply() {
        const text = replyField.text.trim()
        if (text.length === 0) {
            return
        }
        root.session.replyToStory(root.story.author, root.story.id, text)
        replyField.clear()
        replyField.focus = false
        window.showToast(qsTr("Reply sent"))
    }
    function react(emoji) {
        root.session.reactToStory(root.story.author, root.story.id, emoji)
        window.showToast(emoji.length > 0 ? qsTr("Reaction sent: %1").arg(emoji) : qsTr("Reaction removed"))
    }
    onPausedChanged: {
        if (!root.video || !root.whole) {
            return
        }
        if (root.paused) {
            player.pause()
        } else {
            player.play()
        }
    }

    parent: Overlay.overlay
    x: 0
    y: root.pull
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0
    modal: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: "black" }

    function show(groups, index) {
        root.order = Stories.withOrder([], groups)
        root.groups = groups
        root.groupIndex = index
        root.storyIndex = Stories.firstUnseen(groups[index])
        root.open()
        root.begin()
    }
    function dropAway() {
        pullBack.stop()
        pullAway.from = root.pull
        pullAway.to = root.height
        pullAway.start()
    }
    function begin() {
        root.elapsed = 0
        reactionPicker.close()
        root.viewersShown = false
        player.stop()
        if (!root.story) {
            return
        }
        if (!root.story.mine && !root.story.seen && root.whole) {
            root.session.openStory(root.story.author, root.story.id)
        }
        if (root.video && root.whole && root.session.attachMedia(player, root.story.id, root.story.size,
                root.story.name)) {
            player.play()
        }
    }
    function step(by) {
        const next = root.storyIndex + by
        if (next >= 0 && next < root.group.stories.length) {
            root.storyIndex = next
            root.begin()
        } else {
            root.turn(by)
        }
    }
    function turn(by) {
        const next = root.groupIndex + by
        if (next < 0 || next >= root.groups.length) {
            root.close()
            return
        }
        root.groupIndex = next
        root.storyIndex = by > 0 ? Stories.firstUnseen(root.groups[next]) : 0
        root.begin()
    }

    onAboutToShow: root.pull = 0
    onClosed: {
        storyMenu.close()
        reactionPicker.close()
        player.stop()
        root.session.releaseMedia(player)
    }

    Connections {
        target: root.session
        function onStoriesChanged() {
            if (!root.opened || !root.story) {
                return
            }
            const id = root.story.id
            const current = Stories.key(root.group)
            const fresh = Stories.groups(root.session.stories, App.storiesInBackground)
            const order = Stories.withOrder(root.order, fresh)
            const groups = Stories.inOrder(fresh, order)
            root.order = order
            const at = groups.findIndex(group => Stories.key(group) === current)
            if (at < 0) {
                const next = groups.findIndex(group => order.indexOf(Stories.key(group)) > order.indexOf(current))
                if (next < 0) {
                    root.close()
                    return
                }
                root.groups = groups
                root.groupIndex = next
                root.storyIndex = Stories.firstUnseen(groups[next])
                root.begin()
                return
            }
            const wasWhole = root.whole
            root.groups = groups
            root.groupIndex = at
            const index = groups[at].stories.findIndex(story => story.id === id)
            root.storyIndex = Math.max(0, Math.min(index < 0 ? root.storyIndex : index, groups[at].stories.length - 1))
            if (index < 0 || (!wasWhole && root.whole)) {
                root.begin()
            }
        }
    }

    NumberAnimation {
        id: pullAway
        target: root
        property: "pull"
        duration: root.kPullMs
        easing.type: Easing.InCubic
        onFinished: root.close()
    }
    NumberAnimation {
        id: pullBack
        target: root
        property: "pull"
        to: 0
        duration: root.kPullMs
        easing.type: Easing.OutCubic
    }

    Timer {
        interval: root.kTickMs
        repeat: true
        running: root.opened && root.story !== null && !root.video && !root.paused
        onTriggered: {
            root.elapsed += root.kTickMs
            if (root.elapsed >= root.kPhotoMs) {
                root.step(1)
            }
        }
    }

    MediaPlayer {
        id: player
        videoOutput: output
        audioOutput: AudioOutput { }
        onMediaStatusChanged: if (mediaStatus === MediaPlayer.EndOfMedia) { root.step(1) }
    }

    contentItem: Item {
        Image {
            anchors.fill: parent
            visible: !root.video
            fillMode: Image.PreserveAspectFit
            source: root.story && !root.video ? root.session.storyPictureUrl(root.story.id) : ""
            asynchronous: true
        }
        Image {
            anchors.fill: parent
            visible: root.video && player.playbackState !== MediaPlayer.PlayingState
            fillMode: Image.PreserveAspectFit
            source: root.video ? root.session.posterUrl(root.story.id) : ""
            asynchronous: true
        }
        VideoOutput {
            id: output
            anchors.fill: parent
            visible: root.video && root.whole
        }

        Item {
            id: gestures
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: header.bottom
            anchors.bottom: footer.top
            DragHandler {
                id: swipe
                target: null
                // The viewer follows the finger, so its own coordinates move under the drag.
                readonly property point travel: Qt.point(centroid.scenePosition.x - centroid.scenePressPosition.x,
                    centroid.scenePosition.y - centroid.scenePressPosition.y)
                onTravelChanged: {
                    if (active && !pullAway.running) {
                        root.pull = travel.y > Math.abs(travel.x) ? travel.y : 0
                    }
                }
                onActiveChanged: {
                    if (active) {
                        pullBack.stop()
                        return
                    }
                    const dx = travel.x
                    const dy = travel.y
                    if (dy > root.kSwipeClose && dy > Math.abs(dx)) {
                        root.dropAway()
                        return
                    }
                    pullBack.start()
                    if (Math.abs(dx) > root.kSwipeTurn) {
                        root.turn((dx < 0) === root.mirrored ? -1 : 1)
                    }
                }
            }
            TapHandler {
                onPressedChanged: root.held = pressed
                onTapped: (point) => {
                    const from = root.mirrored ? gestures.width - point.position.x : point.position.x
                    root.step(from < gestures.width * root.kTapShare ? -1 : 1)
                }
            }
        }

        PhotoButton {
            anchors.centerIn: parent
            visible: root.video && !root.whole
            width: root.kDownloadButton
            height: root.kDownloadButton
            iconName: "down"
            enabled: root.story !== null && root.story.phase !== Stories.kFetching
            Accessible.name: qsTr("Download")
            onClicked: root.session.fetchStory(root.story.author, root.story.id)
        }
        BeamSpinner {
            anchors.centerIn: parent
            visible: root.video && root.story !== null && root.story.phase === Stories.kFetching
            running: visible
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: header.implicitHeight + 2 * root.kEdge
            color: Theme.photoPlate
            Rectangle {
                anchors.top: parent.bottom
                width: parent.width
                height: root.kShadeFade
                gradient: Gradient {
                    GradientStop { position: 0; color: Theme.photoPlate }
                    GradientStop { position: 1; color: "transparent" }
                }
            }
        }
        ColumnLayout {
            id: header
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: root.kEdge
            spacing: root.kEdge
            Row {
                Layout.fillWidth: true
                spacing: root.kSegmentGap
                Repeater {
                    model: root.group ? root.group.stories.length : 0
                    FillBar {
                        required property int index
                        width: (header.width - root.kSegmentGap * (root.group.stories.length - 1))
                            / root.group.stories.length
                        height: root.kSegmentHeight
                        color: Qt.rgba(1, 1, 1, root.kFaintWhite)
                        fill: "white"
                        share: index < root.storyIndex ? 1 : index > root.storyIndex ? 0
                            : root.video ? (player.duration > 0 ? player.position / player.duration : 0)
                            : root.elapsed / root.kPhotoMs
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: root.kEdge
                Avatar {
                    size: root.kHeaderAvatar
                    fingerprint: root.group ? (root.group.mine ? root.session.fingerprint : root.group.author) : ""
                }
                Label {
                    Layout.fillWidth: true
                    text: root.group ? (root.group.mine ? root.session.displayName
                        : root.session.contactName(root.group.author)) : ""
                    color: "white"
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                }
                Label {
                    visible: root.story !== null && root.story.mine && root.story.phase === Stories.kPublishing
                    text: root.story !== null && root.story.percent > 0
                        ? qsTr("Publishing... %1%").arg(root.story.percent) : qsTr("Publishing...")
                    color: "white"
                    font.pixelSize: Theme.fontSmall
                }
                Label {
                    visible: root.story !== null && root.story.mine && root.story.phase === Stories.kFailed
                    text: visible ? root.kRefusalTexts[root.story.refusal] : ""
                    color: "white"
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                    Layout.maximumWidth: parent.width * root.kReasonShare
                }
                PhotoButton {
                    id: moreButton
                    visible: root.story !== null && root.story.mine
                    iconName: "more"
                    Accessible.name: qsTr("More")
                    onClicked: storyMenu.popup(moreButton, moreButton.width - storyMenu.width, moreButton.height)
                    ContextMenu {
                        id: storyMenu
                        overDark: true
                        ContextMenuItem {
                            text: qsTr("Delete")
                            onTriggered: {
                                const id = root.story.id
                                confirm.ask(qsTr("Delete the story?"), qsTr("The story is deleted for everyone"),
                                    qsTr("Delete"), true, function() { root.session.deleteStory(id) })
                            }
                        }
                    }
                }
                PhotoButton {
                    iconName: "close"
                    Accessible.name: qsTr("Close")
                    onClicked: root.close()
                }
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            visible: footer.visible
            height: footer.implicitHeight + 2 * root.kEdge + footer.keyboard
            color: Theme.photoPlate
            Rectangle {
                anchors.bottom: parent.top
                width: parent.width
                height: root.kShadeFade
                gradient: Gradient {
                    GradientStop { position: 0; color: "transparent" }
                    GradientStop { position: 1; color: Theme.photoPlate }
                }
            }
        }
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            visible: footer.visible && replyRow.visible && root.typing
            height: replyRow.height + 2 * root.kEdge + footer.keyboard
            color: Theme.surface
        }
        ColumnLayout {
            id: footer
            readonly property real keyboard: root.typing ? App.keyboardInset : 0
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: root.kEdge
            anchors.bottomMargin: root.kEdge + footer.keyboard
            spacing: root.kEdge
            Label {
                id: caption
                Layout.fillWidth: true
                text: root.story ? App.linksHtml(root.story.text) : ""
                textFormat: Text.StyledText
                color: "white"
                linkColor: "white"
                wrapMode: Text.Wrap
                visible: text.length > 0
                onLinkActivated: function(link) {
                    if (App.isAppLink(link)) {
                        App.openLink(link)
                    } else {
                        linkWarning.ask(link)
                    }
                }
                HoverHandler {
                    cursorShape: caption.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
                }
            }
            Label {
                id: seenBy
                visible: root.story !== null && root.story.mine
                text: root.story ? qsTr("Seen by %1").arg(root.story.seenBy.length) : ""
                color: "white"
                font.pixelSize: Theme.fontSmall
                TapHandler { onTapped: root.viewersShown = !root.viewersShown }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
            }
            ListView {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(root.kViewersHeight, contentHeight)
                visible: seenBy.visible && root.viewersShown
                clip: true
                model: root.story && root.story.mine ? root.story.seenBy : []
                delegate: RowLayout {
                    required property string modelData
                    width: ListView.view.width
                    spacing: root.kEdge
                    Avatar { fingerprint: modelData; size: root.kHeaderAvatar }
                    Label {
                        Layout.fillWidth: true
                        text: root.session.contactName(modelData)
                        color: "white"
                        elide: Text.ElideRight
                    }
                    Label {
                        text: root.story.reactions[modelData] || ""
                        color: "white"
                        font.pixelSize: root.kReactionSize
                        renderType: Text.NativeRendering
                    }
                }
            }
            RowLayout {
                id: replyRow
                readonly property bool writing: root.typing || replyField.displayText.trim().length > 0
                visible: root.replyable
                Layout.fillWidth: true
                spacing: root.kEdge
                TextField {
                    id: replyField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Reply...")
                    color: !root.typing ? "white" : Theme.text
                    placeholderTextColor: root.typing ? Theme.textDim : Qt.rgba(1, 1, 1, root.kHintWhite)
                    background: Rectangle {
                        radius: height / 2
                        color: "transparent"
                        border.color: root.typing ? Theme.border : Qt.rgba(1, 1, 1, root.kFaintWhite)
                    }
                    onActiveFocusChanged: root.typing = activeFocus
                    onAccepted: root.sendReply()
                }
                Label {
                    visible: !replyRow.writing && text.length > 0
                    text: root.story ? root.story.myReaction : ""
                    color: "white"
                    font.pixelSize: root.kReactionSize
                    renderType: Text.NativeRendering
                    Layout.alignment: Qt.AlignVCenter
                    Layout.leftMargin: (smileButton.width - smileButton.iconSize) / 2
                }
                PhotoButton {
                    id: smileButton
                    iconName: "smile"
                    onPhoto: !root.typing
                    tint: root.typing ? Theme.textDim : "white"
                    focusPolicy: Qt.NoFocus
                    Accessible.name: replyRow.writing ? qsTr("Emoji") : qsTr("Reaction")
                    onClicked: {
                        if (replyRow.writing) {
                            storyEmoji.visible ? storyEmoji.close() : storyEmoji.open()
                        } else {
                            reactionPicker.openFor(root.story.id, smileButton, root.contentItem)
                        }
                    }
                    EmojiPicker {
                        id: storyEmoji
                        y: -height - root.kEdge
                        x: smileButton.width - width
                        recent: root.session ? root.session.recentEmoji : []
                        onPicked: function(emoji) {
                            replyField.insert(replyField.cursorPosition, emoji)
                            root.session.rememberEmoji(emoji)
                        }
                    }
                }
                PhotoButton {
                    visible: replyField.displayText.trim().length > 0
                    iconName: "send"
                    onPhoto: !root.typing
                    tint: root.typing ? Theme.accent : "white"
                    focusPolicy: Qt.NoFocus
                    Accessible.name: qsTr("Send")
                    onClicked: root.sendReply()
                }
            }
        }
    }

    ReactionPicker {
        id: reactionPicker
        session: root.session
        onPicked: emoji => root.react(root.story.myReaction === emoji ? "" : emoji)
    }

    LinkWarningDialog { id: linkWarning }
    BotConfirm { id: confirm }
}
