// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Item {
    id: root
    objectName: "mainView"
    property var session: App.session
    readonly property bool pageReady: pageLoader.item !== null
    // The open chat, set from inside the page component, whose ids this scope cannot see.
    property ConversationView conversation: null
    property string heldServerLink: ""

    function goBack() {
        if (root.conversation && root.conversation.choosing) {
            root.conversation.clearChosen()
            return true
        }
        if (root.width < Theme.narrowWidth && root.session && root.session.activePeer.length > 0) {
            root.session.closeConversation()
            return true
        }
        return false
    }

    Connections {
        target: root.session
        ignoreUnknownSignals: true
        function onActionOk(info) { window.showToast(info) }
    }

    Connections {
        target: App
        function onUpdateDownloadChanged() {
            if (App.updateDownload.phase === "refused") {
                window.showToast(qsTr("The file is not signed by the release key and was deleted"))
            }
        }
    }

    Column {
        id: strips
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        UpdateStrip {
            width: strips.width
            onTapped: updateWindow.open()
        }
        ConnectionStrip {
            id: connectionStrip
            width: strips.width
            session: root.session
            onTapped: connectionStrip.revoked || connectionStrip.held ? settings.open()
                : connectionStrip.isOffline ? accountSwitcher.open() : routerStatus.open()
        }
        EpochReserveStrip {
            width: strips.width
            session: root.session
            onTapped: settings.open()
        }
        StorageStrip {
            width: strips.width
            session: root.session
            onTapped: settings.open()
        }
        CallBar {
            id: callBar
            width: strips.width
            session: root.session
            minimized: root.callMinimized
            onExpandRequested: {
                if (App.callSession === root.session) {
                    root.callMinimized = false
                    callScreen.open()
                } else {
                    App.switchTo(App.callSession.accountId)
                }
            }
        }
        VoiceBar {
            width: strips.width
            session: root.session
            noteInSight: !!root.conversation && root.conversation.voiceInSight
        }
    }
    UpdateWindow { id: updateWindow }
    Loader {
        id: pageLoader
        anchors.top: strips.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        sourceComponent: !root.session || root.session.fingerprint.length === 0 ? null
            : root.session.connected ? chatComponent : connectComponent
        onLoaded: if (root.heldServerLink.length > 0) {
            const link = root.heldServerLink
            root.heldServerLink = ""
            appLinks.onServerLinkOpened(link)
        }
    }

    Connections {
        id: appLinks
        target: App
        function onInviteLinkOpened(link) { newChat.openInvite(link) }
        function onOwnServerLinkOpened(link) { ownServers.openAdd(link, null) }
        function onSignLinkOpened(link) {
            if (root.session && !root.session.primaryDevice) {
                window.showToast(qsTr("Only the primary device signs in by key"))
                return
            }
            signWithKeySheet.openWith(link)
        }
        function onServerLinkOpened(link) {
            if (!pageLoader.item) {
                root.heldServerLink = link
                return
            }
            if (root.session && root.session.connected) {
                root.takeServerLink(link)
                return
            }
            pageLoader.item.takeLink(link)
        }
    }

    function sameList(a, b) {
        return a.length === b.length && a.every(function(item, i) { return item === b[i] })
    }

    function takeServerLink(link) {
        const info = root.session.parseServerLink(link)
        if (!info || !info.serverFp || info.serverFp.length === 0) {
            window.showToast(qsTr("This server link cannot be read"))
            return
        }
        const facades = info.facades || []
        const reseeds = info.reseeds || []
        if (info.serverFp === root.session.serverFingerprint) {
            if (root.sameList(facades, root.session.configuredFacades)) {
                window.showToast(qsTr("The account already uses this server"))
                return
            }
            serverMoveDialog.sameServer = true
            serverMoveDialog.addresses = facades
            serverMoveDialog.reseeds = root.session.configuredReseeds
            serverMoveDialog.ask(info.serverFp)
            return
        }
        if (!root.session.primaryDevice) {
            window.showToast(qsTr("Only the primary device changes the account's server"))
            return
        }
        serverMoveDialog.sameServer = false
        serverMoveDialog.addresses = facades
        serverMoveDialog.reseeds = reseeds
        serverMoveDialog.ask(info.serverFp)
    }

    ServerMoveDialog {
        id: serverMoveDialog
        property var reseeds: []
        parent: Overlay.overlay
        onConfirmed: root.session.connectServer(addresses, fingerprint, reseeds)
    }

    Component {
        id: connectComponent
        ConnectServerPage {
            session: root.session
            onOwnServersRequested: function(from) { ownServers.openList(from) }
            onOwnServerAsked: ownServers.openAdd("", null)
        }
    }

    Component {
        id: chatComponent
        Item {
            RowLayout {
                anchors.fill: parent
                spacing: 0
                id: panes
                readonly property bool narrow: width < Theme.narrowWidth
                readonly property bool chatOpen: root.session
                    && root.session.activePeer.length > 0
                ChatList {
                    id: chatList
                    session: root.session
                    visible: !panes.narrow || !panes.chatOpen
                    Layout.preferredWidth: panes.narrow
                        ? panes.width
                        : Math.min(320, Math.round(panes.width * 0.38))
                    Layout.fillHeight: true
                    onNewChatRequested: newChat.open()
                    onGlobalSearchRequested: function(query) { newChat.openSearch(query) }
                    onSettingsRequested: settings.open()
                    onAppSettingsRequested: appSettings.open()
                    onDownloadsRequested: downloads.open()
                    onAccountsRequested: accountSwitcher.open()
                }
                Rectangle {
                    visible: !panes.narrow
                    Layout.fillHeight: true
                    width: 1
                    color: Theme.border
                }
                Item {
                    id: chatPane
                    readonly property bool narrow: panes.narrow
                    visible: !panes.narrow || panes.chatOpen
                    clip: true
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Loader {
                        anchors.fill: parent
                        active: root.session && root.session.activePeer.length > 0
                        onItemChanged: root.conversation = item
                        sourceComponent: ConversationView {
                            session: root.session
                            narrow: chatPane.narrow
                            onContactInfoRequested: contactInfo.open()
                            onMembersRequested: memberList.open()
                            onCallRequested: callMicrophone.whenGranted(() => root.session.startCall(""))
                            onAddByNameRequested: function(alias) { newChat.openAlias(alias) }
                            onDownloadInfoRequested: function(id) { downloads.openDetail(id) }
                            onStoryRequested: function(storyId) { chatList.showStory(storyId) }
                        }
                    }
                    Label {
                        anchors.centerIn: parent
                        width: Math.max(0, parent.width - 32)
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        elide: Text.ElideRight
                        maximumLineCount: 2
                        visible: !root.session || root.session.activePeer.length === 0
                        text: qsTr("Select a chat or start a new one")
                        color: Theme.textDim
                    }
                }
            }
        }
    }

    NewChatSheet {
        id: newChat
        session: root.session
    }
    OwnServers { id: ownServers; session: root.session }
    InviteSheet { id: inviteSheet; session: root.session; aliasesPage: aliasesPage }
    AliasesPage { id: aliasesPage; session: root.session }
    SignWithKeySheet { id: signWithKeySheet; session: root.session }
    Connections {
        target: root.session
        ignoreUnknownSignals: true
        function onLoginSendChanged() {
            if (!App.attached || root.session.loginSending) {
                return
            }
            if (root.session.loginAccepted) {
                window.showToast(qsTr("The site accepted the signature"))
            } else if (!signWithKeySheet.opened) {
                window.showToast(qsTr("Error: %1").arg(root.session.loginSendStatus))
            }
        }
    }
    ContactInfo {
        id: contactInfo
        session: root.session
        onShareRequested: contactShare.openFrom(contactInfo)
        onMembersRequested: memberList.openFrom(contactInfo)
    }
    MemberListSheet {
        id: memberList
        session: root.session
        onMentionRequested: function(name) {
            if (root.conversation) {
                root.conversation.insertMention(name)
            }
        }
    }
    ContactShareSheet {
        id: contactShare
        session: root.session
    }
    property bool callMinimized: false
    MicrophoneGate {
        id: callMicrophone
        onRefused: window.showToast(qsTr("No access to the microphone"))
    }
    CallScreen {
        id: callScreen
        session: root.session
        onMinimizeRequested: { root.callMinimized = true; callScreen.close() }
    }
    function followCall() {
        if (!root.session) {
            return
        }
        if (root.session.callState === "idle") {
            callScreen.close()
            root.callMinimized = false
        } else if (!root.callMinimized && !callScreen.opened) {
            callScreen.open()
        }
    }
    // A window started by the call learns of it before this view exists.
    Component.onCompleted: followCall()
    onSessionChanged: followCall()
    Connections {
        target: root.session
        function onCallChanged() { root.followCall() }
    }

    Component { id: createWizardComponent; CreateAccountWizard {} }
    AccountSwitcher {
        id: accountSwitcher
        onCreateRequested: root.StackView.view.push(createWizardComponent)
    }
    RouterStatusPage { id: routerStatus }
    StoragePage { id: storagePage }
    AccountIdentifiersPage { id: identifiersPage }
    function openNeighbourChat(step) {
        const peer = root.session.neighbourChat(step)
        if (peer.length > 0) {
            root.session.openConversation(peer)
        }
    }
    Shortcut {
        sequences: ["Ctrl+Tab", "Alt+Down"]
        enabled: !App.mobile && root.session !== null
        onActivated: root.openNeighbourChat(1)
    }
    Shortcut {
        sequences: ["Ctrl+Shift+Tab", "Ctrl+Backtab", "Alt+Up"]
        enabled: !App.mobile && root.session !== null
        onActivated: root.openNeighbourChat(-1)
    }
    Shortcut {
        sequences: [StandardKey.Preferences, "Ctrl+,"]
        enabled: !App.mobile
        onActivated: appSettings.open()
    }
    Shortcut {
        sequence: "Ctrl+Shift+M"
        enabled: !App.mobile
        onActivated: App.notificationsEnabled = !App.notificationsEnabled
    }
    Repeater {
        model: root.kAccountKeys
        Item {
            required property int modelData
            Shortcut {
                sequence: "Ctrl+" + modelData
                enabled: !App.mobile
                onActivated: App.switchToNumber(modelData)
            }
        }
    }
    readonly property var kAccountKeys: [1, 2, 3, 4, 5, 6, 7, 8, 9]
    function offerGateway(link) { appSettings.offerGateway(link) }
    AppSettingsPage {
        id: appSettings
        leadsToOwnServers: true
        onShowRouterStatus: routerStatus.openFrom(appSettings)
        onShowOwnServers: ownServers.openList(appSettings)
    }
    DownloadsSheet {
        id: downloads
        session: root.session
    }

    ConnectionLogPage {
        id: connectionLog
        session: root.session
    }
    SettingsPage {
        id: settings
        session: root.session
        onShowInvite: inviteSheet.openFrom(settings)
        onShowSignWithKey: signWithKeySheet.open()
        onShowStorage: storagePage.openFrom(settings)
        onShowOwnServers: ownServers.openList(settings)
        onShowConnectionLog: connectionLog.openFrom(settings)
        onShowIdentifiers: identifiersPage.openFrom(settings)
    }

    Connections {
        target: App
        function onNeedPassphrase(id, name) {
            unlockDialog.title = qsTr("Unlock %1").arg(name)
            unlockDialog.ask(id)
        }
        function onUnlockFailed(error) {
            unlockDialog.refused(error)
        }
        function onAccountUnlocked(id) {
            unlockDialog.unlocked()
        }
    }
    UnlockDialog {
        id: unlockDialog
    }
}
