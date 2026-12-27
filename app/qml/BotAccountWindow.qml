// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property string host: ""
    property string serverName: ""
    property string accountId: ""
    property string accountName: ""
    property var account: null
    property string section: ""
    property string errorText: ""
    readonly property string base: "/ui/accounts/" + root.accountId
    readonly property bool isGroup: root.account !== null && root.account.kind === "group"
    readonly property bool isSeeder: root.account !== null && root.account.kind === "seeder"
    readonly property int kPollMs: 3000
    readonly property int kQuarterTurn: 90
    readonly property var sections: {
        const all = {
            chats: qsTr("Chats"), contacts: qsTr("Contacts"), aliases: qsTr("Aliases"), sign: qsTr("Sign"),
            api: qsTr("API"), account: qsTr("Account"), group: qsTr("Group"), members: qsTr("Members"),
            requests: qsTr("Requests"), posts: qsTr("Posts"), seeder: qsTr("Seeder"), publicity: qsTr("Publicity")
        }
        const keys = root.isGroup ? ["group", "members", "requests", "posts", "aliases", "publicity", "sign", "api", "account"]
            : root.isSeeder ? ["seeder", "chats", "contacts", "aliases", "sign", "api", "account"]
            : ["chats", "contacts", "aliases", "publicity", "sign", "api", "account"]
        return keys.map(function(key) { return {key: key, title: all[key]} })
    }
    readonly property string sectionTitle: {
        const found = root.sections.find(function(entry) { return entry.key === root.section })
        return found ? found.title : ""
    }
    signal changed()

    function failed(problem) {
        root.errorText = problem
    }
    function refresh() {
        client.load([root.base], root.show)
    }
    function show(got) {
        root.account = got[0]
        root.accountName = got[0].name
    }
    function act(body) {
        root.errorText = ""
        client.call("POST", root.base, body, function() {
            root.refresh()
            root.changed()
        }, root.failed)
    }
    function kindText(kind) {
        return kind === "group" ? qsTr("Group") : kind === "seeder" ? qsTr("Seeder") : qsTr("Bot")
    }
    function leaveSection() {
        if (pane.item && pane.item.leaveItem && pane.item.leaveItem()) {
            return
        }
        root.section = ""
        root.refresh()
    }
    function removed() {
        root.changed()
        root.goBack()
    }

    onAboutToShow: {
        root.account = null
        root.section = ""
        root.errorText = ""
        client.forget()
        paneClient.forget()
        client.open([root.base], root.show)
    }
    onClosed: root.section = ""
    onSectionChanged: {
        root.errorText = ""
        paneClient.disown()
    }
    backStaysInside: root.section.length > 0

    Shortcut {
        sequences: [StandardKey.Cancel, "Back"]
        enabled: root.opened && root.section.length > 0
        onActivated: root.leaveSection()
    }

    Timer {
        interval: root.kPollMs
        repeat: true
        running: root.opened && root.account !== null && root.account.status === "starting"
        onTriggered: if (!client.busy) { root.refresh() }
    }

    ServerClient {
        id: client
        session: root.session
        host: root.host
    }

    ServerClient {
        id: paneClient
        objectName: "paneClient"
        place: [root.serverName, root.accountName]
        session: root.session
        host: root.host
    }

    ServerNotice {
        id: notice
        window: root
        session: root.session
        client: root.section.length === 0 ? client : paneClient
        owner: root.section.length === 0 ? root : pane.item && pane.item.speaker ? pane.item.speaker : pane.item
    }

    Binding {
        target: pane.item
        property: "coveredBelow"
        value: notice.covered
        when: pane.item !== null && pane.item.coveredBelow !== undefined
    }

    ShareLinkSheet {
        id: inviteSheet
        title: qsTr("Invite")
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.section.length > 0 ? root.sectionTitle
                : root.accountName.length > 0 ? root.accountName : root.account ? qsTr("unnamed account") : ""
            busy: client.busy || paneClient.busy
            crumbs: root.section.length > 0 ? paneClient.crumbs : root.serverName
            showBack: root.section.length > 0 || root.returnTo !== null
            onBackClicked: root.section.length > 0 ? root.leaveSection() : root.goBack()
            onCloseClicked: root.close()
        }

        ScrollColumn {
            visible: root.section.length === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8
            ready: root.account !== null
            coveredBelow: notice.covered

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                BotHint {
                    text: root.account ? root.kindText(root.account.kind) : ""
                }

                ColumnLayout {
                    visible: root.account !== null && !root.account.running
                    Layout.fillWidth: true
                    spacing: 8
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        color: Theme.text
                        text: !root.account ? "" : !root.account.enabled ? qsTr("The account is switched off")
                            : root.account.status === "starting" ? qsTr("The account is starting")
                            : qsTr("The account is not running: %1").arg(root.account.status)
                    }
                    RowLayout {
                        visible: root.account !== null && root.account.status !== "starting"
                        Layout.fillWidth: true
                        Item { Layout.fillWidth: true }
                        MenuButton {
                            primary: true
                            text: root.account && !root.account.enabled ? qsTr("Switch on") : qsTr("Start")
                            working: client.acting
                            onClicked: root.act({action: root.account.enabled ? "open" : "enable"})
                        }
                    }
                }

                ColumnLayout {
                    visible: root.account !== null && root.account.running
                    Layout.fillWidth: true
                    spacing: 8
                    BotFact {
                        label: qsTr("Fingerprint")
                        value: root.account ? root.account.fingerprint : ""
                        copyable: true
                    }
                    BotFact {
                        label: qsTr("Address")
                        value: root.account ? (root.account.destination.length > 0 ? root.account.destination
                            : qsTr("building...")) : ""
                        copyable: root.account !== null && root.account.destination.length > 0
                    }
                    BotSectionTitle { text: qsTr("Invite") }
                    BotHint {
                        text: root.isGroup ? qsTr("Members join with this invite")
                            : qsTr("Anyone with the invite can write to this account")
                    }
                    BotFact {
                        value: root.account ? root.account.invite : ""
                        copyable: true
                        elided: true
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Item { Layout.fillWidth: true }
                        MenuButton {
                            iconName: "qr"
                            text: qsTr("QR code")
                            enabled: root.account !== null && root.account.invite.length > 0
                            onClicked: {
                                inviteSheet.link = root.account.invite
                                inviteSheet.open()
                            }
                        }
                    }
                }

                Hairline { Layout.topMargin: 4 }

                Repeater {
                    model: root.account !== null && root.account.running ? root.sections
                        : root.sections.filter(function(entry) { return entry.key === "account" })
                    delegate: ItemDelegate {
                        id: entryRow
                        required property var modelData
                        Layout.fillWidth: true
                        padding: 10
                        focusPolicy: Theme.pressFocus
                        background: Rectangle {
                            radius: Theme.radius
                            color: entryRow.down ? Theme.pressed : (entryRow.hovered ? Theme.rowHover : "transparent")
                        }
                        contentItem: RowLayout {
                            Label {
                                Layout.fillWidth: true
                                text: entryRow.modelData.title
                                color: Theme.text
                            }
                            Icon {
                                name: "chevron"
                                color: Theme.textDim
                                rotation: entryRow.mirrored ? root.kQuarterTurn : -root.kQuarterTurn
                            }
                        }
                        onClicked: root.section = entryRow.modelData.key
                    }
                }
            }
        }

        Loader {
            id: pane
            visible: root.section.length > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: root.section.length > 0 && root.account !== null
            readonly property var files: ({
                chats: "BotChatsPane.qml", contacts: "BotContactsPane.qml", aliases: "BotAliasesPane.qml",
                sign: "BotSignPane.qml", api: "BotApiPane.qml", account: "BotSettingsPane.qml",
                group: "BotGroupPane.qml", members: "BotMembersPane.qml", requests: "BotRequestsPane.qml",
                posts: "BotPostsPane.qml", seeder: "BotSeederPane.qml", publicity: "BotPublicPane.qml"
            })
            source: pane.files[root.section] || ""
            onLoaded: {
                pane.item.session = root.session
                pane.item.base = root.base
                pane.item.account = Qt.binding(function() { return root.account })
                pane.item.client = paneClient
            }
            Connections {
                target: pane.item
                ignoreUnknownSignals: true
                function onChanged() {
                    root.refresh()
                    root.changed()
                }
                function onRemoved() { root.removed() }
                function onOpenChat(peer) {
                    root.section = "chats"
                    pane.item.peer = peer
                }
                function onAliasToAdd(alias) {
                    root.section = "contacts"
                    pane.item.prefill(alias)
                }
            }
        }
    }
}
