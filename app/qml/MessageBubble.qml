// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Bazarish
import "Format.js" as Format
import "Placement.js" as Placement

Item {
    id: delegate
    property var session: null
    property bool highlighted: false
    property bool reacting: false
    readonly property bool menuOpen: contextMenu.item !== null && contextMenu.item.menu.visible
    readonly property bool held: holdHandler.pressed || delegate.reacting || delegate.menuOpen
    readonly property int heldFadeMs: 120
    readonly property real heldBandOpacity: 0.45
    signal deleteRequested(var msgId, string e2eId, bool outgoing)
    signal groupActionRequested(string command, string postId, string author)
    signal imageRequested(url source, string e2eId, string name)
    signal reactRequested(string e2eId, Item anchor, var point)
    property var menuPoint: null
    signal forwardRequested(string e2eId)
    signal downloadInfoRequested(string e2eId)
    signal quoteRequested(var localId)
    signal storyRequested(string storyId)
    signal selectTextRequested(Item text)
    property bool choosing: false
    property bool chosen: false
    signal chosenToggled(var msgId, bool outgoing)
    signal selectionCrossed(point scenePoint)
    readonly property var rowMsgId: model.msgId
    readonly property bool rowOutgoing: model.outgoing
    property bool crossingOut: false
    readonly property int kChoiceSize: 22
    readonly property int kChoiceMark: 14
    readonly property real kChosenTint: 0.18
    signal aliasRequested(string alias)
    signal linkRequested(string url)
    // Taken from the event: mapping through the delegate drops an own bubble's offset.
    width: ListView.view ? ListView.view.width : 0
    height: model.folded ? 0 : isSystem ? (sysBlock.implicitHeight + 12) : (bubble.height + 4)
    visible: !model.folded

    readonly property bool offersSends: !model.outgoing && !delegate.fromMember && delegate.session !== null
        && ["bot", "chat"].indexOf(delegate.session.contactKind(delegate.session.activePeer)) >= 0
    readonly property string kSendScheme: "bz-send:"
    readonly property string kAliasScheme: "bz-alias:"
    readonly property string kCopyScheme: "bz-copy:"

    function activateLink(link) {
        if (link.startsWith(delegate.kSendScheme)) {
            if (delegate.session && delegate.offersSends) {
                delegate.session.sendOffered(
                    decodeURIComponent(link.substring(delegate.kSendScheme.length)))
            }
        } else if (link.startsWith(delegate.kAliasScheme)) {
            delegate.aliasRequested(decodeURIComponent(link.substring(delegate.kAliasScheme.length)))
        } else if (link.startsWith(delegate.kCopyScheme)) {
            if (delegate.session) {
                App.copyText(
                    decodeURIComponent(link.substring(delegate.kCopyScheme.length)))
                window.showToast(qsTr("Copied to clipboard"))
            }
        } else if (App.isAppLink(link)) {
            App.openLink(link)
        } else {
            delegate.linkRequested(link)
        }
    }

    readonly property bool isPicture: model.type === "image"
    readonly property bool isVoice: model.type === "audio"
    readonly property bool voicePlaying: delegate.isVoice && delegate.session
        && delegate.session.voicePlaying === model.e2eId
    readonly property bool trackPlaying: delegate.session !== null && delegate.session.trackPlaying.length > 0
        && delegate.session.trackPlaying === model.e2eId
    readonly property bool showsPlayingVoice: (delegate.voicePlaying || delegate.trackPlaying) && !delegate.pooled
    onShowsPlayingVoiceChanged: delegate.claimPlayer()
    Component.onCompleted: {
        delegate.claimPlayer()
        delegate.settleLayout()
    }
    function claimPlayer() {
        const view = delegate.ListView.view
        if (!view) {
            return
        }
        if (delegate.showsPlayingVoice) {
            view.playingBubble = delegate
        } else if (view.playingBubble === delegate) {
            view.playingBubble = null
        }
    }
    readonly property string pictureRoot: "image://picture/" + (delegate.session ? delegate.session.accountId : "") + "/"
    readonly property string pictureUrl: (delegate.isPicture && model.hasPicture)
        ? delegate.pictureRoot + model.e2eId + "?v=" + model.pictureVersion : ""
    readonly property bool pictureBroken: delegate.isPicture && !model.hasPicture
    readonly property var albumItems: model.album
    readonly property bool isAlbum: delegate.albumItems.length > 1
    readonly property var albumPictures: delegate.albumItems.filter((item) => item.type === "image")
    readonly property var albumFiles: delegate.albumItems.filter((item) => item.type === "file")
    readonly property var albumVideos: delegate.albumFiles.filter((item) => delegate.session !== null
        && delegate.session.playableKind(item.attName) === "video")
    readonly property var albumOthers: delegate.albumFiles.filter((item) => delegate.albumVideos.indexOf(item) < 0)
    readonly property int kAlbumGap: 6
    readonly property bool isSeed: model.type === "seed"
    readonly property var ownEntry: ({ msgId: model.msgId, e2eId: model.e2eId, type: model.type,
        seeder: model.seeder,
        outgoing: model.outgoing, device: model.device, attName: model.attName, attSize: model.attSize, attMime: model.attMime,
        carried: model.carried, savedPath: model.savedPath, localPath: model.localPath,
        uploadProgress: model.uploadProgress,
        downloading: model.downloading, downloadReceived: model.downloadReceived,
        downloadTotal: model.downloadTotal, downloadError: model.downloadError,
        transferStage: model.transferStage, seedState: model.seedState })
    function filePictureOf(entry) {
        return delegate.session ? delegate.session.filePictureUrl(entry.e2eId, entry.attName, entry.attSize,
            delegate.session.fileInStore(entry.e2eId, entry.outgoing, entry.device, entry.localPath),
            entry.localPath || "") : ""
    }
    readonly property string filePictureUrl: delegate.fileShown && !delegate.isSeed
        ? delegate.filePictureOf(delegate.ownEntry) : ""
    function saveStoredAs(entry) {
        mediaSaveDialog.currentFile = delegate.session.defaultSaveUrl(entry.attName)
        mediaSaveDialog.e2eId = entry.e2eId
        mediaSaveDialog.size = entry.attSize
        mediaSaveDialog.open()
    }
    function saveAttachment(entry) {
        if (Qt.platform.os === "android") {
            delegate.session.saveAttachmentToDownloads(delegate.session.activePeer, entry.e2eId, entry.attName,
                entry.msgId)
            return
        }
        if (entry.attMime === "inode/directory") {
            folderSaveDialog.peer = delegate.session.activePeer
            folderSaveDialog.e2eId = entry.e2eId
            folderSaveDialog.name = entry.attName
            folderSaveDialog.token = entry.msgId
            folderSaveDialog.currentFolder = delegate.session.downloadFolder
            folderSaveDialog.open()
            return
        }
        // In SaveFile mode only currentFile pre-fills the suggested name.
        saveDialog.peer = delegate.session.activePeer
        saveDialog.e2eId = entry.e2eId
        saveDialog.token = entry.msgId
        saveDialog.currentFile = delegate.session.defaultSaveUrl(entry.attName)
        saveDialog.open()
    }
    readonly property bool isMedia: model.type === "video"
    readonly property bool fileShown: delegate.isAttachment && !delegate.isAlbum && model.attMime !== "inode/directory"
    readonly property bool filePlayed: delegate.fileShown && !delegate.isSeed && delegate.session !== null
        && delegate.session.playableKind(model.attName).length > 0
    readonly property bool fileVideo: delegate.filePlayed && delegate.session.playableKind(model.attName) === "video"
    readonly property string posterUrl: (delegate.isMedia || delegate.fileVideo) && delegate.session
        ? delegate.session.posterUrl(model.e2eId) : ""
    readonly property bool fileStored: delegate.fileShown && !delegate.isSeed && delegate.session !== null
        && delegate.session.fileInStore(model.e2eId, model.outgoing, model.device, model.localPath)
    readonly property bool isAttachment: !delegate.isPicture && !delegate.isVoice && !delegate.isMedia
        && ((model.attName && model.attName.length > 0)
            || (model.outgoing && model.type === "file"))
    readonly property bool isUnsupported: model.type === "unsupported"
    readonly property bool isAddFailed: model.type === "contact.failed"
    readonly property bool isRoutingFailed: model.type === "routing.failed"
    readonly property bool isSystem: model.type === "system" || delegate.isAddFailed
        || delegate.isRoutingFailed
    readonly property bool isContactRequest: model.type === "contact.request"
    readonly property bool isContactRequestIncoming: isContactRequest && !model.outgoing

    readonly property var replyInfo: (model.replyTo && model.replyTo.length > 0 && delegate.session)
        ? delegate.session.replyPreview(model.replyTo) : null
    readonly property bool hasReplyQuote: delegate.replyInfo !== null && delegate.replyInfo.found
    readonly property bool reactsToStory: model.type === "story.reaction"
    readonly property bool answersStory: (model.type === "text" || delegate.reactsToStory)
        && (model.attRef || "").length > 0
    readonly property int kStoryThumb: 36

    readonly property bool reactable: !delegate.isSystem && !delegate.isContactRequest && !delegate.isSeed
        && model.e2eId && model.e2eId.length > 0
    readonly property int kStickerMaxEmoji: 3
    readonly property int kStickerOnePixels: 56
    readonly property int kStickerFewPixels: 40
    readonly property int emojiCount: delegate.isSystem || model.type !== "text"
        || delegate.isContactRequest || (model.replyTo || "").length > 0 || delegate.answersStory
        ? 0 : App.emojiCount(model.text || "")
    readonly property bool sticker: delegate.reactsToStory
        || (delegate.emojiCount > 0 && delegate.emojiCount <= delegate.kStickerMaxEmoji)
    readonly property var reactions: delegate.reactable ? model.reactions : []
    readonly property var freshReactions: delegate.reactable ? model.freshReactions : []

    Rectangle {
        anchors.fill: parent
        visible: delegate.chosen
        color: Theme.greenFill
        opacity: delegate.kChosenTint
    }

    ColumnLayout {
        id: sysBlock
        visible: delegate.isSystem
        anchors.centerIn: parent
        width: parent.width - 80
        spacing: 8

        Label {
            text: model.text
            color: (delegate.isAddFailed || delegate.isRoutingFailed)
                ? Theme.danger : Theme.textDim
            font.pixelSize: Theme.fontSmall
            font.italic: !delegate.isAddFailed && !delegate.isRoutingFailed
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        RowLayout {
            visible: delegate.isRoutingFailed
            spacing: 8
            Layout.alignment: Qt.AlignHCenter
            MenuButton {
                iconName: "refresh"
                text: qsTr("Try again")
                onClicked: if (delegate.session) {
                    delegate.session.retryRoutingTo(delegate.session.activePeer)
                }
            }
        }
        RowLayout {
            visible: delegate.isAddFailed
            spacing: 8
            Layout.alignment: Qt.AlignHCenter
            MenuButton {
                iconName: "refresh"
                text: qsTr("Try again")
                onClicked: if (delegate.session) { delegate.session.retryContactAdd() }
            }
            MenuButton {
                iconName: "trash"
                danger: true
                text: qsTr("Delete chat")
                enabled: delegate.session !== null && delegate.session.online
                onClicked: if (delegate.session) { delegate.session.deleteContact() }
            }
        }
    }

    function parseKeyboard(wire) {
        if (!wire || wire.length === 0) {
            return []
        }
        try { return JSON.parse(wire) } catch (e) { return [] }
    }
    readonly property var keyboardButtons: delegate.parseKeyboard(model.keyboard)
    function keyLines(naturals) {
        const lines = []
        for (let at = 0; at < naturals.length; ++at) {
            const last = lines.length > 0 ? lines[lines.length - 1] : null
            const joined = last ? last.width + delegate.kKeyGap + naturals[at] : 0
            if (last && joined <= delegate.contentRoom) {
                last.keys.push(at)
                last.width = joined
            } else {
                lines.push({keys: [at], width: Math.min(naturals[at], delegate.contentRoom)})
            }
        }
        return lines
    }
    function keyPlace(lines, naturals, index, rowWidth) {
        for (let line = 0; line < lines.length; ++line) {
            const keys = lines[line].keys
            const at = keys.indexOf(index)
            if (at < 0) {
                continue
            }
            const share = Math.max(0, rowWidth - lines[line].width) / keys.length
            const widthOf = key => Math.floor(Math.min(naturals[key], rowWidth) + share)
            let x = 0
            for (let before = 0; before < at; ++before) {
                x += widthOf(keys[before]) + delegate.kKeyGap
            }
            return {line: line, x: x, width: at === keys.length - 1 ? rowWidth - x : widthOf(index)}
        }
        return {line: 0, x: 0, width: 0}
    }

    readonly property string msgE2eId: model.e2eId

    readonly property bool canEdit: model.outgoing
        && (model.type === "text" || model.type === "image" || model.type === "file")
    readonly property string fullText: model.text || ""

    // Waiting for the bot after a keyboard tap: cleared by its edited reply or a failed delivery.
    property bool busy: false
    readonly property string contentKey: (model.text || "") + "" + (model.keyboard || "")
    onContentKeyChanged: delegate.busy = false
    Connections {
        target: delegate.session
        function onBotKeySettled(messageId, delivered) {
            if (!delivered && messageId === delegate.msgE2eId) {
                delegate.busy = false
            }
        }
    }
    property bool pooled: false
    readonly property bool textSelecting: !!(delegate.ListView.view && delegate.ListView.view.selectingText)
    ListView.onPooled: {
        if (delegate.ListView.view && delegate.ListView.view.selectingText === bodyText) {
            bodyText.deselect()
            delegate.ListView.view.selectingText = null
        }
        pooled = true
        springBack.stop()
        pull = 0
        busy = false
    }
    // The view places a row by the height it has now: the first pass sizes the bubble, the second wraps the text to it.
    function settleLayout() {
        content.ensurePolished()
        content.ensurePolished()
    }
    ListView.onReused: {
        pooled = false
        delegate.settleLayout()
    }

    property real pull: 0
    readonly property int kActionPull: 64
    readonly property int kMaxPull: 96
    readonly property real kPullResistance: 0.3
    readonly property bool actionable: !delegate.isSystem && !delegate.isContactRequest
        && !!model.e2eId && model.e2eId.length > 0
    function reply() {
        const preview = delegate.session.replyPreview(model.e2eId).text
        const who = model.outgoing ? qsTr("You")
            : (model.author ? model.author
                : (delegate.session ? delegate.session.activePeerName : ""))
        delegate.session.beginReply(model.e2eId, preview, who)
    }
    // A drag handler below a popup still sees a drag that starts on the popup, and takes it over.
    readonly property bool covered: !!delegate.Overlay.overlay && delegate.Overlay.overlay.visible
    // Android's back gesture begins as a press at a side of the window, before the system takes it.
    function systemsTouch(scene) {
        return App.inBackGestureEdge(scene.x, delegate.Window.width)
    }
    property bool swipeFromEdge: false
    DragHandler {
        id: swipeHandler
        target: null
        enabled: delegate.actionable && !delegate.textSelecting && !delegate.covered
            && !delegate.choosing
        acceptedDevices: PointerDevice.TouchScreen
        yAxis.enabled: false
        onActiveTranslationChanged: {
            const drawn = Math.max(0, -activeTranslation.x)
            const eased = drawn <= delegate.kActionPull ? drawn
                : delegate.kActionPull + (drawn - delegate.kActionPull) * delegate.kPullResistance
            delegate.pull = -Math.min(delegate.kMaxPull, eased)
        }
        onActiveChanged: {
            if (active) {
                delegate.swipeFromEdge = delegate.systemsTouch(swipeHandler.centroid.scenePressPosition)
                springBack.stop()
                return
            }
            if (delegate.swipeFromEdge) {
                springBack.start()
                return
            }
            if (delegate.pull <= -delegate.kActionPull) {
                delegate.reply()
            }
            springBack.start()
        }
    }
    NumberAnimation {
        id: springBack
        target: delegate
        property: "pull"
        to: 0
        duration: 180
        easing.type: Easing.OutCubic
    }
    Icon {
        readonly property bool armed: Math.abs(delegate.pull) >= delegate.kActionPull
        visible: delegate.pull !== 0
        name: "reply"
        size: 20
        color: armed ? Theme.green : Theme.textDim
        opacity: Math.min(1, Math.abs(delegate.pull) / delegate.kActionPull)
        scale: armed ? 1.15 : 0.6 + 0.4 * opacity
        Behavior on scale { NumberAnimation { duration: 90 } }
        x: Math.min(bubble.x + bubble.width + delegate.pull + 8, delegate.width - width - 12)
        anchors.verticalCenter: bubble.verticalCenter
    }

    function statusColor(s) {
        if (s === DeliveryStatus.Delivering) return Theme.textDim
        if (s === DeliveryStatus.AtRecipientServer) return Theme.warn
        if (s === DeliveryStatus.Delivered) return Theme.greenFill
        if (s === DeliveryStatus.Failed) return Theme.danger
        return "transparent"
    }
    readonly property bool toSelf: delegate.session !== null
        && delegate.session.isSavedChat(delegate.session.activePeer)
    readonly property bool inGroup: delegate.session !== null && delegate.session.activeIsGroup
        && !model.outgoing && !delegate.isSystem
    readonly property bool fromMember: delegate.inGroup && (model.author || "").length > 0
    readonly property bool fromHost: delegate.inGroup && model.fromHost === true
    readonly property bool onlyForMe: delegate.inGroup && !delegate.fromMember && !delegate.fromHost
    readonly property bool mentionsMe: delegate.inGroup && !model.outgoing && model.mentionsMe === true
    readonly property int letterSize: 30
    readonly property real kBubbleShare: 0.72
    readonly property int kBubbleInset: 20
    readonly property int kPinMarkSize: 14
    readonly property int kPinMarkInset: 10
    readonly property int kKindIcon: 13
    readonly property int kKindGap: 5
    readonly property int kRateGap: 6
    readonly property int kRoomPeers: 999
    readonly property int kRoomRate: 1000 * 1024
    readonly property bool shareHeaded: (model.type === "file" || delegate.isMedia) && !model.carried && !delegate.isAlbum
    readonly property real fileWidth: Math.ceil(delegate.kBubbleInset + delegate.kKindIcon + 2 * delegate.kKindGap
        + Math.max(encryptedWidth.advanceWidth, plainWidth.advanceWidth) + delegate.kRateGap + Theme.iconInline
        + headerRate.kSpacing + rateWidth.advanceWidth)
    TextMetrics {
        id: encryptedWidth
        font.pixelSize: Theme.fontSmall
        text: qsTr("Encrypted share")
    }
    TextMetrics {
        id: plainWidth
        font.pixelSize: Theme.fontSmall
        text: qsTr("Plain share")
    }
    TextMetrics {
        id: rateWidth
        font.pixelSize: Theme.fontSmall
        text: headerRate.rateText(delegate.kRoomPeers, delegate.kRoomRate)
    }
    readonly property real fileRoom: Math.min(delegate.contentRoom, delegate.fileWidth - delegate.kBubbleInset)
    readonly property real contentRoom: delegate.width * kBubbleShare - kBubbleInset
    readonly property int kKeyHeight: 34
    readonly property int kKeyGap: 4
    readonly property int kKeyPadding: 10
    readonly property int kErrorPixelSize: 11
    readonly property int kErrorLines: 2
    readonly property int kResendTarget: 28
    readonly property int kResendIcon: 16
    readonly property int letterGap: 8
    readonly property var linkPlates: delegate.session && model.text
        ? delegate.session.linkPlatesIn(model.text) : []
    function plateTitle(plate) {
        if (plate.kind === "invite") return plate.name || qsTr("Contact")
        if (plate.kind === "server") return qsTr("Server")
        if (plate.kind === "pair") return qsTr("Device pairing")
        if (plate.kind === "gateway") return qsTr("External gateway")
        return plate.name || qsTr("Sign-in request")
    }
    function plateAction(plate) {
        if (plate.kind === "invite") return qsTr("Write")
        if (plate.kind === "server") return qsTr("Connect")
        if (plate.kind === "pair") return qsTr("Pair")
        if (plate.kind === "gateway") return qsTr("Use")
        return qsTr("Sign")
    }
    readonly property var plateIcons: ({
        "invite": "person", "server": "server", "pair": "devices", "sign": "key",
        "gateway": "broadcast"
    })
    function statusText(s) {
        if (s === DeliveryStatus.Delivering) {
            return delegate.toSelf ? qsTr("Sending...")
                                   : qsTr("Sending to the recipient's server...")
        }
        if (s === DeliveryStatus.AtRecipientServer) return qsTr("Handed to the recipient's server")
        if (s === DeliveryStatus.Delivered) return qsTr("Delivered")
        if (s === DeliveryStatus.Failed) return qsTr("Failed to send")
        return qsTr("Queued")
    }

    Rectangle {
        visible: delegate.fromMember
        transform: Translate { x: delegate.pull }
        width: delegate.letterSize
        height: delegate.letterSize
        radius: width / 2
        anchors.left: parent.left
        anchors.leftMargin: 12
        anchors.bottom: bubble.bottom
        color: delegate.fromMember ? delegate.session.letterFill(model.author) : "transparent"
        Label {
            anchors.centerIn: parent
            text: delegate.fromMember ? delegate.session.letterOf(model.author) : ""
            color: delegate.fromMember ? delegate.session.letterInk(model.author) : Theme.text
            font.pixelSize: Theme.fontSmall + 1
            font.weight: Font.DemiBold
        }
    }

    TapHandler {
        enabled: !delegate.isSystem && !delegate.choosing
        // A touch carries no button, so a right-button handler would take every tap.
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        acceptedButtons: Qt.RightButton
        onTapped: function(point) { delegate.openMenu(point.scenePosition) }
    }
    TapHandler {
        id: holdHandler
        enabled: !delegate.isSystem && !delegate.textSelecting && !delegate.choosing
        acceptedButtons: Qt.LeftButton
        onLongPressed: {
            const pressed = holdHandler.point.scenePressPosition
            if (!delegate.systemsTouch(pressed) && !delegate.within(voiceTrack, pressed)) {
                App.holdFeedback()
                delegate.openMenu(pressed)
            }
        }
    }
    function openMenu(at) {
        delegate.menuPoint = App.mobile || at === undefined ? null : at
        contextMenu.active = true
        contextMenu.item.menu.popup()
        delegate.placeMenu()
    }
    // Placed again as it opens: the items' width is known only once the menu lays them out.
    function placeMenu() {
        const menu = contextMenu.item.menu
        const size = Qt.size(menu.width, menu.height)
        const area = Placement.sceneRect(delegate.ListView.view)
        const at = delegate.menuPoint !== null ? Placement.atPoint(delegate.menuPoint, size, area)
            : Placement.besideBubble(Placement.sceneRect(bubble), size, area, Theme.popupGap,
                model.outgoing)
        const local = bubble.mapFromItem(null, at.x, at.y)
        menu.x = local.x
        menu.y = local.y
    }
    function within(item, scene) {
        return item.visible && item.contains(item.mapFromItem(null, scene.x, scene.y))
    }
    function onTappablePart(scene) {
        const parts = [replyQuote, preview, filePreview, albumBlock, voiceTrack, resendLink, videoBlock, playerBlock]
        if (albumMedia.item !== null) {
            parts.push(albumMedia.item.pictures, albumMedia.item.videos)
        }
        for (let i = 0; i < reactionChips.count; ++i) {
            parts.push(reactionChips.itemAt(i))
        }
        return parts.some(part => delegate.within(part, scene))
    }
    TapHandler {
        enabled: App.mobile && !delegate.isSystem && !delegate.textSelecting && !delegate.choosing
        acceptedButtons: Qt.LeftButton
        onTapped: function(point) {
            const scene = point.scenePosition
            if (delegate.systemsTouch(point.scenePressPosition)) {
                return
            }
            if (bodyText.visible) {
                const at = bodyText.mapFromItem(null, scene.x, scene.y)
                const link = bodyText.linkAt(at.x, at.y)
                if (link.length > 0) {
                    delegate.activateLink(link)
                    return
                }
            }
            if (!delegate.within(bubble, scene)) {
                delegate.openMenu()
            } else if (delegate.reactable && !delegate.onTappablePart(scene)) {
                App.holdFeedback()
                delegate.reactRequested(model.e2eId, bubble, null)
            }
        }
    }

    Rectangle {
        visible: !delegate.isSystem
        y: bubble.y
        width: delegate.width
        height: bubble.height
        color: model.outgoing ? Theme.bubbleOutHeld : Theme.bubbleInHeld
        opacity: delegate.held ? delegate.heldBandOpacity : 0
        Behavior on opacity {
            enabled: !delegate.pooled
            NumberAnimation { duration: delegate.heldFadeMs }
        }
    }

    Rectangle {
        id: bubble
        visible: !delegate.isSystem
        transform: Translate { x: delegate.pull }
        // One x, not side anchors: a reused bubble changing sides held both anchors and stretched.
        x: model.outgoing ? parent.width - width - 12
            : (delegate.inGroup ? 12 + delegate.letterSize + delegate.letterGap : 12)
        width: Math.min(delegate.isAttachment && !delegate.isAlbum ? delegate.fileWidth
                : Math.max(content.implicitWidth + delegate.kBubbleInset, 80),
            delegate.width * delegate.kBubbleShare)
        height: content.implicitHeight + 14
        onWidthChanged: if (delegate.menuOpen) { delegate.placeMenu() }
        onHeightChanged: if (delegate.menuOpen) { delegate.placeMenu() }
        radius: 12
        color: delegate.sticker ? "transparent"
            : model.outgoing ? (delegate.held ? Theme.bubbleOutHeld : Theme.bubbleOut)
            : (delegate.held ? Theme.bubbleInHeld
                : (delegate.mentionsMe ? Theme.bubbleMention : Theme.bubbleIn))
        Behavior on color {
            enabled: !delegate.pooled
            ColorAnimation { duration: delegate.heldFadeMs }
        }
        border.width: delegate.highlighted ? 2
            : (delegate.isContactRequestIncoming || delegate.onlyForMe || delegate.mentionsMe ? 1 : 0)
        border.color: delegate.isContactRequestIncoming ? Theme.green
            : delegate.highlighted ? Theme.accent
            : delegate.onlyForMe ? Theme.text
            : delegate.mentionsMe ? Theme.mentionEdge : Theme.accent
        Behavior on border.width {
            enabled: !delegate.pooled
            NumberAnimation { duration: 220 }
        }
        Icon {
            objectName: "pinMark"
            visible: model.pinnedMessage === true
            name: "pin"
            color: Theme.accent
            size: delegate.kPinMarkSize
            z: 1
            x: model.outgoing ? delegate.kPinMarkInset : parent.width - width - delegate.kPinMarkInset
            y: -height / 2
        }

        ColumnLayout {
            id: content
            x: 10
            y: 7
            width: parent.width - 20
            spacing: 4

            Label {
                visible: delegate.fromMember
                text: model.author || ""
                color: Theme.authorName
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Label {
                visible: delegate.onlyForMe
                text: qsTr("Only you")
                color: Theme.textFaint
                font.pixelSize: Theme.fontSmall
                Layout.fillWidth: true
            }

            RowLayout {
                visible: model.forwarded === true
                Layout.fillWidth: true
                Layout.bottomMargin: 2
                spacing: 5
                Icon { name: "forwarded"; color: Theme.textDim; size: 13 }
                Label {
                    text: qsTr("Forwarded")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    Layout.fillWidth: true
                }
            }

            RowLayout {
                readonly property bool keyed: delegate.session !== null && delegate.session.fileKeyed(model.e2eId)
                visible: (model.type === "file" || delegate.isMedia) && !model.carried
                Layout.fillWidth: true
                Layout.bottomMargin: 2
                spacing: delegate.kKindGap
                Icon {
                    name: parent.keyed ? "lock" : "file"
                    color: parent.keyed ? Theme.green : Theme.textDim
                    size: delegate.kKindIcon
                }
                Label {
                    text: parent.keyed ? qsTr("Encrypted share") : qsTr("Plain share")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                SeedRate {
                    id: headerRate
                    visible: delegate.shareHeaded && (model.transferStage || "").length === 0
                        && headerRate.seeding
                    Layout.leftMargin: delegate.kRateGap
                    seedState: model.seedState || ""
                }
                Item { Layout.fillWidth: true }
            }

            RowLayout {
                visible: delegate.isSeed
                Layout.fillWidth: true
                Layout.bottomMargin: 2
                spacing: 5
                Icon { name: "cloud"; color: Theme.textDim; size: 13 }
                Label {
                    text: qsTr("Sent automatically")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                Icon {
                    visible: delegate.isSeed && model.seeder.encrypted === true
                    name: "lock"
                    color: Theme.green
                    size: 13
                }
                Item { Layout.fillWidth: true }
            }

            Rectangle {
                id: replyQuote
                visible: delegate.hasReplyQuote
                implicitWidth: replyCol.implicitWidth + 16
                Layout.fillWidth: true
                Layout.preferredHeight: delegate.hasReplyQuote ? replyCol.implicitHeight + 8 : 0
                radius: 6
                color: Theme.surface
                border.color: Theme.border
                border.width: 1
                Rectangle { width: 3; height: parent.height - 8; y: 4; x: 0; radius: 1; color: Theme.accent }
                ColumnLayout {
                    id: replyCol
                    x: 10
                    y: 4
                    width: parent.width - 16
                    spacing: 0
                    Label {
                        text: delegate.replyInfo ? delegate.replyInfo.sender : ""
                        color: Theme.accent
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        readonly property int kQuoteLines: 2
                        text: delegate.replyInfo ? App.markupPlain(delegate.replyInfo.text) : ""
                        color: Theme.textDim
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                        elide: Text.ElideRight
                        maximumLineCount: kQuoteLines
                        Layout.fillWidth: true
                    }
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler {
                    onTapped: delegate.quoteRequested(delegate.replyInfo.localId)
                }
            }

            Rectangle {
                visible: delegate.answersStory
                Layout.fillWidth: true
                implicitWidth: storyRow.implicitWidth + 16
                Layout.preferredHeight: delegate.answersStory ? storyRow.implicitHeight + 8 : 0
                radius: 6
                color: Theme.surface
                border.color: Theme.border
                border.width: 1
                Rectangle { width: 3; height: parent.height - 8; y: 4; x: 0; radius: 1; color: Theme.accent }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: delegate.storyRequested(model.attRef) }
                RowLayout {
                    id: storyRow
                    x: 10
                    y: 4
                    width: parent.width - 16
                    spacing: 8
                    Image {
                        readonly property string thumb: delegate.answersStory && delegate.session
                            ? delegate.session.storyThumbUrl(model.attRef) : ""
                        visible: thumb.length > 0
                        source: thumb
                        Layout.preferredWidth: delegate.kStoryThumb
                        Layout.preferredHeight: delegate.kStoryThumb
                        sourceSize: Qt.size(delegate.kStoryThumb, delegate.kStoryThumb)
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                    }
                    Label {
                        text: delegate.reactsToStory ? qsTr("Reaction to your story")
                            : model.outgoing ? qsTr("Reply to a story") : qsTr("Reply to your story")
                        color: Theme.accent
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
            }

            ColumnLayout {
                visible: delegate.isContactRequest
                Layout.fillWidth: true
                spacing: 6
                Label {
                    text: delegate.isContactRequestIncoming
                        ? qsTr("wants to add you as a contact")
                        : qsTr("Contact request sent")
                    color: Theme.green
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.Medium
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Label {
                    visible: model.text.length > 0
                    text: App.markupPlain(model.text)
                    color: Theme.text
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Button {
                    id: agreeButton
                    focusPolicy: Theme.pressFocus
                    visible: delegate.isContactRequestIncoming && delegate.session
                        && delegate.session.contactsRevision >= 0
                        && delegate.session.contactCanAccept(delegate.session.activePeer)
                    readonly property bool inFlight: delegate.session
                        && delegate.session.contactsRevision >= 0
                        && (delegate.session.acceptingContact === delegate.session.activePeer
                            || delegate.session.contactAgreeing(delegate.session.activePeer))
                    text: inFlight ? qsTr("Agreeing...") : qsTr("Agree")
                    enabled: !inFlight
                    hoverEnabled: true
                    leftPadding: 16
                    rightPadding: 16
                    onClicked: if (delegate.session) { delegate.session.acceptContact() }
                    background: Rectangle {
                        radius: 8
                        color: !agreeButton.enabled ? Theme.surfaceAlt
                            : (agreeButton.down ? Qt.darker(Theme.greenFill, 1.2)
                            : (agreeButton.hovered ? Qt.darker(Theme.greenFill, 1.1) : Theme.greenFill))
                    }
                    contentItem: IconLabel {
                        name: "check"
                        color: agreeButton.enabled ? Theme.greenInk : Theme.textDim
                        weight: Font.Medium
                    }
                }
            }



            RowLayout {
                visible: delegate.isVoice
                Layout.fillWidth: true
                spacing: 8

                IconButton {
                    readonly property bool sounding: delegate.voicePlaying && !delegate.session.voicePaused
                    iconName: sounding ? "pause" : "play"
                    tint: Theme.accent
                    Accessible.name: sounding ? qsTr("Pause") : qsTr("Play")
                    onClicked: delegate.voicePlaying ? delegate.session.toggleVoicePause()
                        : delegate.session.playVoice(model.e2eId)
                }
                VoiceTrack {
                    id: voiceTrack
                    Layout.fillWidth: true
                    session: delegate.session
                    e2eId: model.e2eId
                    durationMs: model.attDurationMs || 0
                    wave: model.attWave || ""
                }
            }

            Loader {
                id: videoBlock
                active: delegate.isMedia || delegate.fileVideo
                visible: active
                sourceComponent: VideoCard {
                    session: delegate.session
                    e2eId: model.e2eId
                    name: model.attName
                    size: model.attSize
                    stored: delegate.isMedia || delegate.fileStored
                    path: model.localPath || ""
                    peer: delegate.session ? delegate.session.activePeer : ""
                    outgoing: model.outgoing
                    fetching: model.downloading === true || (model.transferStage || "").length > 0
                    sending: model.outgoing && !model.downloading && (model.transferStage || "").length > 0
                    progress: model.uploadProgress
                    stage: model.outgoing ? (model.transferStage || "") : ""
                    poster: delegate.posterUrl
                    room: delegate.fileVideo ? delegate.fileRoom : delegate.contentRoom
                    onSaveRequested: delegate.saveAttachment(delegate.ownEntry)
                    onSaveAsRequested: delegate.saveStoredAs(delegate.ownEntry)
                    onRefused: window.showToast(qsTr("The video format does not suit streaming"))
                }
            }

            ColumnLayout {
                visible: delegate.isMedia
                spacing: 0
                Label {
                    text: model.attName
                    color: Theme.text
                    font.weight: Font.Medium
                    elide: Text.ElideMiddle
                    Layout.maximumWidth: delegate.contentRoom
                }
                Label {
                    text: App.humanBytes(model.attSize)
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
            }

            ColumnLayout {
                visible: delegate.isPicture && !delegate.isAlbum
                Layout.fillWidth: true
                spacing: 2

                Rectangle {
                    visible: model.hasPicture && preview.status !== Image.Ready
                        && preview.status !== Image.Error
                    Layout.preferredWidth: Math.min(preview.kMaxEdge, delegate.contentRoom)
                    Layout.preferredHeight: Math.round(Layout.preferredWidth * 0.6)
                    radius: Theme.radiusSmall
                    color: Theme.deep
                    border.color: Theme.border
                }

                PicturePreview {
                    id: preview
                    visible: model.hasPicture && status === Image.Ready
                    source: delegate.pictureUrl
                    room: delegate.contentRoom
                    onStatusChanged: {
                        if (status === Image.Error) {
                            delegate.session.refillPicture(model.e2eId)
                        }
                    }
                    onOpened: delegate.imageRequested(delegate.pictureUrl, model.e2eId, model.attName)
                }

                CopyableError {
                    visible: delegate.pictureBroken || preview.status === Image.Error
                    reason: qsTr("Broken picture")
                    session: delegate.session
                }

            }

            PicturePreview {
                id: filePreview
                visible: delegate.filePictureUrl.length > 0 && status === Image.Ready
                source: delegate.filePictureUrl
                room: delegate.fileRoom
                onOpened: delegate.imageRequested(delegate.filePictureUrl, model.e2eId, model.attName)
            }

            Loader {
                id: albumMedia
                active: delegate.isAlbum && (delegate.albumPictures.length > 0 || delegate.albumVideos.length > 0)
                visible: active
                Layout.fillWidth: true
                sourceComponent: ColumnLayout {
                    property alias pictures: pictureMosaic
                    property alias videos: videoMosaic
                    spacing: delegate.kAlbumGap
                    AlbumMosaic {
                        id: pictureMosaic
                        visible: delegate.albumPictures.length > 0
                        Layout.fillWidth: true
                        items: delegate.albumPictures
                        room: delegate.contentRoom
                        tile: Rectangle {
                            readonly property var entry: parent.entry
                            radius: Theme.radiusSmall
                            color: Theme.deep
                            clip: true
                            Image {
                                anchors.fill: parent
                                visible: parent.entry.hasPicture && status === Image.Ready
                                source: parent.entry.hasPicture
                                    ? delegate.pictureRoot + parent.entry.e2eId + "?v=" + parent.entry.pictureVersion : ""
                                asynchronous: true
                                fillMode: Image.PreserveAspectCrop
                                sourceSize.width: parent.width * 2
                                onStatusChanged: {
                                    if (status === Image.Error && delegate.session) {
                                        delegate.session.refillPicture(parent.entry.e2eId)
                                    }
                                }
                            }
                            TapHandler {
                                onTapped: delegate.imageRequested(delegate.pictureRoot + parent.entry.e2eId
                                    + "?v=" + parent.entry.pictureVersion, parent.entry.e2eId, parent.entry.attName)
                            }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                        }
                    }
                    AlbumMosaic {
                        id: videoMosaic
                        visible: delegate.albumVideos.length > 0
                        Layout.fillWidth: true
                        items: delegate.albumVideos
                        room: delegate.contentRoom
                        tile: VideoCard {
                            readonly property var entry: parent.entry
                            session: delegate.session
                            e2eId: entry.e2eId
                            name: entry.attName
                            size: entry.attSize
                            stored: delegate.session !== null
                                && delegate.session.fileInStore(entry.e2eId, entry.outgoing, entry.device, entry.localPath)
                            path: entry.localPath || ""
                            peer: delegate.session ? delegate.session.activePeer : ""
                            outgoing: entry.outgoing
                            fetching: entry.downloading === true || (entry.transferStage || "").length > 0
                            sending: entry.outgoing && !entry.downloading && (entry.transferStage || "").length > 0
                            progress: entry.uploadProgress
                            stage: entry.outgoing ? (entry.transferStage || "") : ""
                            poster: delegate.session ? delegate.session.posterUrl(entry.e2eId) : ""
                            room: parent.width
                            onSaveRequested: delegate.saveAttachment(entry)
                            onSaveAsRequested: delegate.saveStoredAs(entry)
                            onRefused: window.showToast(qsTr("The video format does not suit streaming"))
                        }
                    }
                }
            }

            Repeater {
                model: delegate.linkPlates
                Rectangle {
                    id: plate
                    property bool copied: false
                    readonly property int kCopiedMs: 1500
                    readonly property int kCheckGrowMs: 120
                    readonly property real kCheckGrowth: 1.25
                    readonly property int kPadding: 8
                    readonly property bool stacked: Math.ceil(plateName.implicitWidth) + plateRow.columnSpacing
                        + plateButtons.implicitWidth + 2 * plate.kPadding > delegate.contentRoom
                    Layout.fillWidth: true
                    implicitWidth: plateRow.implicitWidth + 2 * plate.kPadding
                    implicitHeight: plateRow.implicitHeight + 2 * plate.kPadding
                    radius: Theme.radiusSmall
                    color: Theme.surfaceAlt
                    border.color: Theme.border2
                    GridLayout {
                        id: plateRow
                        anchors.fill: parent
                        anchors.margins: plate.kPadding
                        columns: plate.stacked ? 1 : 2
                        columnSpacing: 8
                        rowSpacing: 8
                        ColumnLayout {
                            spacing: 0
                            Layout.fillWidth: true
                            Label {
                                id: plateName
                                text: delegate.plateTitle(modelData)
                                color: Theme.text
                                font.weight: Font.DemiBold
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                            Fingerprint {
                                visible: (modelData.fingerprint || "").length > 0
                                value: modelData.fingerprint || ""
                                color: Theme.textFaint
                                font.pixelSize: Theme.fontSmall
                                Layout.fillWidth: true
                            }
                            MiddleElided {
                                visible: full.length > 0
                                full: modelData.role || modelData.host || ""
                                color: Theme.textFaint
                                font.pixelSize: Theme.fontSmall
                                Layout.fillWidth: true
                            }
                        }
                        RowLayout {
                            id: plateButtons
                            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                            spacing: 8
                            IconButton {
                                id: plateCopy
                                iconName: plate.copied ? "check" : "copy"
                                tint: plate.copied ? Theme.green : Theme.textDim
                                Accessible.name: plate.copied ? qsTr("Copied") : qsTr("Copy link")
                                onClicked: {
                                    App.copyText(modelData.uri)
                                    plate.copied = true
                                    copiedFor.restart()
                                    checkPop.restart()
                                }
                                SequentialAnimation {
                                    id: checkPop
                                    NumberAnimation {
                                        target: plateCopy; property: "scale"
                                        to: plate.kCheckGrowth; duration: plate.kCheckGrowMs
                                        easing.type: Easing.OutQuad
                                    }
                                    NumberAnimation {
                                        target: plateCopy; property: "scale"
                                        to: 1; duration: plate.kCheckGrowMs
                                        easing.type: Easing.InQuad
                                    }
                                }
                            }
                            MenuButton {
                                iconName: delegate.plateIcons[modelData.kind]
                                text: delegate.plateAction(modelData)
                                onClicked: App.openLink(modelData.uri)
                            }
                        }
                    }
                    Timer {
                        id: copiedFor
                        interval: plate.kCopiedMs
                        onTriggered: plate.copied = false
                    }
                }
            }

            TextEdit {
                id: bodyText
                visible: !delegate.isContactRequest && model.text.length > 0
                    && (delegate.linkPlates.length === 0
                        || delegate.session.withoutLinkPlates(model.text).length > 0)
                text: App.markupHtml(delegate.linkPlates.length > 0
                        ? delegate.session.withoutLinkPlates(model.text) : model.text,
                    Theme.accent, Theme.surfaceAlt, Theme.bg,
                    delegate.isUnsupported ? Theme.danger : Theme.text,
                    delegate.session && delegate.session.activeIsGroup
                        ? delegate.session.activeMembers : [], Theme.mentionInk,
                    delegate.offersSends)
                color: delegate.isUnsupported ? Theme.danger : Theme.text
                enabled: !App.mobile
                readOnly: true
                selectByMouse: !delegate.crossingOut
                persistentSelection: delegate.menuOpen
                wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
                textFormat: TextEdit.RichText
                selectionColor: Theme.accent
                selectedTextColor: Theme.bg
                Layout.fillWidth: true
                onLinkActivated: function(link) { delegate.activateLink(link) }
                HoverHandler {
                    cursorShape: bodyText.hoveredLink.length > 0
                        ? Qt.PointingHandCursor : Qt.IBeamCursor
                }
                PointHandler {
                    acceptedButtons: Qt.LeftButton
                    acceptedDevices: PointerDevice.Mouse
                    onPointChanged: {
                        if (!active) {
                            return
                        }
                        const at = delegate.mapFromItem(null, point.scenePosition.x, point.scenePosition.y)
                        if (delegate.crossingOut || at.y < 0 || at.y > delegate.height) {
                            if (!delegate.crossingOut) {
                                delegate.crossingOut = true
                                bodyText.deselect()
                            }
                            delegate.selectionCrossed(point.scenePosition)
                        }
                    }
                    onActiveChanged: {
                        if (!active) {
                            delegate.crossingOut = false
                        }
                    }
                }
                Binding on font.pixelSize {
                    when: delegate.sticker
                    value: delegate.emojiCount === 1 || (delegate.reactsToStory && App.emojiCount(model.text || "") === 1)
                        ? delegate.kStickerOnePixels : delegate.kStickerFewPixels
                    restoreMode: Binding.RestoreBindingOrValue
                }
                Binding on renderType {
                    when: delegate.sticker
                    value: Text.NativeRendering
                    restoreMode: Binding.RestoreBindingOrValue
                }
            }

            Loader {
                id: playerBlock
                active: delegate.filePlayed && !delegate.fileVideo
                visible: active
                Layout.fillWidth: true
                sourceComponent: FilePlayer {
                    session: delegate.session
                    entry: delegate.ownEntry
                    stored: delegate.fileStored
                    onSaveRequested: delegate.saveAttachment(delegate.ownEntry)
                }
            }

            Loader {
                active: delegate.isAttachment && !delegate.isAlbum
                visible: active
                Layout.fillWidth: true
                sourceComponent: AttachmentRow {
                    session: delegate.session
                    entry: delegate.ownEntry
                    played: delegate.filePlayed
                    headed: delegate.shareHeaded
                    onSaveRequested: delegate.saveAttachment(delegate.ownEntry)
                    onSaveAsRequested: delegate.saveStoredAs(delegate.ownEntry)
                }
            }

            Loader {
                id: albumBlock
                active: delegate.isAlbum && delegate.albumOthers.length > 0
                visible: active
                Layout.fillWidth: true
                sourceComponent: ColumnLayout {
                    id: albumColumn
                    readonly property var files: delegate.albumOthers
                    spacing: delegate.kAlbumGap
                    Repeater {
                        model: albumColumn.files
                        ColumnLayout {
                            id: albumFile
                            required property var modelData
                            readonly property string pictureUrl: delegate.filePictureOf(albumFile.modelData)
                            Layout.fillWidth: true
                            spacing: 2
                            PicturePreview {
                                visible: albumFile.pictureUrl.length > 0 && status === Image.Ready
                                source: albumFile.pictureUrl
                                room: delegate.contentRoom
                                onOpened: delegate.imageRequested(albumFile.pictureUrl, albumFile.modelData.e2eId,
                                    albumFile.modelData.attName)
                            }
                            AttachmentRow {
                                Layout.fillWidth: true
                                session: delegate.session
                                entry: albumFile.modelData
                                onSaveRequested: delegate.saveAttachment(albumFile.modelData)
                            }
                        }
                    }
                }
            }

            Loader {
                active: !model.outgoing && delegate.keyboardButtons.length > 0
                visible: active
                Layout.fillWidth: true
                Layout.topMargin: 2
                // A Loader in a layout takes no height from what it loads.
                Layout.preferredHeight: active && item ? item.implicitHeight : 0
                sourceComponent: ColumnLayout {
                    id: keysColumn
                    spacing: delegate.kKeyGap
                    // A Repeater in a loaded component builds no rows from an array read through an outer id.
                    property var rows: delegate.keyboardButtons
                    Repeater {
                        model: keysColumn.rows
                        Item {
                            id: keyRow
                            Layout.fillWidth: true
                            readonly property var naturals: {
                                const out = []
                                for (let i = 0; i < keys.count; ++i) {
                                    const key = keys.itemAt(i)
                                    out.push(key ? key.natural : 0)
                                }
                                return out
                            }
                            readonly property var lines: delegate.keyLines(naturals)
                            readonly property var lineTops: {
                                const tops = []
                                let top = 0
                                for (const line of lines) {
                                    tops.push(top)
                                    let tallest = delegate.kKeyHeight
                                    for (const at of line.keys) {
                                        const key = keys.itemAt(at)
                                        if (key) {
                                            tallest = Math.max(tallest, key.height)
                                        }
                                    }
                                    top += tallest + delegate.kKeyGap
                                }
                                tops.push(top)
                                return tops
                            }
                            implicitWidth: lines.reduce((widest, line) => Math.max(widest, line.width), 0)
                            implicitHeight: lines.length > 0
                                ? lineTops[lines.length] - delegate.kKeyGap : 0
                            Repeater {
                                id: keys
                                model: modelData
                                Button {
                                    id: kbButton
                                    focusPolicy: Theme.pressFocus
                                    readonly property real natural:
                                        Math.ceil(keyLabel.implicitWidth) + leftPadding + rightPadding
                                    readonly property var place: delegate.keyPlace(
                                        keyRow.lines, keyRow.naturals, index, keyRow.width)
                                    x: place.x
                                    y: keyRow.lineTops[place.line] || 0
                                    width: place.width
                                    height: Math.max(delegate.kKeyHeight, implicitHeight)
                                    leftPadding: delegate.kKeyPadding
                                    rightPadding: delegate.kKeyPadding
                                    text: modelData.text
                                    hoverEnabled: true
                                    enabled: !delegate.busy
                                    opacity: delegate.busy ? 0.5 : 1.0
                                    onClicked: {
                                        delegate.busy = true
                                        if (modelData.data !== undefined)
                                            delegate.session.sendCallback(modelData.data,
                                                delegate.msgE2eId, modelData.text)
                                        else if (modelData.command !== undefined)
                                            delegate.session.sendCommand(modelData.command, "",
                                                modelData.text, delegate.msgE2eId)
                                    }
                                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                                    background: Rectangle {
                                        radius: 8
                                        color: kbButton.down ? Theme.accent
                                            : kbButton.hovered ? Theme.bg : Theme.surfaceAlt
                                        border.color: kbButton.hovered
                                            ? Theme.accent : Theme.border2
                                        Behavior on color { ColorAnimation { duration: 90 } }
                                    }
                                    contentItem: Label {
                                        id: keyLabel
                                        text: kbButton.text
                                        color: kbButton.down ? Theme.bg : Theme.accent
                                        font.weight: Font.Medium
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }
                        }
                    }
                }
            }

            RowLayout {
                readonly property bool spread: delegate.isVoice || delegate.isPicture
                    || delegate.reactions.length > 0
                Layout.alignment: spread ? Qt.AlignLeft : Qt.AlignRight
                Layout.fillWidth: spread
                spacing: 4
                Label {
                    visible: (delegate.isVoice || delegate.isPicture) && model.attSize > 0
                    text: App.humanBytes(model.attSize)
                    color: Theme.textFaint
                    font.pixelSize: 10
                }
                Item {
                    visible: parent.spread
                    Layout.fillWidth: true
                    implicitHeight: 1
                }
                Repeater {
                    id: reactionChips
                    model: delegate.reactions
                    Rectangle {
                        id: chip
                        required property var modelData
                        readonly property bool fresh:
                            delegate.freshReactions.indexOf(modelData.emoji) >= 0
                        height: 18
                        width: chipRow.implicitWidth + 8
                        radius: 4
                        color: modelData.mine ? Theme.reactionMine : Theme.reactionOther
                        border.color: modelData.mine ? Theme.reactionMineEdge : Theme.reactionOtherEdge
                        Rectangle {
                            id: pulse
                            anchors.fill: parent
                            radius: parent.radius
                            color: "transparent"
                            border.color: Theme.green
                            border.width: 1
                            visible: opacity > 0
                            opacity: 0
                            // target/property, not a value source: that would fight the binding above.
                            SequentialAnimation {
                                running: chip.fresh
                                loops: 2
                                NumberAnimation {
                                    target: pulse; property: "opacity"; to: 1; duration: 180
                                }
                                NumberAnimation {
                                    target: pulse; property: "opacity"; to: 0; duration: 420
                                }
                            }
                        }
                        Row {
                            id: chipRow
                            anchors.centerIn: parent
                            spacing: 3
                            Label {
                                text: modelData.emoji
                                color: modelData.mine ? Theme.reactionMineInk : Theme.text
                                font.pixelSize: 12
                                renderType: Text.NativeRendering
                            }
                            Label {
                                visible: modelData.count > 1
                                text: modelData.count
                                color: modelData.mine ? Theme.reactionMineInk : Theme.textDim
                                font.pixelSize: 10
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                        TapHandler {
                            onTapped: delegate.session.react(model.e2eId, modelData.emoji)
                        }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                    }
                }
                Label {
                    visible: model.edited === true
                    text: qsTr("edited")
                    color: Theme.textDim
                    font.pixelSize: 10
                    font.italic: true
                }
                Label {
                    text: model.time ? new Date(model.time).toLocaleTimeString(Qt.locale(), "hh:mm") : ""
                    color: Theme.textDim
                    font.pixelSize: 10
                }
                Rectangle {
                    visible: model.outgoing
                    Layout.alignment: Qt.AlignVCenter
                    implicitWidth: 9
                    implicitHeight: 9
                    radius: width / 2
                    color: delegate.statusColor(model.status)
                    border.width: model.status === DeliveryStatus.Queued ? 1 : 0
                    border.color: Theme.textDim
                    HoverHandler { id: statusHover }
                    ToolTip.visible: statusHover.hovered
                    ToolTip.text: delegate.statusText(model.status)
                }
            }

            CopyableError {
                visible: model.outgoing && model.status === DeliveryStatus.Delivering
                    && model.error && model.error.length > 0
                Layout.fillWidth: true
                Layout.topMargin: 2
                reason: model.error
                textColor: Theme.textDim
                session: delegate.session
                font.pixelSize: delegate.kErrorPixelSize
                maximumLineCount: delegate.kErrorLines
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignRight
            }

            RowLayout {
                visible: model.outgoing && model.status === DeliveryStatus.Failed
                Layout.fillWidth: true
                Layout.topMargin: 2
                spacing: 8
                CopyableError {
                    Layout.fillWidth: true
                    reason: (model.error && model.error.length > 0)
                        ? model.error : qsTr("Failed to send")
                    session: delegate.session
                    font.pixelSize: delegate.kErrorPixelSize
                    maximumLineCount: delegate.kErrorLines
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignRight
                }
                Item {
                    id: resendLink
                    visible: model.type === "text" || model.type === "file"
                        || model.type === "image" || model.type === "audio"
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Resend")
                    implicitWidth: delegate.kResendTarget
                    implicitHeight: delegate.kResendTarget
                    Icon {
                        anchors.centerIn: parent
                        name: "refresh"
                        size: delegate.kResendIcon
                        color: Theme.accent
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: delegate.session.resend(model.msgId)
                    }
                }
            }
        }

        FileDialog {
            id: mediaSaveDialog
            property string e2eId
            property real size: 0
            fileMode: FileDialog.SaveFile
            onAccepted: delegate.session.saveMediaAs(mediaSaveDialog.e2eId, mediaSaveDialog.size, selectedFile)
        }
        FileDialog {
            id: pictureSaveDialog
            property string e2eId
            fileMode: FileDialog.SaveFile
            onAccepted: delegate.session.savePictureAs(pictureSaveDialog.e2eId, selectedFile)
        }
        Loader {
            id: contextMenu
            active: false
            // Under Menu itself, its own delegate property would hide this bubble's id.
            sourceComponent: Item {
                id: menuHost
                property alias menu: menu
                function place() { delegate.placeMenu() }
                Connections {
                    target: delegate.ListView.view
                    function onHeightChanged() { if (menu.visible) { menuHost.place() } }
                }
                ContextMenu {
                    id: menu
                    parent: bubble
                    onOpened: menuHost.place()
                    onClosed: {
                        if (!App.mobile && !bodyText.activeFocus) {
                            bodyText.deselect()
                        }
                    }
                    onWidthChanged: if (visible) { menuHost.place() }
                    onHeightChanged: if (visible) { menuHost.place() }
                    ContextMenuItem {
                        text: qsTr("Copy")
                        iconName: "copy"
                        visible: !App.mobile && bodyText.selectedText.length > 0
                        height: visible ? implicitHeight : 0
                        onTriggered: bodyText.copy()
                    }
                    ContextMenuItem {
                        readonly property string onDisk: delegate.filePlayed && !delegate.fileStored
                            && model.localPath.length > 0 && delegate.session.fileExists(model.localPath)
                            ? model.localPath : ""
                        text: qsTr("Open")
                        iconName: "folder"
                        visible: onDisk.length > 0
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.session.showInFolder(onDisk)
                    }
                    ContextMenuItem {
                        text: qsTr("Information")
                        iconName: "info"
                        visible: delegate.session !== null && delegate.session.downloadIds.indexOf(model.e2eId) >= 0
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.downloadInfoRequested(model.e2eId)
                    }
                    ContextMenuItem {
                        text: qsTr("Stop seeding")
                        iconName: "blocked"
                        visible: model.seedState !== undefined && model.seedState.startsWith("seeding:")
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.session.pauseDownload(model.e2eId)
                    }
                    ContextMenuItem {
                        readonly property var fetchable: !delegate.isAlbum || delegate.albumFiles.length < 2 ? []
                            : delegate.albumFiles.filter((item) => delegate.session.fileKeyed(item.e2eId)
                                && (!item.outgoing || item.device !== delegate.session.deviceId)
                                && !item.downloading && !delegate.session.mediaState(item.e2eId, item.attSize).whole)
                        text: qsTr("Download all")
                        iconName: "save"
                        visible: fetchable.length > 0
                        height: visible ? implicitHeight : 0
                        onTriggered: {
                            for (const item of fetchable) {
                                delegate.session.fetchMedia(item.e2eId)
                            }
                        }
                    }
                    ContextMenuItem {
                        text: qsTr("React")
                        iconName: "smile"
                        visible: delegate.reactable
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.reactRequested(model.e2eId, bubble, delegate.menuPoint)
                    }
                    ContextMenuItem {
                        text: qsTr("Copy picture")
                        iconName: "copy"
                        visible: delegate.pictureUrl.length > 0 || filePreview.visible
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.session.copyPicture(model.e2eId)
                    }
                    ContextMenuItem {
                        readonly property bool whole: (delegate.isMedia || delegate.fileStored)
                            && delegate.session !== null
                            && delegate.session.mediaState(model.e2eId, model.attSize).whole === true
                        text: qsTr("Save as")
                        iconName: "save"
                        visible: whole
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.saveStoredAs(delegate.ownEntry)
                    }
                    ContextMenuItem {
                        text: qsTr("Save as")
                        iconName: "save"
                        visible: delegate.pictureUrl.length > 0
                        height: visible ? implicitHeight : 0
                        onTriggered: {
                            pictureSaveDialog.currentFile = delegate.session.defaultPictureSaveUrl(
                                model.e2eId, model.attName)
                            pictureSaveDialog.e2eId = model.e2eId
                            pictureSaveDialog.open()
                        }
                    }
                    ContextMenuItem {
                        text: qsTr("Forward")
                        iconName: "forward"
                        visible: delegate.actionable && !delegate.isUnsupported && !delegate.isSeed
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.forwardRequested(model.e2eId)
                    }
                    ContextMenuItem {
                        text: qsTr("Reply")
                        iconName: "reply"
                        visible: delegate.actionable && !delegate.isSeed
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.reply()
                    }
                    ContextMenuItem {
                        text: model.pinnedMessage ? qsTr("Unpin") : qsTr("Pin")
                        iconName: "pin"
                        visible: delegate.actionable && !delegate.isSeed && delegate.session !== null
                            && delegate.session.canPin && model.e2eId.length > 0
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.session.pinMessage(model.msgId, !model.pinnedMessage)
                    }
                    ContextMenuItem {
                        text: qsTr("Copy all")
                        iconName: "copy"
                        visible: !delegate.isContactRequest && delegate.fullText.length > 0
                        height: visible ? implicitHeight : 0
                        onTriggered: App.copyText(delegate.fullText)
                    }
                    ContextMenuItem {
                        text: qsTr("Select text")
                        iconName: "cursor"
                        visible: App.mobile && bodyText.visible
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.selectTextRequested(bodyText)
                    }
                    ContextMenuItem {
                        text: qsTr("Edit")
                        iconName: "edit"
                        visible: delegate.canEdit
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.session.beginEdit(model.msgId, model.e2eId, model.text)
                    }
                    ContextMenuItem {
                        text: qsTr("Request contact")
                        iconName: "person"
                        visible: delegate.fromMember && model.contactable === true
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.session.sendCommand("contact", model.author, text)
                    }
                    ContextMenuItem {
                        text: qsTr("Exclude")
                        iconName: "signout"
                        visible: delegate.fromMember && delegate.session.activeGroupAdmin
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.groupActionRequested("exclude", model.e2eId, model.author)
                    }
                    ContextMenuItem {
                        text: qsTr("Block")
                        iconName: "block"
                        visible: delegate.fromMember && delegate.session.activeGroupAdmin
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.groupActionRequested("block", model.e2eId, model.author)
                    }
                    ContextMenuItem {
                        text: qsTr("Delete for everyone")
                        iconName: "trash"
                        visible: (delegate.fromMember || delegate.fromHost) && delegate.session.activeGroupAdmin
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.groupActionRequested("delete", model.e2eId, model.author)
                    }
                    ContextMenuItem {
                        text: qsTr("Select")
                        iconName: "check"
                        visible: delegate.actionable
                        height: visible ? implicitHeight : 0
                        onTriggered: delegate.chosenToggled(model.msgId, model.outgoing)
                    }
                    ContextMenuItem {
                        text: qsTr("Delete")
                        iconName: "trash"
                        onTriggered: delegate.deleteRequested(model.msgId, model.e2eId, model.outgoing)
                    }
                    // The device that wrote it. Inert: a disabled entry is skipped by the keys and
                    // takes no press, and it draws no hover.
                    MenuItem {
                        id: deviceEntry
                        enabled: false
                        hoverEnabled: false
                        focusPolicy: Qt.NoFocus
                        visible: (model.device || "").length > 0
                        height: visible ? implicitHeight : 0
                        implicitWidth: deviceId.implicitWidth + 28 + deviceMark.width + kIconGap
                        implicitHeight: contentItem.implicitHeight + 14
                        readonly property int kIconGap: 8
                        background: null
                        contentItem: Item {
                            implicitHeight: deviceId.implicitHeight
                            Icon {
                                id: deviceMark
                                name: "devices"
                                size: Theme.iconInline
                                color: menu.inkDim
                                anchors.left: parent.left
                                anchors.leftMargin: 12
                                anchors.verticalCenter: deviceId.verticalCenter
                            }
                            Fingerprint {
                                id: deviceId
                                value: model.device || ""
                                whole: true
                                wrapMode: Text.NoWrap
                                maximumLineCount: 1
                                color: menu.inkDim
                                font.pixelSize: Theme.fontTiny
                                anchors.left: deviceMark.right
                                anchors.leftMargin: deviceEntry.kIconGap
                                anchors.right: parent.right
                                anchors.rightMargin: 12
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                }
            }
        }
    }

    // Snapshotted on open: a reused delegate would misroute the result.
    FileDialog {
        id: saveDialog
        property string peer: ""
        property string e2eId: ""
        property var token: 0
        title: qsTr("Save file")
        fileMode: FileDialog.SaveFile
        onAccepted: {
            if (delegate.session) {
                delegate.session.saveAttachmentToFile(
                    saveDialog.peer, saveDialog.e2eId, "" + saveDialog.selectedFile,
                    saveDialog.token)
            }
        }
    }

    FolderDialog {
        id: folderSaveDialog
        property string peer: ""
        property string e2eId: ""
        property string name: ""
        property var token: 0
        title: qsTr("Save into")
        onAccepted: {
            if (delegate.session) {
                delegate.session.saveFolderInto(folderSaveDialog.peer, folderSaveDialog.e2eId,
                    folderSaveDialog.name, "" + folderSaveDialog.selectedFolder, folderSaveDialog.token)
            }
        }
    }

    Rectangle {
        visible: delegate.choosing && delegate.actionable
        width: delegate.kChoiceSize
        height: delegate.kChoiceSize
        radius: width / 2
        x: model.outgoing ? bubble.x - width - delegate.kChoiceSize / 2
            : bubble.x + bubble.width + delegate.kChoiceSize / 2
        anchors.verticalCenter: bubble.verticalCenter
        color: delegate.chosen ? Theme.greenFill : "transparent"
        border.color: delegate.chosen ? Theme.greenFill : Theme.green
        border.width: 2
        Icon {
            anchors.centerIn: parent
            visible: delegate.chosen
            name: "check"
            color: Theme.greenInk
            size: delegate.kChoiceMark
        }
    }
    MouseArea {
        anchors.fill: parent
        enabled: delegate.choosing && delegate.actionable
        onClicked: delegate.chosenToggled(model.msgId, model.outgoing)
    }
}
