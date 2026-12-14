// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property string host: ""
    property string name: ""
    property var system: null
    property var admins: []
    property string you: ""
    property var accounts: []
    property bool reached: false
    property string errorText: ""
    property string pendingImport: ""
    readonly property int kRefreshMs: 30000
    readonly property int kSecondsPerMinute: 60
    readonly property int kMsPerSecond: 1000
    readonly property var kinds: [
        {kind: "bot", title: qsTr("Bots"), create: qsTr("New bot"), none: qsTr("No bots")},
        {kind: "group", title: qsTr("Groups"), create: qsTr("New group"), none: qsTr("No groups")},
        {kind: "seeder", title: qsTr("Seeders"), create: qsTr("New seeder"), none: qsTr("No seeders")}
    ]

    function failed(problem) {
        root.errorText = problem
    }
    function refresh() {
        if (!root.opened) {
            return
        }
        client.call("GET", "/ui/system", undefined, function(data) {
            root.system = data
            root.reached = true
            root.errorText = ""
        }, function(problem) {
            root.reached = false
            root.failed(problem)
        })
        client.call("GET", "/ui/admins", undefined, function(data) {
            root.admins = data.admins
            root.you = data.you
        }, root.failed)
        root.refreshAccounts()
    }
    function refreshAccounts() {
        client.call("GET", "/ui/accounts", undefined, function(data) { root.accounts = data }, root.failed)
    }
    function ofKind(kind) {
        return root.accounts.filter(function(account) { return account.kind === kind })
    }
    function inviteAdmin() {
        client.call("POST", "/ui/admins/invites", {}, function(made) {
            const minutes = Math.round((made.expiresAt * root.kMsPerSecond - Date.now())
                / (root.kSecondsPerMinute * root.kMsPerSecond))
            inviteSheet.link = made.link
            inviteSheet.note = qsTr("The link works once, for %1 min").arg(minutes)
            inviteSheet.open()
        }, root.failed)
    }
    function removeAdmin(fingerprint) {
        confirm.ask(qsTr("Remove the admin?"), fingerprint, qsTr("Remove"), true, function() {
            client.call("DELETE", "/ui/admins/" + encodeURIComponent(fingerprint), undefined, root.refresh,
                root.failed)
        })
    }
    function create(entry) {
        askText.ask(entry.create, qsTr("Name"), "", qsTr("Create"), function(name) {
            client.call("POST", "/ui/accounts", {action: "create", name: name, kind: entry.kind}, function(made) {
                root.refreshAccounts()
                root.openAccount(made.id)
            }, root.failed)
        })
    }
    function openAccount(id) {
        accountWindow.accountId = id
        root.close()
        accountWindow.openFrom(root)
    }
    function importAccount(fileUrl) {
        const bundle = root.session.readFileBase64(fileUrl)
        if (bundle.length === 0) {
            root.failed(qsTr("The file could not be read"))
            return
        }
        askText.allowEmpty = true
        askText.secret = true
        askText.ask(qsTr("Import an account"), qsTr("The backup's password"), "", qsTr("Import"), function(password) {
            client.call("POST", "/ui/accounts", {action: "import", bundle: bundle, bundlePassphrase: password},
                function(made) {
                    root.refreshAccounts()
                    root.openAccount(made.id)
                }, root.failed)
        })
    }

    onAboutToShow: {
        if (root.returning) {
            return
        }
        root.system = null
        root.admins = []
        root.accounts = []
        root.reached = false
        root.errorText = ""
        client.forget()
    }
    onOpened: root.refresh()

    Timer {
        interval: root.kRefreshMs
        repeat: true
        running: root.opened
        onTriggered: root.refresh()
    }

    ServerClient {
        id: client
        session: root.session
        host: root.host
    }

    BotConfirm { id: confirm }
    BotAskText { id: askText }

    ShareLinkSheet {
        id: inviteSheet
        title: qsTr("Invite an admin")
    }

    BotHostSystemWindow {
        id: systemWindow
        session: root.session
        host: root.host
    }

    BotAccountWindow {
        id: accountWindow
        session: root.session
        host: root.host
        onChanged: root.refreshAccounts()
    }

    FileDialog {
        id: importDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["Bazarish backup (*.bazarish)", "All files (*)"]
        onAccepted: root.importAccount(selectedFile)
    }

    ContextMenu {
        id: hostMenu
        ContextMenuItem {
            text: qsTr("Rename")
            iconName: "edit"
            onTriggered: askText.ask(qsTr("Rename the server"), qsTr("Server name"), root.name, qsTr("Save"),
                function(name) {
                    root.session.saveServer(root.host, name, "bot")
                    root.name = name
                })
        }
        ContextMenuItem {
            text: qsTr("Remove from the list")
            iconName: "trash"
            danger: true
            onTriggered: confirm.ask(qsTr("Remove the server from the list?"),
                qsTr("The server keeps running, and this account stays its admin"), qsTr("Remove"), true,
                function() {
                    root.session.forgetServer(root.host)
                    root.goBack()
                })
        }
    }

    component AccountRow: ItemDelegate {
        id: row
        property var account: ({})
        padding: 10
        focusPolicy: Theme.pressFocus
        background: Rectangle {
            radius: Theme.radius
            color: row.down ? Theme.pressed : (row.hovered ? Theme.rowHover : "transparent")
        }
        contentItem: RowLayout {
            spacing: 10
            Rectangle {
                Layout.preferredWidth: Theme.presenceDot
                Layout.preferredHeight: Theme.presenceDot
                radius: Theme.presenceDot / 2
                color: row.account.running ? Theme.success : Theme.textFaint
            }
            Label {
                Layout.fillWidth: true
                text: row.account.name.length > 0 ? row.account.name : qsTr("unnamed account")
                color: Theme.text
                elide: Text.ElideRight
            }
            Label {
                visible: !row.account.enabled
                text: qsTr("off")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }
        }
        onClicked: root.openAccount(row.account.id)
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.name
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
            IconButton {
                iconName: "gear"
                Accessible.name: qsTr("Server settings")
                enabled: root.reached
                onClicked: {
                    root.close()
                    systemWindow.openFrom(root)
                }
            }
            IconButton {
                id: moreButton
                iconName: "more"
                Accessible.name: qsTr("Actions")
                onClicked: hostMenu.popup(moreButton, 0, moreButton.height)
            }
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            RowLayout {
                visible: client.busy && !root.reached
                Layout.fillWidth: true
                spacing: 8
                BeamSpinner {
                    Layout.preferredWidth: Theme.iconInline
                    Layout.preferredHeight: Theme.iconInline
                    beam: 2
                    color: Theme.textDim
                    running: client.busy
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Reaching the server...")
                    color: Theme.textDim
                    wrapMode: Text.Wrap
                }
            }

            CopyableError {
                visible: root.errorText.length > 0
                Layout.fillWidth: true
                session: root.session
                reason: root.errorText
            }

            ColumnLayout {
                visible: root.system !== null
                Layout.fillWidth: true
                spacing: 6
                BotFact {
                    label: qsTr("Memory now / peak / on the server")
                    value: root.system ? App.humanBytes(root.system.memory.residentBytes) + " / "
                        + App.humanBytes(root.system.memory.peakBytes) + " / "
                        + App.humanBytes(root.system.memory.totalBytes) : ""
                }
                BotFact {
                    label: qsTr("Disk used / free / on the server")
                    value: root.system ? App.humanBytes(root.system.disk.stateBytes) + " / "
                        + App.humanBytes(root.system.disk.freeBytes) + " / "
                        + App.humanBytes(root.system.disk.totalBytes) : ""
                }
            }

            BotSectionTitle {
                visible: root.reached
                text: qsTr("Admins")
            }
            Repeater {
                model: root.reached ? root.admins : []
                delegate: RowLayout {
                    required property string modelData
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        Layout.fillWidth: true
                        text: modelData === root.you ? qsTr("%1 (you)").arg(modelData) : modelData
                        color: Theme.text
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.WrapAnywhere
                    }
                    IconButton {
                        visible: modelData !== root.you
                        iconName: "trash"
                        tint: Theme.danger
                        Accessible.name: qsTr("Remove")
                        onClicked: root.removeAdmin(modelData)
                    }
                }
            }
            RowLayout {
                visible: root.reached
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                MenuButton {
                    text: qsTr("Invite an admin")
                    onClicked: root.inviteAdmin()
                }
            }

            Repeater {
                model: root.reached ? root.kinds : []
                delegate: ColumnLayout {
                    id: section
                    required property var modelData
                    readonly property var listed: root.ofKind(modelData.kind)
                    readonly property bool creatable: modelData.kind !== "seeder"
                        || (root.system !== null && root.system.transport !== "sam")
                    visible: section.creatable || section.listed.length > 0
                    Layout.fillWidth: true
                    spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        BotSectionTitle {
                            Layout.topMargin: 0
                            text: section.modelData.title
                        }
                        IconButton {
                            visible: section.creatable
                            iconName: "plus"
                            Accessible.name: section.modelData.create
                            onClicked: root.create(section.modelData)
                        }
                    }
                    BotHint {
                        visible: section.listed.length === 0
                        text: section.modelData.none
                    }
                    Repeater {
                        model: section.listed
                        delegate: AccountRow {
                            required property var modelData
                            Layout.fillWidth: true
                            account: modelData
                        }
                    }
                }
            }

            RowLayout {
                visible: root.reached
                Layout.fillWidth: true
                Layout.topMargin: 8
                Item { Layout.fillWidth: true }
                MenuButton {
                    text: qsTr("Import an account")
                    onClicked: importDialog.open()
                }
            }
        }
    }
}
