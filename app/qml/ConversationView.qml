// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Bazarish

Item {
    id: root
    property var session: null
    property bool narrow: false
    signal contactInfoRequested()
    signal membersRequested()
    signal callRequested()
    readonly property bool savedChat: root.session !== null
        && root.session.isSavedChat(root.session.activePeer)
    readonly property bool lookingUp: root.session !== null && root.session.activeAliasLookup
    signal addByNameRequested(string alias)
    signal downloadInfoRequested(string id)
    signal storyRequested(string storyId)

    property var pendingDeleteId: null
    property string pendingDeleteProtocol: ""
    property bool pendingDeleteOutgoing: false

    DayClock { id: clock }
    function formatDaySection(iso, language, now) {
        if (!iso || iso.length < 10) {
            return ""
        }
        const parts = iso.split("-")
        const d = new Date(Number(parts[0]), Number(parts[1]) - 1, Number(parts[2]))
        const today = new Date(now.getFullYear(), now.getMonth(), now.getDate())
        const diff = Math.round((today.getTime() - d.getTime()) / 86400000)
        if (diff === 0) {
            return qsTr("Today")
        }
        if (diff === 1) {
            return qsTr("Yesterday")
        }
        return d.toLocaleDateString(Qt.locale(language), "d MMMM yyyy")
    }

    property var chosen: ({})
    readonly property int chosenCount: Object.keys(root.chosen).length
    readonly property int chosenOwn: Object.values(root.chosen).filter(own => own).length
    readonly property bool choosing: root.chosenCount > 0
    function insertMention(name) {
        composer.insertMention(name)
    }

    function toggleChosen(msgId, outgoing) {
        const next = Object.assign({}, root.chosen)
        if (next[msgId] !== undefined) {
            delete next[msgId]
        } else {
            next[msgId] = outgoing
        }
        root.chosen = next
    }
    function clearChosen() {
        root.chosen = ({})
    }
    function chooseAcross(fromIndex, scenePoint) {
        const inList = messages.mapFromItem(null, scenePoint.x, scenePoint.y)
        const toIndex = messages.indexAt(inList.x + messages.contentX, inList.y + messages.contentY)
        if (toIndex < 0) {
            return
        }
        const next = {}
        for (let i = Math.min(fromIndex, toIndex); i <= Math.max(fromIndex, toIndex); ++i) {
            const item = messages.itemAtIndex(i)
            if (item && item.actionable) {
                next[item.rowMsgId] = item.rowOutgoing
            }
        }
        root.chosen = next
    }
    function chosenIds() {
        return Object.keys(root.chosen).map(Number)
    }
    function copyChosen() {
        const copied = root.session.copyMessages(root.chosenIds()) > 0
        window.showToast(copied ? qsTr("Copied to clipboard") : qsTr("There is no text among them"))
        if (copied) {
            root.clearChosen()
        }
    }
    Connections {
        target: root.session
        function onActivePeerChanged() { root.clearChosen() }
    }
    Shortcut {
        sequences: [StandardKey.Find]
        enabled: !App.mobile && root.visible && root.session !== null
            && root.session.activePeer.length > 0 && !root.lookingUp
        onActivated: searchPopup.openSearch()
    }
    Shortcut {
        sequences: [StandardKey.Cancel]
        enabled: root.choosing
        onActivated: root.clearChosen()
    }

    function confirmDeleteMessage(msgId, e2eId, outgoing) {
        root.pendingDeleteId = msgId
        root.pendingDeleteProtocol = e2eId
        root.pendingDeleteOutgoing = outgoing
        deleteMessageDialog.open()
    }

    function showMessage(row, localId) {
        const item = messages.itemAtIndex(row)
        const inSight = item !== null && item.y >= messages.contentY
            && item.y + item.height <= messages.contentY + messages.height
        if (!inSight) {
            messages.landAt(row, false, false)
        }
        messages.highlightId = localId
        highlightTimer.restart()
    }
    function endTextSelection() {
        if (messages.selectingText) {
            messages.selectingText.deselect()
        }
        messages.selectingText = null
    }
    function showQuoted(localId) {
        const row = messages.model ? messages.model.rowForId(localId) : -1
        if (row >= 0) {
            showMessage(row, localId)
        } else if (session) {
            session.openQuotedMessage(localId)
        }
    }

    function rowInSight(localId) {
        const row = messages.model ? messages.model.rowForId(localId) : -1
        const item = row >= 0 ? messages.itemAtIndex(row) : null
        return item !== null && item.y + item.height > messages.contentY
            && item.y < messages.contentY + messages.height
    }
    function pinToShow(pins) {
        for (let i = pins.length - 1; i >= 0; --i) {
            if (!root.rowInSight(pins[i])) {
                return pins[i]
            }
        }
        return pins.length > 0 ? pins[0] : 0
    }

    function markVisibleRead() {
        if (!session || !visible || messages.count === 0) {
            return
        }
        if (!App.inFront || App.uiLocked) {
            return
        }
        var row = messages.indexAt(messages.width / 2, messages.contentY + messages.height - 2)
        if (row < 0) {
            row = messages.count - 1
        }
        session.markReadThroughRow(row)
    }
    readonly property bool inFront: App.inFront
    onInFrontChanged: root.markVisibleRead()
    readonly property bool voiceInSight: {
        const bubble = messages.playingBubble
        if (!bubble || !root.visible) {
            return false
        }
        return bubble.y + bubble.height > messages.contentY
            && bubble.y < messages.contentY + messages.height
    }
    readonly property bool uiLocked: App.uiLocked
    onUiLockedChanged: root.markVisibleRead()

    property string retryPeer: ""
    Connections {
        target: root.session
        function onContactRequestBusy(fingerprint) { root.retryPeer = fingerprint }
        function onResendFilePickRequested() { resendPickDialog.open() }
        function onScrollToBottom() {
            root.session.saveScroll(root.session.activePeer, -1, true)
            messages.landAt(-1, false, false)
        }
    }
    FileDialog {
        id: resendPickDialog
        onAccepted: { resendSendOptions.fileUrls = [selectedFile]; resendSendOptions.open() }
    }
    FileSendDialog {
        id: resendSendOptions
        session: root.session
    }
    Timer { id: highlightTimer; interval: 1800; onTriggered: messages.highlightId = -1 }
    Timer { id: unreadFlashTimer; interval: 2500; onTriggered: messages.unreadFlashFromId = -1 }
    Timer {
        id: reactionFlashTimer
        interval: 1600
        running: true
        onTriggered: if (root.session) { root.session.forgetReactionFlash() }
    }
    Connections {
        target: root.session
        function onActivePeerChanged() { reactionFlashTimer.restart() }
        function onReactionsFlashing() {
            if (!reactionFlashTimer.running) {
                reactionFlashTimer.restart()
            }
        }
    }

    SearchPopup {
        id: searchPopup
        session: root.session
        onPictureRequested: function(source, e2eId) { imageViewer.show(source, e2eId, "") }
        onJumpRequested: function(localId) {
            close()
            if (root.session) {
                root.session.openConversationAtMessage(root.session.activePeer, localId)
            }
        }
    }

    ImageViewer { id: imageViewer; session: root.session }

    ReactionPicker {
        id: reactionPicker
        session: root.session
        onPicked: emoji => root.session.react(reactionPicker.target, emoji)
    }
    LinkWarningDialog { id: linkWarning }
    Dialog {
        id: groupActionDialog
        property string command: ""
        property string postId: ""
        property string author: ""
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
        footer: DialogButtons {
            acceptText: groupActionDialog.command === "exclude" ? qsTr("Exclude")
                : groupActionDialog.command === "block" ? qsTr("Block") : qsTr("Delete")
            danger: true
            onAccepted: groupActionDialog.accept()
            onRejected: groupActionDialog.reject()
        }
        onAccepted: {
            if (root.session) {
                root.session.sendCommand(groupActionDialog.command, groupActionDialog.postId,
                    groupActionDialog.command === "exclude"
                        ? qsTr("Exclude %1").arg(groupActionDialog.author)
                        : groupActionDialog.command === "block"
                            ? qsTr("Block %1").arg(groupActionDialog.author)
                            : qsTr("Delete for everyone"))
            }
        }
        background: DialogFrame { destructive: true }
        header: WindowHeader {
            title: groupActionDialog.command === "exclude"
                ? qsTr("Exclude %1?").arg(groupActionDialog.author)
                : groupActionDialog.command === "block"
                    ? qsTr("Block %1?").arg(groupActionDialog.author)
                    : qsTr("Delete for everyone?")
            showClose: false
        }
        contentItem: Label {
            text: groupActionDialog.command === "exclude"
                ? qsTr("They can join again")
                : groupActionDialog.command === "block"
                    ? qsTr("They cannot come back")
                    : qsTr("The post is removed for every member")
            color: Theme.text
            wrapMode: Text.Wrap
        }
    }
    ForwardSheet { id: forwardSheet; session: root.session; onForwarded: root.clearChosen() }

    Dialog {
        id: deleteChosenDialog
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
        readonly property int own: root.session && !root.session.activeIsGroup ? root.chosenOwn : 0
        footer: DialogButtons {
            acceptText: qsTr("Delete")
            danger: true
            onAccepted: deleteChosenDialog.accept()
            onRejected: deleteChosenDialog.reject()
        }
        onAccepted: {
            if (root.session) {
                root.session.deleteMessages(root.chosenIds())
            }
            root.clearChosen()
        }
        background: DialogFrame { destructive: true }
        header: WindowHeader {
            title: qsTr("Delete selected messages?")
            showClose: false
        }
        contentItem: Label {
            text: root.savedChat ? qsTr("They are removed from your other devices too")
                : deleteChosenDialog.own === 0 ? qsTr("They are removed from your devices only")
                : deleteChosenDialog.own === root.chosenCount
                ? qsTr("They are removed from the other side too")
                : qsTr("Your messages among them (%1) are removed from the other side too, the rest only from your devices").arg(deleteChosenDialog.own)
            color: Theme.text
            wrapMode: Text.Wrap
        }
    }
    BotMenuSheet { id: botMenuSheet; session: root.session }
    Dialog {
        id: deleteMessageDialog
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
        readonly property bool choosing: root.pendingDeleteOutgoing && !root.savedChat
        function erase(everyone) {
            if (root.session && root.pendingDeleteId !== null) {
                root.session.deleteMessage(root.pendingDeleteId, root.pendingDeleteProtocol,
                    root.pendingDeleteOutgoing, everyone)
            }
            root.pendingDeleteId = null
            deleteMessageDialog.close()
        }
        footer: DialogButtons {
            acceptText: deleteMessageDialog.choosing ? qsTr("For everyone") : qsTr("Delete")
            danger: true
            showCancel: deleteMessageDialog.choosing
            cancelOnOwnLine: root.narrow
            cancelText: qsTr("Cancel")
            rejectText: deleteMessageDialog.choosing ? qsTr("On my side") : qsTr("Cancel")
            onAccepted: deleteMessageDialog.erase(root.savedChat || deleteMessageDialog.choosing)
            onRejected: deleteMessageDialog.choosing ? deleteMessageDialog.erase(false) : deleteMessageDialog.reject()
            onCancelled: deleteMessageDialog.reject()
        }
        onRejected: root.pendingDeleteId = null
        background: DialogFrame { destructive: true }
        header: WindowHeader {
            title: qsTr("Delete message")
            showClose: false
        }
        contentItem: Label {
            text: root.savedChat
                ? qsTr("Delete this message? It is removed from your other devices too.")
                : deleteMessageDialog.choosing
                ? qsTr("Delete the message for everyone or only on your side?")
                : qsTr("Delete the message on your side?")
            color: Theme.text
            wrapMode: Text.Wrap
        }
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
                anchors.leftMargin: root.narrow ? 2 : 12
                anchors.rightMargin: 6
                spacing: 10
                IconButton {
                    Accessible.name: qsTr("Back")
                    visible: root.narrow
                    iconName: "back"
                    onClicked: if (root.session) { root.session.closeConversation() }
                    UnreadBadge {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 2
                        count: (root.session ? root.session.unreadOtherChats : 0) + App.unreadElsewhere
                    }
                }
                SavedMark {
                    visible: root.savedChat
                    size: 38
                    iconSize: 20
                }
                Avatar {
                    visible: !root.savedChat
                    fingerprint: root.session ? root.session.activePeer : ""
                    kind: peerLine.kind
                    size: 38
                    enlargeable: true
                }
                ColumnLayout {
                    spacing: 0
                    Layout.fillWidth: true
                    RowLayout {
                        spacing: 6
                        Layout.fillWidth: true
                        Item {
                            visible: peerLine.online && !root.savedChat
                            implicitWidth: Theme.typingPencil
                            implicitHeight: Theme.typingPencil
                            Rectangle {
                                visible: !peerLine.typing
                                anchors.centerIn: parent
                                width: Theme.presenceDot
                                height: width
                                radius: width / 2
                                color: Theme.greenFill
                            }
                            Icon {
                                visible: peerLine.typing
                                anchors.centerIn: parent
                                name: "edit"
                                color: Theme.green
                                size: Theme.typingPencil
                                weight: Theme.typingPencilWeight
                            }
                        }
                        Label {
                            text: root.session ? root.session.activePeerName : ""
                            color: Theme.text
                            font.weight: Font.Medium
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Item {
                                x: parent.effectiveHorizontalAlignment === Text.AlignRight ? parent.width - width : 0
                                width: Math.min(parent.contentWidth, parent.width)
                                height: parent.height
                                TapHandler {
                                    enabled: !root.lookingUp
                                    onTapped: root.contactInfoRequested()
                                }
                                HoverHandler {
                                    enabled: !root.lookingUp
                                    cursorShape: Qt.PointingHandCursor
                                }
                            }
                        }
                    }
                    RowLayout {
                        id: groupLine
                        visible: root.session !== null && root.session.activeIsGroup
                        spacing: 6
                        Layout.fillWidth: true
                        Label {
                            readonly property bool listHeld: root.session !== null
                                && root.session.activeMemberListHeld && !root.lookingUp
                            text: root.session && root.session.activeIsChannel
                                ? qsTr("Subscribers: %1").arg(root.session.activeGroupMembers)
                                : qsTr("Members: %1").arg(root.session ? root.session.activeGroupMembers : 0)
                            color: Theme.textFaint
                            font.pixelSize: Theme.fontSmall
                            elide: Text.ElideRight
                            Item {
                                x: parent.effectiveHorizontalAlignment === Text.AlignRight ? parent.width - width : 0
                                width: Math.min(parent.contentWidth, parent.width)
                                height: parent.height
                                TapHandler {
                                    enabled: parent.parent.listHeld
                                    onTapped: root.membersRequested()
                                }
                                HoverHandler {
                                    enabled: parent.parent.listHeld
                                    cursorShape: Qt.PointingHandCursor
                                }
                            }
                        }
                    }
                    RowLayout {
                        id: peerLine
                        readonly property string peer: root.session ? root.session.activePeer : ""
                        readonly property string kind: root.session && peer.length > 0
                            && root.session.contactsRevision >= 0 ? root.session.contactKind(peer) : ""
                        readonly property bool typing: root.session !== null && root.session.presenceRevision >= 0
                            && root.session.peerTyping(peer)
                        readonly property bool online: root.session !== null && root.session.presenceRevision >= 0
                            && root.session.peerOnline(peer)
                        readonly property string status: root.session && root.session.contactsRevision >= 0
                            && peer.length > 0 && kind === "user"
                            ? root.session.contactStatus(peer).replace(/\n/g, " ") : ""
                        visible: root.session !== null && !root.session.activeIsGroup && !root.savedChat
                            && (kind === "bot" || kind === "seeder" || status.length > 0)
                        spacing: 6
                        Layout.fillWidth: true
                        Label {
                            visible: peerLine.kind === "bot" || peerLine.kind === "seeder"
                            text: peerLine.kind === "seeder" ? qsTr("Seeder") : qsTr("bot")
                            color: Theme.textFaint
                            font.pixelSize: Theme.fontSmall
                        }
                        Label {
                            visible: peerLine.status.length > 0
                            text: peerLine.status
                            color: Theme.textFaint
                            font.pixelSize: Theme.fontSmall
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
                IconButton {
                    Accessible.name: qsTr("Search")
                    visible: !root.lookingUp
                    iconName: "search"
                    onClicked: searchPopup.openSearch()
                }
                IconButton {
                    Accessible.name: qsTr("Call")
                    readonly property string kind: root.session && root.session.contactsRevision >= 0
                        ? root.session.contactKind(root.session.activePeer) : ""
                    visible: !root.savedChat && !root.lookingUp && kind === "user"
                    iconName: "call"
                    onClicked: root.callRequested()
                }
                IconButton {
                    Accessible.name: qsTr("Contact info")
                    visible: !root.lookingUp
                    iconName: "info"
                    onClicked: root.contactInfoRequested()
                }
            }
            Rectangle {
                anchors.fill: parent
                visible: root.choosing
                color: Theme.surface
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: root.narrow ? 2 : 12
                    anchors.rightMargin: 6
                    spacing: 10
                    IconButton {
                        Accessible.name: qsTr("Cancel")
                        iconName: "close"
                        onClicked: root.clearChosen()
                    }
                    Label {
                        text: qsTr("Selected: %1").arg(root.chosenCount)
                        color: Theme.text
                        font.weight: Font.Medium
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    IconButton {
                        Accessible.name: qsTr("Copy")
                        iconName: "copy"
                        onClicked: root.copyChosen()
                    }
                    IconButton {
                        Accessible.name: qsTr("Forward")
                        iconName: "forward"
                        onClicked: forwardSheet.openForMany(root.chosenIds())
                    }
                    IconButton {
                        Accessible.name: qsTr("Delete")
                        iconName: "trash"
                        onClicked: deleteChosenDialog.open()
                    }
                }
            }
        }
        Hairline { }

        RowLayout {
            id: botMenuStrip
            visible: root.session !== null && root.session.activeBotMenu.length > 0
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 6
            Layout.topMargin: 4
            Layout.bottomMargin: 4
            spacing: 8
            Label {
                text: qsTr("Bot menu")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            MenuButton {
                text: qsTr("Open")
                onClicked: botMenuSheet.open()
            }
            TapHandler { onTapped: botMenuSheet.open() }
        }
        Hairline { visible: botMenuStrip.visible }

        RowLayout {
            id: groupSettingsStrip
            visible: root.session !== null && root.session.activeIsGroup
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 6
            Layout.topMargin: 4
            Layout.bottomMargin: 4
            spacing: 8
            readonly property int kAskHoldMs: 10000
            function ask() {
                root.session.sendCommand("settings", "", qsTr("Account settings"))
                askHold.restart()
            }
            Timer { id: askHold; interval: groupSettingsStrip.kAskHoldMs }
            Label {
                text: qsTr("Account settings")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            MenuButton {
                text: qsTr("Request")
                enabled: !askHold.running
                onClicked: groupSettingsStrip.ask()
            }
            TapHandler {
                enabled: !askHold.running
                onTapped: groupSettingsStrip.ask()
            }
        }
        Hairline { visible: groupSettingsStrip.visible }

        RowLayout {
            id: seederLine
            readonly property var state: root.session && root.session.contactsRevision >= 0
                && peerLine.kind === "seeder" ? root.session.seederState(peerLine.peer) : ({})
            readonly property bool serving: seederLine.state.service === "active"
            readonly property real kQuotaBarWidth: 96
            visible: peerLine.kind === "seeder" && seederLine.state.service !== undefined
            spacing: 6
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.topMargin: 6
            Layout.bottomMargin: 6
            Rectangle {
                width: Theme.presenceDot
                height: width
                radius: width / 2
                color: seederLine.serving ? Theme.greenFill : Theme.danger
            }
            Label {
                text: seederLine.serving ? qsTr("Accepts files") : qsTr("Does not accept files")
                color: Theme.textFaint
                font.pixelSize: Theme.fontSmall
            }
            ProgressBar {
                Layout.preferredWidth: seederLine.kQuotaBarWidth
                Layout.fillWidth: root.narrow
                Layout.preferredHeight: 4
                from: 0
                to: Math.max(1, seederLine.state.quota || 0)
                value: seederLine.state.used || 0
            }
            Label {
                text: App.humanBytes(seederLine.state.used || 0) + "/" + App.humanBytes(seederLine.state.quota || 0)
                color: Theme.textFaint
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
                Layout.fillWidth: !root.narrow
            }
        }
        Hairline { visible: seederLine.visible }

        RowLayout {
            id: pinStrip
            objectName: "pinStrip"
            readonly property var pins: root.session ? root.session.activePins : []
            property int sightTick: 0
            readonly property int shown: {
                pinStrip.sightTick
                return root.pinToShow(pinStrip.pins)
            }
            readonly property var preview: root.session && pinStrip.shown > 0
                ? root.session.pinPreview(pinStrip.shown) : ({})
            visible: pinStrip.pins.length > 0
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.topMargin: 4
            Layout.bottomMargin: 4
            spacing: 8
            Icon { name: "pin"; color: Theme.accent; size: 16 }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: qsTr("Pinned message")
                    color: Theme.accent
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    objectName: "pinText"
                    text: pinStrip.preview.text || ""
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    textFormat: Text.PlainText
                    maximumLineCount: 1
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
            TapHandler { onTapped: root.showQuoted(pinStrip.shown) }
            Connections {
                target: messages
                function onContentYChanged() { pinStrip.sightTick += 1 }
                function onHeightChanged() { pinStrip.sightTick += 1 }
                function onCountChanged() { pinStrip.sightTick += 1 }
            }
        }
        Hairline { visible: pinStrip.visible }

        Item {
            id: listPane
            Layout.fillWidth: true
            Layout.fillHeight: true

            Rectangle {
                anchors.fill: parent
                color: Theme.chatBg
            }

            ListView {
                id: messages
                property TextEdit selectingText: null
                property Item playingBubble: null
                ScrollBoost {
                    id: wheel
                    flickable: messages
                    onWheelingChanged: {
                        if (wheel.wheeling && messages.landing) {
                            messages.endLanding()
                        } else if (!wheel.wheeling && messages.stickToBottom && !messages.paging) {
                            messages.scrollToEnd()
                        }
                    }
                }
                anchors.fill: parent
                clip: true
                spacing: 6
                topMargin: 10
                readonly property int kEndGapInSpacings: 2
                bottomMargin: spacing * kEndGapInSpacings
                // Qt cancels the bubble being built against the rows after a reset, too late to find it.
                property bool resetting: false
                model: root.session && !resetting ? root.session.conversation : null
                reuseItems: true
                delegate: MessageBubble {
                    session: root.session
                    reacting: reactionPicker.visible && reactionPicker.target === model.e2eId
                    highlighted: ListView.view
                        && (ListView.view.highlightId === model.msgId
                            || (ListView.view.unreadFlashFromId >= 0 && !model.outgoing
                                && model.msgId >= ListView.view.unreadFlashFromId))
                    onDeleteRequested: function(msgId, e2eId, outgoing) {
                        root.confirmDeleteMessage(msgId, e2eId, outgoing)
                    }
                    choosing: root.choosing
                    chosen: root.chosen[model.msgId] !== undefined
                    onChosenToggled: function(msgId, outgoing) { root.toggleChosen(msgId, outgoing) }
                    onSelectionCrossed: function(scenePoint) { root.chooseAcross(index, scenePoint) }
                    onGroupActionRequested: function(command, postId, author) {
                        groupActionDialog.command = command
                        groupActionDialog.postId = postId
                        groupActionDialog.author = author
                        groupActionDialog.open()
                    }
                    onReactRequested: function(e2eId, anchor, point) {
                        reactionPicker.openFor(e2eId, anchor, messages, point)
                    }
                    onForwardRequested: function(e2eId) { forwardSheet.openFor(e2eId) }
                    onDownloadInfoRequested: function(e2eId) { root.downloadInfoRequested(e2eId) }
                    onQuoteRequested: function(localId) { root.showQuoted(localId) }
                    onStoryRequested: function(storyId) { root.storyRequested(storyId) }
                    onSelectTextRequested: function(text) {
                        messages.selectingText = text
                        text.selectAll()
                    }
                    onImageRequested: function(url, localId, name) {
                        imageViewer.show(url, localId, name)
                    }
                    onLinkRequested: function(url) { linkWarning.ask(url) }
                    onAliasRequested: function(alias) { root.addByNameRequested(alias) }
                }

                header: Item {
                    readonly property bool shown: root.session !== null && !root.session.hasMoreOlder
                        && peerLine.kind === "seeder" && root.session.contactsRevision >= 0
                        && root.session.canWriteTo(peerLine.peer)
                    visible: shown
                    width: messages.width
                    height: shown ? seederPlaque.height + 2 * Theme.spacing : 0
                    Rectangle {
                        id: seederPlaque
                        anchors.centerIn: parent
                        width: Math.min(parent.width - 4 * Theme.spacing, seederLabel.implicitWidth + 18)
                        height: seederLabel.implicitHeight + 8
                        radius: 10
                        color: Theme.surface
                        border.color: Theme.border
                        Label {
                            id: seederLabel
                            anchors.fill: parent
                            anchors.leftMargin: 9
                            anchors.rightMargin: 9
                            verticalAlignment: Text.AlignVCenter
                            horizontalAlignment: Text.AlignHCenter
                            text: qsTr("Messages with a lock in this chat are encrypted: the seeder receives and serves such files without access to their content")
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            wrapMode: Text.Wrap
                        }
                    }
                }

                section.property: "day"
                section.criteria: ViewSection.FullString
                section.delegate: Item {
                    id: sectionRoot
                    required property string section
                    width: messages.width
                    height: 30
                    Rectangle {
                        anchors.centerIn: parent
                        height: 20
                        width: dayLabel.implicitWidth + 18
                        radius: 10
                        color: Theme.surface
                        border.color: Theme.border
                        Label {
                            id: dayLabel
                            anchors.centerIn: parent
                            text: root.formatDaySection(sectionRoot.section, Tr.language, clock.today)
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                        }
                    }
                }

                property bool stickToBottom: true
                readonly property real kEndSlack: 1
                property real restingHeight: 0
                property bool autoScrolling: false
                property bool paging: false
                property var highlightId: -1
                property var unreadFlashFromId: -1
                property bool settled: true
                opacity: settled ? 1 : 0

                property bool landing: false
                property int landRow: -1
                property bool landCentre: false
                property bool landTail: false

                function endFor(viewHeight) {
                    return Math.max(originY - topMargin, originY + contentHeight + bottomMargin - viewHeight)
                }
                // positionViewAtEnd() leaves out bottomMargin.
                function scrollToEnd() {
                    autoScrolling = true
                    positionViewAtEnd()
                    contentY = endFor(height)
                    autoScrolling = false
                }
                function tailFits() {
                    const first = itemAtIndex(landRow)
                    return first !== null && root.session !== null && root.session.atNewest
                        && originY + contentHeight - first.y <= height
                }
                function applyLanding() {
                    landRow = Math.min(landRow, count - 1)
                    if (landRow >= 0) {
                        autoScrolling = true
                        positionViewAtIndex(landRow, landCentre ? ListView.Center : ListView.Beginning)
                        autoScrolling = false
                        if (!landTail || !tailFits()) {
                            return
                        }
                        landRow = -1
                        stickToBottom = true
                    }
                    scrollToEnd()
                }
                // Row -1 is the end; re-applied after each frame's polish until it holds.
                function landAt(row, centre, tail) {
                    landRow = row
                    landCentre = centre
                    landTail = tail
                    stickToBottom = row < 0 || count === 0
                    landing = true
                    applyLanding()
                    if (Window.window) {
                        Window.window.update()
                    }
                }
                function endLanding() {
                    landing = false
                    settled = true
                    if (landRow < 0) {
                        stickToBottom = root.session ? root.session.atNewest : true
                    }
                    root.markVisibleRead()
                }
                function land(fresh) {
                    settled = false
                    const target = model ? model.landing()
                        : ({row: -1, centre: false, unreadFrom: -1, highlight: -1})
                    if (fresh && target.highlight >= 0) {
                        highlightId = target.highlight
                        highlightTimer.restart()
                    }
                    if (fresh && target.unreadFrom >= 0) {
                        unreadFlashFromId = target.unreadFrom
                        unreadFlashTimer.restart()
                    }
                    landAt(target.row, target.centre, target.unreadFrom >= 0)
                }
                Connections {
                    target: messages.Window.window
                    enabled: messages.landing
                    function onAfterAnimating() {
                        const before = messages.contentY
                        messages.applyLanding()
                        if (messages.contentY === before) {
                            messages.endLanding()
                        }
                    }
                }
                onMovementStarted: if (landing) { endLanding() }
                onModelChanged: {
                    // Qt makes row 0 current; after a prepended page that item kept the boundary row's bubble.
                    currentIndex = -1
                    land(false)
                }

                function loadOlder() {
                    if (paging || landing || !root.session) {
                        return
                    }
                    paging = true
                    stickToBottom = false
                    // The view keeps the rows on screen in place itself; setting contentY would stop a fling.
                    root.session.loadOlderMessages()
                    paging = false
                }

                function loadNewer() {
                    if (paging) {
                        return
                    }
                    paging = true
                    root.session.loadNewerMessages()
                    paging = false
                }

                onContentYChanged: {
                    root.markVisibleRead()
                    if (autoScrolling || resetting || !root.session) {
                        return
                    }
                    if (moving || dragging || flicking || wheel.wheeling) {
                        stickToBottom = atYEnd && root.session.atNewest
                        const anchor = stickToBottom
                            ? -1 : indexAt(width / 2, contentY + topMargin + 2)
                        root.session.saveScroll(root.session.activePeer, anchor, stickToBottom)
                    }
                    if (!paging && !landing && contentY - originY < height
                            && root.session.hasMoreOlder) {
                        Qt.callLater(loadOlder)
                    } else if (!paging && contentY + height > contentHeight - height
                            && !root.session.atNewest) {
                        Qt.callLater(loadNewer)
                    }
                }
                // Follow the bottom as bubbles settle, but not mid-gesture: a drag past the end re-measures rows above.
                onContentHeightChanged: if (stickToBottom && !paging && !moving && !wheel.wheeling) { scrollToEnd() }
                onMovementEnded: if (stickToBottom && !paging) { scrollToEnd() }
                onHeightChanged: {
                    const restedAtEnd = Math.abs(contentY - endFor(restingHeight)) < kEndSlack
                    restingHeight = height
                    if (paging) {
                        return
                    }
                    if (restedAtEnd && root.session && root.session.atNewest) {
                        stickToBottom = true
                    }
                    if (stickToBottom || restedAtEnd) {
                        scrollToEnd()
                    }
                }

                Connections {
                    target: messages.model
                    function onRowsInserted() {
                        if (messages.paging) {
                            return
                        }
                        if (messages.model.lastMessageOutgoing()) {
                            messages.stickToBottom = true
                        }
                        if (messages.stickToBottom && root.session) {
                            root.session.saveScroll(root.session.activePeer, -1, true)
                        }
                        if (messages.stickToBottom) {
                            messages.landAt(-1, false, false)
                        }
                    }
                }
                Connections {
                    target: root.session ? root.session.conversation : null
                    function onModelAboutToBeReset() {
                        messages.cancelFlick()
                        messages.resetting = true
                    }
                    function onModelReset() {
                        messages.resetting = false
                        Qt.callLater(messages.land, true)
                    }
                }

                Component.onCompleted: land(false)
            }

            RoundButton {
                id: jumpButton
                Accessible.name: qsTr("Latest messages")
                focusPolicy: Theme.pressFocus
                // Measured by distance: the bottom can sit below the visible area, so atYEnd is unreliable.
                visible: messages.count > 0
                    && (messages.contentHeight + messages.originY
                        - messages.contentY - messages.height) > messages.height / 2
                hoverEnabled: true
                opacity: jumpButton.hovered ? 1.0 : 0.45
                Behavior on opacity { NumberAnimation { duration: 120 } }
                width: 40
                height: 40
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 16
                onClicked: if (root.session) { root.session.jumpToLatest() }
                background: Rectangle {
                    radius: width / 2
                    color: Theme.control
                    border.color: Theme.controlEdge
                }
                // RoundButton's own padding pulls a small content item off-centre.
                padding: 0
                contentItem: Item {
                    Icon {
                        anchors.centerIn: parent
                        name: "down"
                        color: Theme.accent
                        size: 18
                    }
                }
            }
        }

    RowLayout {
        visible: root.retryPeer.length > 0 && root.retryPeer === (root.session ? root.session.activePeer : "")
        Layout.fillWidth: true
        Layout.leftMargin: 12
        Layout.rightMargin: 12
        Layout.bottomMargin: 4
        spacing: 8
        Label {
            text: qsTr("The request was refused - their server is busy")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        MenuButton {
            iconName: "send"
            text: qsTr("Send the request again")
            onClicked: {
                root.session.retryContactRequest(root.retryPeer)
                root.retryPeer = ""
            }
        }
    }

    ColumnLayout {
        id: historyStrip
        readonly property int total: root.session ? root.session.activeHistoryTotal : 0
        readonly property int done: root.session ? root.session.activeHistoryDone : 0
        readonly property bool loading: done < total
        // Empty until the contact's card comes and says what the contact is.
        readonly property bool unanswered: root.session !== null && !root.savedChat
            && (peerLine.kind === "chat" || peerLine.kind === "") && peerLine.peer.length > 0
            && !root.session.activeIsGroup && root.session.contactsRevision >= 0
            && !root.session.canWriteTo(peerLine.peer)
        readonly property bool waiting: unanswered && peerLine.kind === "chat"
        visible: !root.lookingUp && (loading || waiting)
        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 10
        Layout.bottomMargin: 14
        spacing: 8
        Label {
            text: historyStrip.loading
                ? qsTr("Loading history: %1 of %2").arg(historyStrip.done).arg(historyStrip.total)
                : qsTr("Waiting for the group to answer")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        FillBar {
            visible: historyStrip.loading
            Layout.fillWidth: true
            share: historyStrip.total > 0 ? historyStrip.done / historyStrip.total : 0
            animated: true
        }
    }

    Composer {
        id: composer
        session: root.session
        visible: !root.session
            || (root.session.activeGroupWrite && !root.lookingUp && !historyStrip.loading
                && !historyStrip.unanswered)
    }
    }

    SelectionTools {
        anchors.fill: parent
        visible: App.mobile
        field: messages.selectingText
        view: messages
        bounds: messages
        active: messages.selectingText !== null
        onDismissed: root.endTextSelection()
    }
}
