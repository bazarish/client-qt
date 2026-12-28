// Bazarish project (c) 2026
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Window
import Bazarish

Rectangle {
    id: root
    property var session: null
    readonly property bool switchedOff: root.session ? !root.session.online : false
    readonly property bool editing: root.session ? root.session.editing : false
    readonly property bool replying: root.session ? root.session.replying : false

    readonly property int minInputH: 38
    readonly property int maxInputH:
        Math.max(minInputH, Math.round((Window.height > 0 ? Window.height : 600) * 0.30))
    readonly property int kAttachMenuGap: 8
    readonly property int kPairedButtonWidth: 40
    readonly property int kBarIconSize: 27
    readonly property real kSendPressGrowth: 1.1
    readonly property int kSendPressMs: 90
    readonly property int kMentionListWidth: 260
    readonly property int kMentionRowPadding: 12
    readonly property int kMentionRowSpacing: 7
    // The Basic style's text area padding, kept so the field looks the same.
    readonly property int kFieldPadding: 6
    readonly property var kForms: [
        { name: qsTr("bold"), open: "**", close: "**", key: Qt.Key_B },
        { name: qsTr("italic"), open: "*", close: "*", key: Qt.Key_I },
        { name: qsTr("strikethrough"), open: "~~", close: "~~", key: Qt.Key_X, shift: true },
        { name: qsTr("code"), open: "```", close: "```", key: Qt.Key_E },
        { name: qsTr("command"), open: "!!", close: "!!" }
    ]

    readonly property int pendingCount: pendingStrip.count
    readonly property int textRoom: root.session ? root.session.textRoom : 0
    property int textBytes: 0
    readonly property int roomLeft: root.textRoom - root.textBytes
    readonly property int kRoomWarnBytes: 5 * 1024
    readonly property int kThumbSize: 52
    readonly property int kThumbGap: 6
    readonly property int kCloseSize: 20
    readonly property int kCloseOverhang: 6
    readonly property int kInsertSpread: 8
    readonly property int kSpreadMs: 120
    readonly property int kThumbRowsShown: 3
    readonly property int kDraftKeepMs: 1000

    function holdToRoom() {
        const bytes = App.utf8Bytes(input.text)
        if (bytes > root.textRoom && bytes > root.textBytes) {
            const at = input.cursorPosition
            const kept = App.cutToUtf8Bytes(input.text, Math.max(root.textRoom, root.textBytes))
            input.text = kept
            input.cursorPosition = Math.min(at, kept.length)
            return
        }
        root.textBytes = bytes
    }

    function sendClipboardPicture() {
        if (root.session) {
            root.session.attachClipboardPicture()
        }
    }


    readonly property int inputH:
        Math.min(maxInputH, Math.max(minInputH, Math.ceil(input.laidOutHeight) + 18))

    Layout.fillWidth: true
    implicitHeight: col.implicitHeight
    color: Theme.surface

    function wrapSelection(open, close) {
        const from = input.selectionStart
        const to = input.selectionEnd
        if (to <= from) {
            return
        }
        const chosen = input.text.substring(from, to)
        input.remove(from, to)
        input.insert(from, open + chosen + close)
        input.select(from + open.length, from + open.length + chosen.length)
        input.forceActiveFocus()
    }

    // The word still being composed on a phone counts: the choices follow every letter.
    readonly property var mention: root.session && root.session.activeMembers.length > 0
        && input.activeFocus
        ? root.session.mentionAt(input.text.substring(0, input.cursorPosition) + input.preeditText)
        : ({})
    readonly property var mentionChoices: root.mention.choices || []

    function insertMention(name) {
        const written = root.session.mentionText(name) + " "
        const at = input.cursorPosition
        input.insert(at, written)
        input.cursorPosition = at + written.length
        input.forceActiveFocus()
    }

    function completeMention(name) {
        const from = root.mention.from
        const written = root.session.mentionText(name) + " "
        input.remove(from, input.cursorPosition)
        input.insert(from, written)
        input.cursorPosition = from + written.length
    }

    property string draftPeer: ""
    property bool restoring: false

    function showText(text) {
        root.restoring = true
        input.text = text
        input.cursorPosition = input.length
        root.restoring = false
    }

    function send() {
        if (!root.session) {
            return
        }
        const t = input.text.trim()
        if (root.roomLeft < 0) {
            return
        }
        if (root.editing) {
            root.session.commitEdit(t)
            return
        }
        if (root.pendingCount > 0) {
            root.session.sendPending(t)
        } else if (t.length > 0) {
            root.session.sendText(t)
        }
        root.session.keepDraft(root.session.activePeer, "")
        root.showText("")
    }

    Timer {
        id: draftKeeper
        interval: root.kDraftKeepMs
        onTriggered: if (root.session && !root.editing) {
            root.session.keepDraft(root.draftPeer, input.text)
        }
    }

    Component.onCompleted: {
        if (root.session) {
            root.draftPeer = root.session.activePeer
            root.showText(root.session.draftFor(root.draftPeer))
        }
    }
    Component.onDestruction: {
        if (root.session && !root.editing) {
            root.session.keepDraft(root.draftPeer, input.text)
        }
    }

    Connections {
        target: root.session
        function onEditingChanged() {
            if (root.session.editing) {
                root.session.keepDraft(root.session.activePeer, input.text)
                root.showText(root.session.editingText)
                input.forceActiveFocus()
                input.deselect()
            } else {
                root.showText(root.session.draftFor(root.session.activePeer))
            }
        }
        function onReplyingChanged() {
            if (root.session.replying) {
                input.forceActiveFocus()
            }
        }
        function onActivePeerChanged() {
            if (root.session.editing) {
                root.session.cancelEdit()
            } else {
                root.session.keepDraft(root.draftPeer, input.text)
            }
            root.session.stoppedTyping()
            root.draftPeer = root.session.activePeer
            root.showText(root.session.draftFor(root.draftPeer))
            if (root.session.activePeer.length > 0 && !App.mobile) {
                Qt.callLater(function() { input.forceActiveFocus() })
            }
        }
    }

    ColumnLayout {
        id: col
        anchors.fill: parent
        spacing: 0

        RowLayout {
            visible: root.editing
            Layout.fillWidth: true
            Layout.preferredHeight: 26
            Layout.leftMargin: 10
            Layout.rightMargin: 6
            spacing: 8
            Rectangle { Layout.preferredWidth: 3; Layout.preferredHeight: 18; radius: 1; color: Theme.accent }
            Label {
                Layout.fillWidth: true
                text: qsTr("Editing message")
                color: Theme.accent
                font.pixelSize: Theme.fontSmall
                font.weight: Font.Medium
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.Wrap
            }
            IconButton {
                Accessible.name: qsTr("Cancel")
                iconName: "close"
                onClicked: root.session.cancelEdit()
            }
        }

        RowLayout {
            visible: root.replying
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            Layout.leftMargin: 10
            Layout.rightMargin: 6
            spacing: 8
            Rectangle { Layout.preferredWidth: 3; Layout.preferredHeight: 22; radius: 1; color: Theme.accent }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: qsTr("Reply to %1").arg(root.session ? root.session.replyingSender : "")
                    color: Theme.accent
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    visible: root.session && root.session.replyingText.length > 0
                    text: root.session ? App.markupPlain(root.session.replyingText) : ""
                    color: Theme.textDim
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    Layout.fillWidth: true
                }
            }
            IconButton {
                Accessible.name: qsTr("Cancel")
                iconName: "close"
                onClicked: root.session.cancelReply()
            }
        }

        GridView {
            id: pendingStrip
            visible: count > 0
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.topMargin: 6
            readonly property int columns: Math.max(1, Math.floor(width / cellWidth))
            readonly property int rows: Math.ceil(count / columns)
            Layout.preferredHeight: Math.min(rows, root.kThumbRowsShown) * cellHeight
            cellWidth: root.kThumbSize + root.kCloseOverhang + root.kThumbGap
            cellHeight: root.kThumbSize + root.kCloseOverhang + root.kThumbGap
            clip: true
            interactive: !dragging && rows > root.kThumbRowsShown
            property bool dragging: false
            property int dragFrom: -1
            property int dragTo: -1
            model: root.session ? root.session.pending : null
            delegate: Item {
                id: thumb
                required property int index
                required property string key
                required property bool picture
                required property bool folder
                required property string name
                property point shift: Qt.point(0, 0)
                readonly property int slot: thumb.index < pendingStrip.dragFrom
                    ? thumb.index : thumb.index - 1
                readonly property bool besideTarget: pendingStrip.dragFrom >= 0
                    && thumb.index !== pendingStrip.dragFrom
                    && Math.floor(thumb.slot / pendingStrip.columns)
                        === Math.floor(pendingStrip.dragTo / pendingStrip.columns)
                property real spread: !thumb.besideTarget ? 0
                    : (thumb.slot < pendingStrip.dragTo ? -root.kInsertSpread : root.kInsertSpread)
                Behavior on spread { NumberAnimation { duration: root.kSpreadMs } }
                width: root.kThumbSize + root.kCloseOverhang
                height: root.kThumbSize + root.kCloseOverhang
                z: thumbDrag.active ? 1 : 0
                Rectangle {
                    id: face
                    width: root.kThumbSize
                    height: root.kThumbSize
                    x: thumbDrag.active ? thumb.shift.x : thumb.spread
                    y: root.kCloseOverhang + (thumbDrag.active ? thumb.shift.y : 0)
                    radius: Theme.radiusSmall
                    color: Theme.surfaceAlt
                    border.color: Theme.border
                    clip: true
                    Image {
                        anchors.fill: parent
                        visible: thumb.picture
                        source: thumb.picture && root.session
                            ? "image://picture/" + root.session.accountId + "/" + thumb.key : ""
                        fillMode: Image.PreserveAspectCrop
                        sourceSize.width: root.kThumbSize * 2
                        asynchronous: true
                    }
                    ColumnLayout {
                        visible: !thumb.picture
                        anchors.fill: parent
                        anchors.margins: 4
                        spacing: 0
                        Icon {
                            name: thumb.folder ? "folder" : "file"
                            color: Theme.textDim
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Label {
                            text: thumb.name
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall - 2
                            elide: Text.ElideMiddle
                            horizontalAlignment: Text.AlignHCenter
                            Layout.fillWidth: true
                        }
                    }
                }
                Rectangle {
                    x: face.x + face.width - width + root.kCloseOverhang
                    y: face.y - root.kCloseOverhang
                    width: root.kCloseSize
                    height: root.kCloseSize
                    radius: width / 2
                    color: Theme.chipOnPhoto
                    border.color: Theme.border
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Remove")
                    Icon {
                        anchors.centerIn: parent
                        name: "close"
                        color: Theme.chipOnPhotoInk
                        size: root.kCloseSize / 2
                    }
                    TapHandler { onTapped: root.session.dropAttachment(thumb.index) }
                }
                DragHandler {
                    id: thumbDrag
                    target: null
                    function target() {
                        const moved = thumb.index + Math.round(thumb.shift.x / pendingStrip.cellWidth)
                            + Math.round(thumb.shift.y / pendingStrip.cellHeight) * pendingStrip.columns
                        const pictures = root.session.pending.pictures
                        const first = thumb.picture ? 0 : pictures
                        const last = thumb.picture ? pictures - 1 : pendingStrip.count - 1
                        return Math.max(first, Math.min(last, moved))
                    }
                    onTranslationChanged: if (active) {
                        thumb.shift = translation
                        pendingStrip.dragTo = thumbDrag.target()
                    }
                    onActiveChanged: {
                        pendingStrip.dragging = active
                        if (active) {
                            pendingStrip.dragFrom = thumb.index
                            pendingStrip.dragTo = thumb.index
                            return
                        }
                        const to = thumbDrag.target()
                        thumb.shift = Qt.point(0, 0)
                        pendingStrip.dragFrom = -1
                        pendingStrip.dragTo = -1
                        root.session.moveAttachment(thumb.index, to)
                    }
                }
            }
        }

        Flow {
            visible: !App.mobile && input.activeFocus && input.selectedText.length > 0
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.topMargin: 4
            spacing: 6

            Repeater {
                model: root.kForms
                delegate: FormatChip {
                    required property var modelData
                    form: modelData
                    onClicked: root.wrapSelection(modelData.open, modelData.close)
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.topMargin: (Theme.barHeight - root.minInputH) / 2
            Layout.bottomMargin: (Theme.barHeight - root.minInputH) / 2
            spacing: 6

            RowLayout {
                spacing: 0
                Layout.alignment: Qt.AlignBottom
                // Taking focus from the field would close a phone's keyboard under the finger.
                IconButton {
                    id: attachButton
                    Accessible.name: qsTr("Attach")
                    iconName: "attach"
                    iconSize: root.kBarIconSize
                    focusPolicy: Qt.NoFocus
                    visible: !root.editing
                    enabled: !root.switchedOff
                    Layout.preferredWidth: root.kPairedButtonWidth
                    Layout.preferredHeight: root.minInputH
                    onClicked: attachMenu.popup(attachButton, 0,
                        -attachMenu.implicitHeight - root.kAttachMenuGap)
                }
                IconButton {
                    Accessible.name: qsTr("Emoji")
                    iconName: "smile"
                    iconSize: root.kBarIconSize
                    focusPolicy: Qt.NoFocus
                    enabled: !root.switchedOff
                    Layout.preferredWidth: root.kPairedButtonWidth
                    Layout.preferredHeight: root.minInputH
                    onClicked: emojiPicker.visible ? emojiPicker.close() : emojiPicker.open()
                    EmojiPicker {
                        id: emojiPicker
                        y: -height - root.kAttachMenuGap
                        recent: root.session ? root.session.recentEmoji : []
                        onPicked: function(emoji) {
                            input.insert(input.cursorPosition, emoji)
                            if (root.session) {
                                root.session.rememberEmoji(emoji)
                            }
                        }
                    }
                }
            }

            Rectangle {
                id: inputFrame
                Layout.fillWidth: true
                Layout.preferredHeight: root.inputH
                color: "transparent"

                // Never takes the focus: a phone keyboard stays open while a name is chosen.
                Popup {
                    id: mentionList
                    visible: root.mentionChoices.length > 0
                    y: -height - root.kAttachMenuGap
                    width: Math.min(inputFrame.width, root.kMentionListWidth)
                    padding: 4
                    modal: false
                    focus: false
                    closePolicy: Popup.NoAutoClose
                    background: Rectangle {
                        color: Theme.surface
                        radius: Theme.radiusSmall
                        border.color: Theme.border
                        border.width: 1
                    }
                    contentItem: Column {
                        Repeater {
                            model: root.mentionChoices
                            delegate: ItemDelegate {
                                id: choice
                                required property string modelData
                                width: mentionList.availableWidth
                                focusPolicy: Qt.NoFocus
                                leftPadding: root.kMentionRowPadding
                                rightPadding: root.kMentionRowPadding
                                topPadding: root.kMentionRowSpacing
                                bottomPadding: root.kMentionRowSpacing
                                implicitHeight: implicitContentHeight + topPadding + bottomPadding
                                contentItem: Label {
                                    text: choice.modelData
                                    color: Theme.text
                                    elide: Text.ElideRight
                                    verticalAlignment: Text.AlignVCenter
                                }
                                background: Rectangle {
                                    radius: Theme.radiusSmall
                                    color: choice.down || choice.hovered
                                        || (!App.mobile && root.mentionChoices.length === 1)
                                        ? Theme.surfaceAlt : "transparent"
                                }
                                onClicked: root.completeMention(choice.modelData)
                            }
                        }
                    }
                }

                Label {
                    visible: root.roomLeft < root.kRoomWarnBytes
                    z: 1
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.rightMargin: 6
                    anchors.bottomMargin: 2
                    text: root.roomLeft >= 0 ? qsTr("%1 left").arg(App.humanBytes(root.roomLeft))
                        : qsTr("%1 over").arg(App.humanBytes(-root.roomLeft))
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall - 1
                }

                ScrollView {
                    id: inputScroll
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    anchors.topMargin: 2
                    anchors.bottomMargin: 2
                    clip: true
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    contentWidth: availableWidth
                    contentHeight: input.laidOutHeight + input.topPadding + input.bottomPadding

                    // A Controls TextArea drops the selection of an Android long press when the finger lifts.
                    TextEdit {
                        id: input
                        width: inputScroll.availableWidth
                        height: Math.max(laidOutHeight + topPadding + bottomPadding,
                            inputScroll.availableHeight)
                        topPadding: root.kFieldPadding
                        bottomPadding: root.kFieldPadding
                        rightPadding: root.kFieldPadding
                        leftPadding: root.kFieldPadding
                        enabled: !root.switchedOff
                        color: Theme.text
                        selectionColor: inputScroll.palette.highlight
                        selectedTextColor: inputScroll.palette.highlightedText
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        inputMethodHints: App.hardwareKeyboard ? Qt.ImhNoPredictiveText : Qt.ImhNone
                        // Qt 6.8 leaves out of contentHeight a composing word that wraps in an empty field.
                        readonly property real laidOutHeight: lineCount > 0
                            ? Math.max(contentHeight, positionToRectangle(length).bottom - topPadding)
                            : contentHeight
                        readonly property var selectionForms: root.kForms
                        function applyForm(open, close) {
                            root.wrapSelection(open, close)
                        }
                        function pasteFromMenu() {
                            if (App.clipboardHasImage()) {
                                root.sendClipboardPicture()
                            } else {
                                input.paste()
                            }
                        }
                        TapHandler {
                            enabled: App.mobile
                            acceptedDevices: PointerDevice.TouchScreen
                            onTapped: function(point) { TextSelection.tapped(input, point.position) }
                            onLongPressed: TextSelection.longPressed(input, point.position)
                        }
                        function noteTyping() {
                            if (!root.session || root.restoring) {
                                return
                            }
                            if (input.activeFocus
                                    && (input.length > 0 || input.preeditText.length > 0)) {
                                root.session.typed()
                            } else {
                                root.session.stoppedTyping()
                            }
                        }
                        onTextChanged: {
                            root.holdToRoom()
                            input.noteTyping()
                            if (!root.restoring) {
                                draftKeeper.start()
                            }
                        }
                        onPreeditTextChanged: input.noteTyping()
                        onActiveFocusChanged: {
                            if (!input.activeFocus && root.session) {
                                root.session.stoppedTyping()
                            }
                        }
                        onCursorRectangleChanged: {
                            const view = inputScroll.contentItem
                            const at = input.cursorRectangle
                            if (at.top <= view.contentY + input.topPadding) {
                                view.contentY = Math.max(0, at.top - input.topPadding)
                            } else if (at.bottom >= view.contentY + view.height - input.bottomPadding) {
                                view.contentY = Math.min(view.contentHeight - view.height,
                                    at.bottom - view.height + input.bottomPadding)
                            }
                        }

                        Label {
                            x: input.leftPadding
                            y: input.topPadding
                            width: input.width - input.leftPadding - input.rightPadding
                            visible: input.length === 0 && input.preeditText.length === 0
                            text: root.switchedOff
                                ? qsTr("This account is switched off — switch it on to write")
                                : (root.editing ? qsTr("Edit message...")
                                    : (root.replying ? qsTr("Reply...") : qsTr("Message...")))
                            color: Theme.textDim
                            font: input.font
                            elide: Text.ElideRight
                        }
                        Keys.onReturnPressed: function(event) {
                            if (App.mobile || (event.modifiers & Qt.ShiftModifier)) {
                                event.accepted = false
                            } else {
                                root.send()
                                event.accepted = true
                            }
                        }
                        Keys.onEnterPressed: function(event) {
                            if (App.mobile || (event.modifiers & Qt.ShiftModifier)) {
                                event.accepted = false
                            } else {
                                root.send()
                                event.accepted = true
                            }
                        }
                        Keys.onUpPressed: function(event) {
                            const own = App.mobile || input.length > 0 || root.editing || !root.session
                                ? ({}) : root.session.conversation.lastOwnText()
                            event.accepted = own.msgId !== undefined
                            if (event.accepted) {
                                root.session.beginEdit(own.msgId, own.e2eId, own.text)
                            }
                        }
                        Keys.onEscapePressed: function(event) {
                            event.accepted = root.editing || root.replying
                            if (root.editing) {
                                root.session.cancelEdit()
                            } else if (root.replying) {
                                root.session.cancelReply()
                            }
                        }
                        Keys.onTabPressed: function(event) {
                            const choices = root.mentionChoices
                            event.accepted = choices.length > 0
                            if (choices.length === 1) {
                                root.completeMention(choices[0])
                            }
                        }
                        Keys.onPressed: function(event) {
                            const paste = (event.key === Qt.Key_V
                                    && (event.modifiers & Qt.ControlModifier))
                                || event.key === Qt.Key_Paste
                            if (paste && App.clipboardHasImage()) {
                                root.sendClipboardPicture()
                                event.accepted = true
                                return
                            }
                            const shifted = event.modifiers === (Qt.ControlModifier | Qt.ShiftModifier)
                            if (event.modifiers !== Qt.ControlModifier && !shifted) {
                                return
                            }
                            const form = root.kForms.find((candidate) => candidate.key === event.key
                                && (candidate.shift === true) === shifted)
                            if (form !== undefined) {
                                root.wrapSelection(form.open, form.close)
                                event.accepted = true
                            }
                        }
                    }
                }
            }

            IconButton {
                id: sendButton
                Accessible.name: root.editing ? qsTr("Save") : (records ? qsTr("Record") : qsTr("Send"))
                readonly property bool records: !root.editing && root.pendingCount === 0
                    && input.length === 0 && input.preeditText.length === 0
                iconName: root.editing ? "check" : (records ? "mic" : "send")
                iconSize: root.kBarIconSize
                focusPolicy: Qt.NoFocus
                tint: Theme.green
                enabled: !root.switchedOff
                Layout.alignment: Qt.AlignBottom
                Layout.preferredHeight: root.minInputH
                // The pressed fill would sink the green below 3:1 in the light theme; the growth is the feedback.
                background: Rectangle {
                    radius: 8
                    color: sendButton.hovered && !sendButton.down ? Theme.surfaceAlt : "transparent"
                }
                onPressed: pressGrowth.restart()
                onClicked: records ? voiceSheet.open() : root.send()
                SequentialAnimation {
                    id: pressGrowth
                    NumberAnimation {
                        target: sendButton; property: "scale"
                        to: root.kSendPressGrowth; duration: root.kSendPressMs
                        easing.type: Easing.OutQuad
                    }
                    NumberAnimation {
                        target: sendButton; property: "scale"
                        to: 1; duration: root.kSendPressMs
                        easing.type: Easing.InQuad
                    }
                }
            }
        }
    }

    FileDialog {
        id: fileDialog
        fileMode: FileDialog.OpenFiles
        onAccepted: { sendOptions.folder = false; sendOptions.fileUrls = Array.from(selectedFiles); sendOptions.open() }
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Send folder")
        currentFolder: StandardPaths.writableLocation(StandardPaths.HomeLocation)
        onAccepted: { sendOptions.folder = true; sendOptions.fileUrls = [selectedFolder]; sendOptions.open() }
    }

    FileDialog {
        id: mediaDialog
        title: qsTr("Send photos and videos")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Photos and videos") + " (*.png *.jpg *.jpeg *.mp4 *.m4v *.mov *.webm *.mkv *.avi)",
            qsTr("All files") + " (*)"]
        onAccepted: if (root.session) { root.session.attachMediaFiles(selectedFiles.map(String)) }
    }

    Connections {
        target: App
        function onPicturesPicked(uris) { if (root.session) { root.session.attachMediaFiles(uris) } }
    }
    FileSendDialog {
        id: sendOptions
        session: root.session
        attach: true
    }

    ContextMenu {
        id: attachMenu
        ContextMenuItem {
            iconSize: Theme.fontEmoji
            text: qsTr("File")
            iconName: "file"
            onTriggered: fileDialog.open()
        }
        ContextMenuItem {
            iconSize: Theme.fontEmoji
            text: qsTr("Folder")
            iconName: "folder"
            onTriggered: folderDialog.open()
        }
        ContextMenuItem {
            iconSize: Theme.fontEmoji
            text: qsTr("Media")
            iconName: "image"
            readonly property bool offered: App.canPickPictures
            visible: offered
            height: offered ? implicitHeight : 0
            onTriggered: App.mobile ? App.pickPictures() : mediaDialog.open()
        }
        ContextMenuItem {
            iconSize: Theme.fontEmoji
            text: qsTr("Photo")
            iconName: "camera"
            onTriggered: photoSheet.open()
        }
        ContextMenuItem {
            iconSize: Theme.fontEmoji
            text: qsTr("Contact")
            iconName: "person"
            onTriggered: contactPick.openForContact()
        }
    }
    ForwardSheet { id: contactPick; session: root.session }

    PhotoCapture {
        id: photoSheet
        onConfirmed: function(shot) { if (root.session) { root.session.attachShot(shot) } }
    }

    VoiceRecorder {
        id: voiceSheet
        session: root.session
        parent: Overlay.overlay
        anchors.centerIn: parent
    }
}
