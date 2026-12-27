// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var client: null
    property string base: ""
    property var account: null
    property string peer: ""
    property var chats: null
    property var lines: null
    property var names: ({})
    property var editing: null
    property string errorText: ""
    property real lastEventId: 0
    property bool watching: false
    readonly property int kThreadLimit: 100
    readonly property real kBubbleShare: 0.85
    readonly property int kBubbleSide: 10
    readonly property int kBubbleTop: 6
    readonly property int kRetryMs: 3000
    readonly property int kThreadGap: 8
    readonly property int kLineGap: 6
    readonly property int kEndSlack: 24
    readonly property int kEventWaitSeconds: 50
    readonly property int kShortFingerprint: 12
    readonly property var kReactions: ["\u{1F44D}", "❤️", "\u{1F602}", "\u{1F389}", "\u{1F440}", "✅"]
    spacing: 0
    signal aliasToAdd(string alias)

    function failed(problem) {
        root.errorText = problem
    }
    function nameOf(fingerprint) {
        const known = root.names[fingerprint]
        return known !== undefined && known.length > 0 ? known : fingerprint.slice(0, root.kShortFingerprint) + "..."
    }
    function preview(line) {
        if (line.type === "text" || line.type === "contact.request") {
            return line.outgoing ? qsTr("you: %1").arg(line.text) : line.text
        }
        return "[" + line.type + "]"
    }
    function noteText(line) {
        const kinds = {"contact.request": qsTr("Contact request"), "image": qsTr("Picture"),
            "audio": qsTr("Voice message"), "file": qsTr("File"), "video": qsTr("Video")}
        const kind = kinds[line.type] || line.type
        return line.text ? kind + ": " + line.text : kind
    }
    function when(ms) {
        return ms ? new Date(ms).toLocaleString(Qt.locale(Tr.language), Locale.ShortFormat) : ""
    }
    function refresh() {
        root.client.load([root.base + "/chats", root.base + "/contacts"], root.show)
        if (root.peer.length > 0) {
            const asked = root.peer
            root.client.load([root.base + "/messages?peer=" + encodeURIComponent(asked) + "&limit="
                + root.kThreadLimit], function(got) {
                    if (asked === root.peer) {
                        root.showLines(got[0].slice().reverse())
                    }
                })
        }
    }
    function showLines(lines) {
        const top = thread.contentY
        if (root.lines === null) {
            thread.follows = true
        }
        const first = thread.follows ? -1 : [top, top + root.kLineGap].map(y => thread.indexAt(thread.width / 2, y))
            .find(index => index >= 0)
        const held = first >= 0 ? root.lines[first] : null
        const below = held !== null ? thread.itemAtIndex(first).y - top : 0
        root.lines = lines
        if (thread.follows) {
            thread.toEnd()
            return
        }
        const now = held === null ? -1
            : lines.findIndex(line => line.sentAt === held.sentAt && line.messageId === held.messageId)
        if (now >= 0) {
            thread.positionViewAtIndex(now, ListView.Beginning)
            thread.contentY = thread.itemAtIndex(now).y - below
        }
    }
    function show(got) {
        const known = {}
        for (const contact of got[1]) {
            known[contact.fingerprint] = contact.name
        }
        root.names = known
        root.chats = got[0]
    }
    function watch() {
        if (!root.watching || !root.client) {
            return
        }
        root.client.listen(root.base + "/events?since=" + root.lastEventId + "&wait=" + root.kEventWaitSeconds,
            function(answer) {
                if (answer.lastEventId) {
                    root.lastEventId = answer.lastEventId
                }
                if (answer.events.length > 0) {
                    root.refresh()
                }
                root.watch()
            }, function() { retry.start() })
    }
    function send() {
        Qt.inputMethod.commit()
        const text = composer.text.trim()
        if (text.length === 0) {
            return
        }
        const target = root.editing
        root.editing = null
        composer.text = ""
        if (target === null) {
            thread.follows = true
            thread.toEnd()
        }
        const path = target ? root.base + "/messages/" + target.messageId : root.base + "/messages"
        root.client.call("POST", path, {peer: root.peer, text: text}, root.refresh, root.failed)
    }
    function react(line, emoji) {
        const mine = (line.reactions || []).some(function(reaction) {
            return reaction.reactor === "me" && reaction.emoji === emoji
        })
        root.client.call("POST", root.base + "/reactions", {peer: root.peer, messageId: line.messageId,
            emoji: mine ? "" : emoji}, root.refresh, root.failed)
    }
    function remove(line) {
        const target = root.base + "/messages/" + line.messageId + "?peer=" + encodeURIComponent(root.peer)
        confirm.ask(qsTr("Delete message"), qsTr("Delete the message on both sides?"), qsTr("Delete"), true, function() {
            root.client.call("DELETE", target, undefined, root.refresh, root.failed)
        })
    }
    function clear(everyone) {
        confirm.ask(everyone ? qsTr("Clear for everyone") : qsTr("Clear for me"),
            everyone ? qsTr("The conversation is deleted on both sides") : qsTr("The conversation is deleted here"),
            qsTr("Clear"), true, function() {
                root.client.call("POST", root.base + "/chats/" + root.peer + "/clear", {everyone: everyone},
                    root.refresh, root.failed)
            })
    }
    function addAlias(alias) {
        root.aliasToAdd(App.aliasSigil + alias)
    }
    function startEditing(line) {
        root.editing = line
        composer.text = line.text
        composer.forceActiveFocus()
    }

    onClientChanged: {
        if (!root.client) {
            return
        }
        root.client.open([root.base + "/chats", root.base + "/contacts"], root.show)
        if (root.peer.length > 0) {
            root.refresh()
        }
        root.watching = true
        root.watch()
    }
    onPeerChanged: {
        root.editing = null
        root.lines = null
        if (root.client) {
            root.refresh()
        }
    }
    Component.onDestruction: root.watching = false

    Timer {
        id: retry
        interval: root.kRetryMs
        onTriggered: root.watch()
    }

    BotConfirm { id: confirm }

    Bones {
        visible: root.peer.length === 0 ? root.chats === null : root.lines === null
        Layout.fillWidth: true
        Layout.margins: Theme.contentInset
        listed: true
    }
    ListView {
        visible: root.peer.length === 0
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: root.chats || []
        leftMargin: Theme.contentInset
        rightMargin: Theme.contentInset
        topMargin: Theme.contentInset
        bottomMargin: Theme.contentInset
        spacing: 8
        ScrollBar.vertical: ScrollBar { }
        header: BotHint {
            width: ListView.view.width - ListView.view.leftMargin - ListView.view.rightMargin
            visible: root.chats !== null && root.chats.length === 0
            height: visible ? implicitHeight : 0
            text: qsTr("No conversations yet")
        }
        delegate: ItemDelegate {
            id: chatRow
            required property var modelData
            width: ListView.view.width - ListView.view.leftMargin - ListView.view.rightMargin
            padding: 12
            focusPolicy: Theme.pressFocus
            background: BlockFrame { pressed: chatRow.down; hovered: chatRow.hovered }
            contentItem: ColumnLayout {
                spacing: 2
                Label {
                    Layout.fillWidth: true
                    text: root.nameOf(chatRow.modelData.peer)
                    color: Theme.text
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: root.preview(chatRow.modelData)
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
            }
            onClicked: root.peer = modelData.peer
        }
    }

    ColumnLayout {
        visible: root.peer.length > 0
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            spacing: 4
            IconButton {
                iconName: "back"
                Accessible.name: qsTr("Chats")
                onClicked: root.peer = ""
            }
            Label {
                Layout.fillWidth: true
                text: root.peer.length > 0 ? root.nameOf(root.peer) : ""
                color: Theme.text
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            IconButton {
                id: clearButton
                iconName: "trash"
                Accessible.name: qsTr("Clear")
                onClicked: clearMenu.popup(clearButton, 0, clearButton.height)
            }
        }
        ContextMenu {
            id: clearMenu
            ContextMenuItem { text: qsTr("Clear for me"); onTriggered: root.clear(false) }
            ContextMenuItem { text: qsTr("Clear for everyone"); danger: true; onTriggered: root.clear(true) }
        }
        Hairline { }

        ListView {
            id: thread
            objectName: "thread"
            property bool follows: true
            function toEnd() {
                if (thread.follows && !thread.moving) {
                    thread.positionViewAtEnd()
                }
            }
            function noteEnd() {
                thread.follows = thread.contentY + thread.height + root.kEndSlack
                    >= thread.originY + thread.contentHeight
            }
            onContentHeightChanged: Qt.callLater(thread.toEnd)
            onHeightChanged: Qt.callLater(thread.toEnd)
            onMovementEnded: thread.noteEnd()
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: root.kLineGap
            model: root.lines || []
            ScrollBar.vertical: ScrollBar { onPressedChanged: if (!pressed) { thread.noteEnd() } }
            topMargin: root.kThreadGap
            bottomMargin: root.kThreadGap
            leftMargin: Theme.contentInset
            rightMargin: Theme.contentInset
            delegate: ColumnLayout {
                id: lineItem
                required property var modelData
                readonly property bool note: modelData.type !== "text"
                readonly property bool actionable: modelData.messageId !== undefined && modelData.messageId.length > 0
                readonly property bool ownText: modelData.outgoing && modelData.type === "text"
                width: ListView.view.width - ListView.view.leftMargin - ListView.view.rightMargin
                spacing: 2
                Rectangle {
                    Layout.alignment: lineItem.modelData.outgoing ? Qt.AlignRight : Qt.AlignLeft
                    Layout.preferredWidth: Math.min(lineItem.width * root.kBubbleShare,
                        (lineItem.note ? noteText.implicitWidth : bubbleText.implicitWidth) + 2 * root.kBubbleSide)
                    implicitHeight: (lineItem.note ? noteText.implicitHeight : bubbleText.implicitHeight)
                        + 2 * root.kBubbleTop
                    radius: Theme.radius
                    color: lineItem.note ? "transparent" : (lineItem.modelData.outgoing ? Theme.bubbleOut : Theme.bubbleIn)
                    Label {
                        id: noteText
                        visible: lineItem.note
                        anchors.fill: parent
                        anchors.topMargin: root.kBubbleTop
                        anchors.leftMargin: root.kBubbleSide
                        anchors.rightMargin: root.kBubbleSide
                        text: root.noteText(lineItem.modelData)
                        color: Theme.textDim
                        wrapMode: Text.Wrap
                    }
                    BotMarkupText {
                        id: bubbleText
                        visible: !lineItem.note
                        anchors.fill: parent
                        anchors.topMargin: root.kBubbleTop
                        anchors.leftMargin: root.kBubbleSide
                        anchors.rightMargin: root.kBubbleSide
                        source: lineItem.note ? "" : lineItem.modelData.text
                        onSendRequested: function(text) {
                            root.client.call("POST", root.base + "/messages", {peer: root.peer, text: text}, root.refresh,
                                root.failed)
                        }
                        onAliasRequested: function(alias) { root.addAlias(alias) }
                    }
                }
                Label {
                    visible: lineItem.modelData.keyboard !== undefined && lineItem.modelData.keyboard !== null
                    Layout.fillWidth: true
                    horizontalAlignment: lineItem.modelData.outgoing ? Text.AlignRight : Text.AlignLeft
                    wrapMode: Text.Wrap
                    text: visible ? lineItem.modelData.keyboard.map(function(row) {
                        return row.map(function(button) { return "[" + button.text + "]" }).join(" ")
                    }).join("\n") : ""
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                Label {
                    visible: (lineItem.modelData.reactions || []).length > 0
                    Layout.alignment: lineItem.modelData.outgoing ? Qt.AlignRight : Qt.AlignLeft
                    text: (lineItem.modelData.reactions || []).map(function(reaction) { return reaction.emoji }).join(" ")
                }
                RowLayout {
                    Layout.alignment: lineItem.modelData.outgoing ? Qt.AlignRight : Qt.AlignLeft
                    spacing: 4
                    Label {
                        Layout.fillWidth: true
                        Layout.maximumWidth: Math.ceil(implicitWidth)
                        horizontalAlignment: lineItem.modelData.outgoing ? Text.AlignRight : Text.AlignLeft
                        wrapMode: Text.Wrap
                        text: root.when(lineItem.modelData.sentAt)
                            + (lineItem.modelData.edited ? qsTr(" · edited") : "")
                            + (lineItem.modelData.outgoing && lineItem.modelData.status
                                ? " · " + (lineItem.modelData.status === "read" ? qsTr("Read")
                                    : lineItem.modelData.status === "delivered" ? qsTr("Accepted by their server")
                                    : lineItem.modelData.status === "sending" ? qsTr("Sending") : qsTr("Not delivered"))
                                : "")
                        color: Theme.textDim
                        font.pixelSize: Theme.fontTiny
                    }
                    IconButton {
                        id: lineMore
                        visible: lineItem.actionable
                        iconName: "more"
                        Accessible.name: qsTr("Actions")
                        onClicked: lineMenu.popup(lineMore, 0, lineMore.height)
                    }
                }
                ContextMenu {
                    id: lineMenu
                    Repeater {
                        model: lineItem.actionable ? root.kReactions : []
                        delegate: ContextMenuItem {
                            required property string modelData
                            text: modelData
                            onTriggered: root.react(lineItem.modelData, modelData)
                        }
                    }
                    ContextMenuItem {
                        visible: lineItem.ownText
                        height: visible ? implicitHeight : 0
                        text: qsTr("Edit")
                        onTriggered: root.startEditing(lineItem.modelData)
                    }
                    ContextMenuItem {
                        visible: lineItem.ownText
                        height: visible ? implicitHeight : 0
                        danger: true
                        text: qsTr("Delete")
                        onTriggered: root.remove(lineItem.modelData)
                    }
                }
            }
        }

        Hairline { }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.contentInset
            spacing: 8
            TextField {
                id: composer
                Layout.fillWidth: true
                placeholderText: root.editing ? qsTr("Edit the message") : qsTr("Write a message")
                onAccepted: root.send()
            }
            IconButton {
                visible: root.editing !== null
                iconName: "close"
                Accessible.name: qsTr("Cancel")
                onClicked: {
                    root.editing = null
                    composer.text = ""
                }
            }
            MenuButton {
                primary: true
                text: root.editing ? qsTr("Save") : qsTr("Send")
                enabled: composer.displayText.trim().length > 0
                onClicked: root.send()
            }
        }
    }
}
