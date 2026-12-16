// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Bazarish
import "Stories.js" as Stories

Item {
    id: root
    property var session: null
    signal newChatRequested()
    signal settingsRequested()
    signal appSettingsRequested()
    signal downloadsRequested()
    readonly property bool narrow: width < 300
    signal accountsRequested()

    readonly property int kOnlineDot: Theme.presenceDot + 2 * kBadgeRing
    readonly property int kTypingBadge: 20
    readonly property int kSyncPadding: 6
    readonly property int kSyncSideMargin: 12
    readonly property int kSyncBarHeight: 4
    readonly property int kBadgeRing: 2
    readonly property int kActivityArrow: 10
    readonly property real kActivityArrowWeight: 3
    readonly property int kActivityArrowInset: 3
    readonly property real kActivityArrowDim: 0.25
    readonly property int kActivityBlinkMs: 600

    component ActivityArrow: Icon {
        property bool shown: false
        visible: shown
        color: Theme.green
        size: root.kActivityArrow
        weight: root.kActivityArrowWeight
        SequentialAnimation on opacity {
            running: visible
            loops: Animation.Infinite
            NumberAnimation { from: 1; to: root.kActivityArrowDim; duration: root.kActivityBlinkMs }
            NumberAnimation { from: root.kActivityArrowDim; to: 1; duration: root.kActivityBlinkMs }
        }
    }
    readonly property int kSelectedMark: 3
    readonly property int kSelectedMarkInset: 12
    readonly property int kVisibleSettleMs: 300
    readonly property int kMentionMarkReach: 6
    readonly property int kPreviewChars: 200
    readonly property int kMillisPerDay: 86400000
    readonly property int kDayTurnGraceMs: 1000
    readonly property int kStoryRing: 2
    readonly property int kStoryRingGap: 2
    readonly property var storyGroups: Stories.groups(root.session ? root.session.stories : [],
        App.storiesInBackground)
    readonly property int unseenStories: root.storyGroups.reduce((sum, group) => sum
        + (group.mine ? 0 : group.stories.filter(story => !story.seen).length), 0)
    readonly property int seenStories: root.storyGroups.reduce((sum, group) => sum
        + (group.mine ? 0 : group.stories.filter(story => story.seen).length), 0)
    readonly property int kFoldMs: 180
    readonly property real kFoldOpenShare: 0.5
    readonly property int kFoldCloseScroll: 4
    readonly property int kUnseenBarHeight: 3
    readonly property int kUnseenBarGap: 3
    readonly property int kUnseenBarMinSegment: 6
    readonly property int kUnseenBarMargin: 8
    readonly property real kSparkShare: 0.2
    readonly property int kSparkMs: 900
    property bool storiesOpen: false
    property real storyPull: 0
    property bool storyPulling: false
    onSessionChanged: {
        root.storiesOpen = false
        root.storyPulling = false
        root.storyPull = 0
    }

    function setStoriesOpen(open) {
        if (root.storiesOpen === open) {
            return
        }
        root.storiesOpen = open
        App.tapFeedback()
    }

    function storyGroupOf(peer) {
        return root.storyGroups.find(group => !group.mine && group.author === peer)
    }

    property date today: new Date()
    readonly property string yesterdayLabel: qsTr("yesterday")
    readonly property string dayMonthPattern: qsTr("%1 %2")
    readonly property var shortMonths: [qsTr("Jan"), qsTr("Feb"), qsTr("Mar"), qsTr("Apr"),
        qsTr("May"), qsTr("Jun"), qsTr("Jul"), qsTr("Aug"), qsTr("Sep"), qsTr("Oct"), qsTr("Nov"),
        qsTr("Dec")]

    function untilNextDay(from) {
        const next = new Date(from.getFullYear(), from.getMonth(), from.getDate() + 1)
        return next.getTime() - from.getTime() + root.kDayTurnGraceMs
    }

    function formatTime(ts, today) {
        if (!ts) return ""
        const at = new Date(ts)
        const startOfToday = new Date(today.getFullYear(), today.getMonth(), today.getDate())
        const startOfThatDay = new Date(at.getFullYear(), at.getMonth(), at.getDate())
        const daysAgo = Math.round((startOfToday - startOfThatDay) / root.kMillisPerDay)
        if (daysAgo <= 0) {
            return at.toLocaleTimeString(Qt.locale(), "hh:mm")
        }
        if (daysAgo === 1) {
            return root.yesterdayLabel
        }
        return root.dayMonthPattern.arg(at.getDate()).arg(root.shortMonths[at.getMonth()])
    }

    Timer {
        running: true
        repeat: true
        interval: root.untilNextDay(root.today)
        onTriggered: root.today = new Date()
    }

    function previewText(s) {
        if (!s) {
            return ""
        }
        return s.replace(/\s+/g, " ").trim().substring(0, root.kPreviewChars)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 60
            color: Theme.surface
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 6
                spacing: 10
                Avatar {
                    fingerprint: root.session ? root.session.fingerprint : ""
                    size: 36
                    TapHandler { onTapped: root.accountsRequested() }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    RowLayout {
                        spacing: 4
                        Label {
                            text: root.session ? root.session.displayName : ""
                            color: Theme.text
                            font.weight: Font.Medium
                            elide: Text.ElideRight
                            Layout.maximumWidth: 180
                        }
                        Icon { name: "chevron"; color: Theme.textDim; size: 14 }
                        UnreadBadge { count: App.unreadElsewhere }
                    }
                    TapHandler { onTapped: root.accountsRequested() }
                }
                Item { Layout.fillWidth: true }
                LockButton { }
                IconButton {
                    visible: !root.narrow
                    iconName: "save"
                    Accessible.name: qsTr("Downloads")
                    onClicked: root.downloadsRequested()
                    ActivityArrow {
                        anchors.left: parent.left
                        anchors.bottom: parent.bottom
                        anchors.margins: root.kActivityArrowInset
                        name: "up"
                        shown: root.session !== null && root.session.uploading
                    }
                    ActivityArrow {
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: root.kActivityArrowInset
                        name: "down"
                        shown: root.session !== null && root.session.downloading
                    }
                }
                IconButton {
                    Accessible.name: qsTr("Settings")
                    visible: !root.narrow
                    iconName: "gear"
                    onClicked: root.appSettingsRequested()
                }
                IconButton {
                    Accessible.name: qsTr("Menu")
                    visible: root.narrow
                    iconName: "burger"
                    onClicked: narrowMenu.open()
                    ContextMenu {
                        id: narrowMenu
                        y: parent.height
                        ContextMenuItem { text: qsTr("New chat"); onTriggered: root.newChatRequested() }
                        ContextMenuItem { text: qsTr("Account"); onTriggered: root.settingsRequested() }
                        ContextMenuItem { text: qsTr("Downloads"); onTriggered: root.downloadsRequested() }
                        ContextMenuItem { text: qsTr("Global settings"); onTriggered: root.appSettingsRequested() }
                    }
                }
            }
        }
        Hairline { }

        Item {
            id: storyFold
            objectName: "storyFold"
            Layout.fillWidth: true
            property real shown: root.storiesOpen ? strip.implicitHeight
                : Math.min(strip.implicitHeight, root.storyPull)
            Layout.preferredHeight: shown
            visible: shown > 0
            clip: true
            Behavior on shown {
                enabled: !root.storyPulling
                NumberAnimation { duration: root.kFoldMs; easing.type: Easing.OutCubic }
            }
            StoryStrip {
                id: strip
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: implicitHeight
                session: root.session
                onPublishRequested: App.mobile ? App.pickStoryMedia() : storyDialog.open()
                onOpened: (groups, index) => storyViewer.show(groups, index)
            }
        }
        Hairline { visible: storyFold.visible }

        Item {
            id: unseenBar
            objectName: "storyBar"
            Layout.fillWidth: true
            visible: root.session !== null && !root.storiesOpen
            implicitHeight: root.kUnseenBarHeight + root.kUnseenBarMargin
            readonly property int stories: root.unseenStories + root.seenStories
            readonly property int segments: Math.max(1, Math.min(unseenBar.stories,
                Math.floor((width - 2 * root.kUnseenBarMargin + root.kUnseenBarGap)
                    / (root.kUnseenBarMinSegment + root.kUnseenBarGap))))
            readonly property int greens: root.unseenStories === 0 ? 0
                : Math.max(1, Math.round(root.unseenStories * unseenBar.segments / unseenBar.stories))
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Stories")
            Item {
                id: track
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.leftMargin: root.kUnseenBarMargin
                anchors.rightMargin: root.kUnseenBarMargin
                height: root.kUnseenBarHeight
                clip: true
                Row {
                    anchors.fill: parent
                    spacing: root.kUnseenBarGap
                    Repeater {
                        model: unseenBar.segments
                        delegate: Rectangle {
                            required property int index
                            width: (track.width - (unseenBar.segments - 1) * root.kUnseenBarGap) / unseenBar.segments
                            height: track.height
                            radius: height / 2
                            color: index < unseenBar.greens ? Theme.green : Theme.border2
                        }
                    }
                }
                Rectangle {
                    id: spark
                    width: track.width * root.kSparkShare
                    height: track.height
                    radius: height / 2
                    color: Theme.green
                    visible: sparkRun.running
                    x: -width
                    NumberAnimation on x {
                        id: sparkRun
                        running: barHover.hovered && unseenBar.greens === 0
                        loops: Animation.Infinite
                        from: -spark.width
                        to: track.width
                        duration: root.kSparkMs
                    }
                }
            }
            HoverHandler { id: barHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.setStoriesOpen(true) }
        }

        Rectangle {
            Layout.fillWidth: true
            visible: root.session !== null && root.session.syncing && root.session.reachable
            implicitHeight: syncLine.implicitHeight + 2 * root.kSyncPadding
            color: Theme.surface
            RowLayout {
                id: syncLine
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: root.kSyncSideMargin
                anchors.rightMargin: root.kSyncSideMargin
                spacing: root.kSyncSideMargin
                Label {
                    text: qsTr("Syncing")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                ProgressBar {
                    Layout.fillWidth: true
                    Layout.preferredHeight: root.kSyncBarHeight
                    from: 0
                    to: 1
                    value: root.session ? root.session.syncProgress : 0
                }
            }
        }

        Shortcut {
            sequence: "Ctrl+K"
            enabled: !App.mobile && root.visible
            onActivated: {
                chatSearch.forceActiveFocus()
                chatSearch.selectAll()
            }
        }

        TextField {
            id: chatSearch
            Layout.fillWidth: true
            Layout.margins: 8
            placeholderText: qsTr("Search chats...")
            color: Theme.text
            placeholderTextColor: Theme.textDim
            leftPadding: 10
            rightPadding: clearSearch.visible ? clearSearch.width : padding
            selectByMouse: true
            // A phone keyboard's word in progress is in displayText and not yet in text.
            onDisplayTextChanged: if (root.session) { root.session.setChatFilter(displayText) }
            background: Rectangle {
                radius: 8
                color: Theme.control
                border.color: chatSearch.activeFocus ? Theme.green : Theme.controlEdge
            }
            IconButton {
                id: clearSearch
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                height: parent.height
                width: height
                visible: chatSearch.displayText.length > 0
                iconName: "close"
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Clear")
                onClicked: chatSearch.clear()
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.session ? root.session.chatList : null
            boundsMovement: Flickable.StopAtBounds
            ScrollBoost {
                flickable: list
                onWheeledAtEdge: up => root.setStoriesOpen(up)
            }
            onVerticalOvershootChanged: {
                if (!list.dragging) {
                    return
                }
                if (list.verticalOvershoot < 0 && !root.storiesOpen) {
                    root.storyPulling = true
                    root.storyPull = -list.verticalOvershoot
                } else if (list.verticalOvershoot > root.kFoldCloseScroll && root.storiesOpen) {
                    root.setStoriesOpen(false)
                }
            }
            onDraggingChanged: {
                if (list.dragging) {
                    return
                }
                root.storyPulling = false
                if (root.storyPull >= strip.implicitHeight * root.kFoldOpenShare) {
                    root.setStoriesOpen(true)
                }
                root.storyPull = 0
            }
            topMargin: Theme.rowInset / 2
            bottomMargin: Theme.rowInset / 2
            readonly property real gutter: chatBar.visible ? chatBar.width : 0
            ScrollBar.vertical: ScrollBar { id: chatBar; policy: ScrollBar.AsNeeded }
            function reportVisible() {
                if (!root.session) {
                    return
                }
                const peers = []
                if (list.visible && list.count > 0) {
                    const first = Math.max(0, list.indexAt(list.width / 2, list.contentY))
                    const below = list.indexAt(list.width / 2, list.contentY + list.height - 1)
                    const last = below < 0 ? list.count - 1 : below
                    for (let row = first; row <= last; ++row) {
                        const item = list.itemAtIndex(row)
                        if (item !== null) {
                            peers.push(item.peer)
                        }
                    }
                }
                root.session.setVisibleChats(peers)
            }
            Timer { id: visibleSettle; interval: root.kVisibleSettleMs; onTriggered: list.reportVisible() }
            onContentYChanged: {
                visibleSettle.restart()
                if (root.storiesOpen && list.contentY - (list.originY - list.topMargin) > root.kFoldCloseScroll) {
                    root.setStoriesOpen(false)
                }
            }
            onHeightChanged: visibleSettle.restart()
            onCountChanged: visibleSettle.restart()
            onVisibleChanged: visibleSettle.restart()
            onModelChanged: visibleSettle.restart()
            Connections {
                target: list.model
                ignoreUnknownSignals: true
                function onRowsMoved() { visibleSettle.restart() }
                function onModelReset() { visibleSettle.restart() }
                function onLayoutChanged() { visibleSettle.restart() }
            }
            delegate: ItemDelegate {
                id: chatRow
                readonly property string peer: model.fingerprint
                width: ListView.view.width - list.gutter
                height: 66
                leftInset: Theme.rowInset
                rightInset: Theme.rowInset
                topInset: Theme.rowInset / 2
                bottomInset: Theme.rowInset / 2
                leftPadding: Theme.rowInset + Theme.spacing
                rightPadding: Theme.rowInset + Theme.spacing
                highlighted: root.session && root.session.activePeer === model.fingerprint
                onClicked: root.session.openConversation(model.fingerprint)
                onPressAndHold: {
                    App.holdFeedback()
                    pinMenu.popup()
                }
                background: Rectangle {
                    color: chatRow.highlighted || pinMenu.visible ? Theme.selected
                        : chatRow.hovered ? Theme.surfaceAlt : "transparent"
                    radius: Theme.radiusSmall
                    Rectangle {
                        visible: chatRow.highlighted
                        width: root.kSelectedMark
                        radius: width / 2
                        color: Theme.selectedMark
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.topMargin: root.kSelectedMarkInset
                        anchors.bottomMargin: root.kSelectedMarkInset
                    }
                }
                contentItem: RowLayout {
                    spacing: 10
                    SavedMark {
                        visible: model.saved
                        size: 44
                    }
                    Avatar {
                        visible: !model.saved
                        fingerprint: model.fingerprint
                        kind: root.session && root.session.contactsRevision >= 0
                            ? root.session.contactKind(model.fingerprint) : ""
                        size: 44
                        StoryRing {
                            readonly property var group: root.storyGroupOf(chatRow.peer)
                            visible: group !== undefined
                            anchors.centerIn: parent
                            width: parent.width + 2 * (root.kStoryRing + root.kStoryRingGap)
                            height: width
                            thickness: root.kStoryRing
                            stories: group !== undefined ? group.stories : []
                        }
                        Rectangle {
                            readonly property bool online: root.session !== null
                                && root.session.presenceRevision >= 0
                                && root.session.peerOnline(chatRow.peer)
                            // Bound to the revision itself: online stays true when typing starts.
                            readonly property bool typing: online
                                && root.session.presenceRevision >= 0
                                && root.session.activePeer !== chatRow.peer
                                && root.session.peerTyping(chatRow.peer)
                            readonly property color ring: chatRow.highlighted ? Theme.selected
                                : chatRow.hovered ? Theme.surfaceAlt : Theme.bg
                            visible: online
                            width: typing ? root.kTypingBadge : root.kOnlineDot
                            height: width
                            radius: width / 2
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            color: typing ? ring : Theme.greenFill
                            border.width: root.kBadgeRing
                            border.color: ring
                            Icon {
                                visible: parent.typing
                                anchors.centerIn: parent
                                name: "edit"
                                color: Theme.green
                                size: Theme.typingPencil
                                weight: Theme.typingPencilWeight
                            }
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        RowLayout {
                            Layout.fillWidth: true
                            Icon {
                                visible: model.pinned
                                name: "pin"
                                color: Theme.textDim
                                size: 12
                                Layout.alignment: Qt.AlignVCenter
                            }
                            Label {
                                Layout.fillWidth: true
                                text: model.name
                                color: chatRow.highlighted ? Theme.selectedInk : Theme.text
                                font.weight: Font.Medium
                                elide: Text.ElideRight
                            }
                            Label { text: root.formatTime(model.lastTime, root.today); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                text: root.previewText(model.lastText)
                                color: Theme.textDim
                                font.pixelSize: Theme.fontSmall
                                maximumLineCount: 1
                                elide: Text.ElideRight
                            }
                            Rectangle {
                                visible: model.mentions > 0
                                radius: height / 2
                                color: Theme.mentionInk
                                implicitHeight: 18
                                implicitWidth: 18
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("First unread mention")
                                Label {
                                    anchors.centerIn: parent
                                    text: "@"
                                    color: Theme.mentionMarkInk
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    anchors.margins: -root.kMentionMarkReach
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.session.openAtFirstMention(chatRow.peer)
                                }
                            }
                            Rectangle {
                                visible: model.unread > 0
                                radius: height / 2
                                color: Theme.accent
                                implicitHeight: 18
                                implicitWidth: Math.max(18, badge.implicitWidth + 10)
                                Label { id: badge; anchors.centerIn: parent; text: model.unread; color: Theme.accentText; font.pixelSize: 11 }
                            }
                        }
                    }
                }
                TapHandler {
                    // A touch carries no button, so a right-button handler would take every tap.
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    acceptedButtons: Qt.RightButton
                    onTapped: pinMenu.popup()
                }
                ContextMenu {
                    id: pinMenu
                    ContextMenuItem {
                        text: model.pinned ? qsTr("Unpin chat") : qsTr("Pin to top")
                        onTriggered: root.session.pinChat(model.fingerprint, !model.pinned)
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border; visible: !root.narrow }
        Rectangle {
            visible: !root.narrow
            Layout.fillWidth: true
            implicitHeight: Theme.barHeight
            color: Theme.surface
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 4
                BarButton {
                    iconName: "edit"
                    label: qsTr("New chat")
                    onTapped: root.newChatRequested()
                }
                BarButton {
                    iconName: "person"
                    label: qsTr("Account")
                    onTapped: root.settingsRequested()
                }
            }
        }
    }
    FileDialog {
        id: storyDialog
        title: qsTr("New story")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Photos and videos") + " (*.png *.jpg *.jpeg *.mp4 *.m4v *.mov *.webm *.mkv *.avi)"]
        onAccepted: storyComposer.start(String(selectedFile), String(selectedFile))
    }
    Connections {
        target: App
        function onStoryMediaPicked(uri, preview) { storyComposer.start(uri, preview) }
        function onStoryPickFailed(reason) { window.showToast(reason) }
    }
    StoryComposer { id: storyComposer; session: root.session }
    StoryViewer { id: storyViewer; session: root.session }

    function showStory(storyId) {
        if (!storyViewer.showStory(storyId)) {
            window.showToast(qsTr("Story unavailable"))
        }
    }

    component BarButton: Item {
        id: barButton
        property string iconName: ""
        property string label: ""
        signal tapped()
        Layout.fillWidth: true
        Layout.fillHeight: true
        Rectangle {
            anchors.fill: parent
            anchors.margins: 4
            radius: 8
            color: tap.pressed ? Theme.pressed : (hover.hovered ? Theme.surfaceAlt : "transparent")
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 2
                Icon {
                    Layout.alignment: Qt.AlignHCenter
                    name: barButton.iconName
                    color: hover.hovered ? Theme.text : Theme.textDim
                    size: 17
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: barButton.label
                    color: hover.hovered ? Theme.text : Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
            }
            HoverHandler { id: hover }
            TapHandler { id: tap; onTapped: barButton.tapped() }
        }
    }
}
