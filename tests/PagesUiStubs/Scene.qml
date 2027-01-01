// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ApplicationWindow {
    id: window
    width: 360
    height: 740
    visible: true
    color: Theme.bg
    property bool rightToLeft: false
    LayoutMirroring.enabled: rightToLeft
    LayoutMirroring.childrenInherit: true
    // The longest name an account may carry: 64 bytes, in a script of one byte a letter.
    readonly property string kLongName: "Bartholomew Montgomery-Featherstonehaugh of Greater Nottingham"
    property var voiceAt: -1
    property bool ownServerAsked: false

    function startOperation() {
        App.operations.append({kind: "service", title: "Deleting an account", status: "Working", detail: "step 1",
            progress: 0.4, state: 0, startedAt: Date.now(), cancelId: ""})
    }

    QtObject {
        id: session
        objectName: "session"
        property string accountId: "me"
        property string displayName: "Me"
        property string fingerprint: "fp-me"
        property bool connected: true
        property bool online: true
        property bool primaryDevice: true
        property bool aliasBusy: false
        property string aliasNote: ""
        property string ownInvite: "https://bazari.sh/#invite?x"
        property var aliasHoldings: [
            {alias: "sixteencharacter", word: "longestword", resolving: true, live: true, term: "until 2027-12-09"},
            {alias: "short", word: "", resolving: false, live: false, term: "until 2027-12-09"}]
        property var devicesToReview: [
            {deviceId: "abcd efgh ijkl mnop", primary: false, issuedAt: 1790000000},
            {deviceId: "bcde fghi jklm nopq", primary: true, issuedAt: 1780000000}]
        property var deviceStorage: ({busy: false, fileBytes: 10, freeBytes: 5,
            chats: [{peer: "p", name: "Bob", messages: 4, bytes: 5}]})
        property int activeOperations: 0
        property bool connecting: false
        property int connectPercent: 0
        property string connectError: ""
        property string serverFingerprint: ""
        property var configuredFacades: []
        property var configuredReseeds: []
        property string loginFetchLink: ""
        property string loginFetchedChallenge: ""
        property string loginFetchStatus: ""
        property bool loginFetching: false
        property string loginSendChallenge: ""
        property string loginSendStatus: ""
        property bool loginSending: false
        property var loginSendStartedAt: 0
        property bool loginAccepted: false
        property ListModel operations: ListModel { }
        property string activePeer: "peer"
        property bool activeIsGroup: false
        property bool activeMemberListHeld: false
        property int activeChatTimer: 0
        function chatTimerChoices() { return [0, 60] }
        property int contactsRevision: 0
        property int contactDevicesRevision: 0
        property string callState: "active"
        property string callStage: ""
        property string callPeer: "peer"
        property string callPeerName: window.kLongName
        property bool callMuted: true
        property real callConnectedAtMs: Date.now()
        property real callInputLevel: 0
        property real callOutputLevel: 0
        property string voicePlaying: ""
        property real voicePositionMs: 0
        property real voiceSpeed: 1
        property string playingMedia: ""
        signal callEndFailed()
        signal connectStateChanged()
        function refreshAliasWallet() {}
        function setAliasBinding(alias, on) {}
        function measureDeviceStorage() {}
        function isSavedChat(peer) { return false }
        function contactKind(peer) { return "user" }
        function isBlocked(peer) { return false }
        function contactDevices(peer) { return [] }
        function refreshContactDevices(peer) {}
        function contactInvite(peer) { return "https://bazari.sh/#contact?x" }
        function contactName(peer) { return window.kLongName }
        function peerName(peer) { return window.kLongName }
        function contactStatus(peer) { return "" }
        function shortFingerprint(peer) { return peer }
        function contactNotifications(peer) { return true }
        function contactCalls(peer) { return true }
        function contactStories(peer) { return true }
        function canWriteTo(peer) { return true }
        function chatTimerLabel(seconds) { return String(seconds) }
        function contactFor(uri) { return "" }
        function inviteProblem(text) { return "" }
        function aliasProblem(text) { return "" }
        function typedAlias(text) { return "" }
        function playVoice(id, at) { window.voiceAt = at }
        function fileStream(id, size, path) {
            return id === "come" ? {path: "file", have: size, whole: true} : {path: "part", have: size / 2, whole: false}
        }
        property var track: null
        property string trackPlaying: ""
        property string started: ""
        signal trackRefused(string e2eId)
        function trackArrived(id, size, name, stored, path) {}
        function playTrack(id, size, name, stored, path, peer) { started = id; return true }
        function resumeDownload(id) {}
        function attachFile(player, id, size, name, path) {
            player.source = Qt.resolvedUrl("broken.mp4")
            return true
        }
        function releaseMedia(player) {}
        function fileExists(path) { return false }
    }

    FilePlayer {
        objectName: "filePlayer"
        visible: false
        session: session
        entry: ({e2eId: "come", attSize: 4000, attName: "a.mp3", outgoing: false, downloading: false})
    }

    QtObject {
        id: aliasServer
        property string crumbs: "Bot server - Registry"
        property string silence: ""
        property double answeredAt: 0
        readonly property var aliases: ({aliases: [{alias: "sixteencharacter", word: "longestword", priceUsd: 5,
            notAfter: 1828000000, resolving: true, live: true}], checking: false, busy: "",
            wallet: {balanceUsd: 20, ready: true, deposits: [], gifts: [], maxDeposits: 10}})
        function listen(path, done, failed) { done(aliases) }
        function call(method, path, body, done, failed) { done(aliases) }
    }
    BotAliasesPane {
        id: aliasPane
        objectName: "aliasPane"
        visible: false
        anchors.fill: parent
        session: session
        client: aliasServer
    }

    FirstRunPage { objectName: "firstRun"; anchors.fill: parent; visible: false }
    ConnectServerPage {
        objectName: "connectPage"
        anchors.fill: parent
        visible: false
        session: session
        onOwnServerAsked: window.ownServerAsked = true
    }
    OperationsOverlay { objectName: "operations"; visible: false }
    Column {
        objectName: "bars"
        visible: false
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: Theme.spacing
        spacing: 24
        FillBar { objectName: "fill"; width: parent.width; share: 0.1 }
        VoiceTrack {
            objectName: "voice"
            width: parent.width
            stretched: true
            session: session
            e2eId: "note"
            durationMs: 10000
            wave: "0123456789abcdef0123456789abcdef"
        }
        Row {
            spacing: 24
            Icon { name: "back"; size: 32 }
            Icon { name: "forward"; size: 32 }
            Icon { name: "reply"; size: 32 }
            Icon { name: "arrowRight"; size: 32 }
        }
    }
    ContactInfo { objectName: "contact"; session: session }
    CallScreen { objectName: "call"; session: session }
    InviteSheet { objectName: "invite"; session: session }
    RestoredDevicesDialog { objectName: "devices" }
    StoragePage { objectName: "storage" }
    VideoWindow { objectName: "video"; session: session; e2eId: "clip"; size: 4194304; name: "clip.mp4"; stored: false }
    BackupPasswordDialog {
        objectName: "password"
        property string given: ""
        onChosen: function(password) { given = password }
    }
    UpdateWindow { id: updateWindow; objectName: "update" }
    Column {
        width: parent.width
        UpdateStrip { objectName: "updateStrip"; width: parent.width; onTapped: updateWindow.open() }
        EpochReserveStrip { objectName: "reserveStrip"; width: parent.width; session: ({epochReserveLow: App.updateVersion.length > 0}) }
    }
    NewChatSheet { objectName: "newChat"; session: session }
    AppSettingsPage {
        objectName: "settings"
    }
    IncomingCallWindow { objectName: "ringing" }
    RouterStatusPage { objectName: "router" }
    Component.onCompleted: App.session = session
}
