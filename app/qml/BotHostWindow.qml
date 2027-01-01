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
    property var admins: null
    property string you: ""
    property var accounts: null
    readonly property bool reached: root.system !== null
    readonly property var kTargets: ["/ui/system", "/ui/admins", "/ui/accounts"]
    property string errorText: ""
    property string pendingImport: ""
    readonly property int kRefreshMs: 30000
    readonly property real kIdleOpacity: 0.4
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
        client.load(root.kTargets, root.show)
    }
    function show(got) {
        root.system = got[0]
        root.admins = got[1].admins
        root.you = got[1].you
        root.accounts = got[2]
    }
    function ofKind(kind) {
        return root.accounts === null ? [] : root.accounts.filter(function(account) { return account.kind === kind })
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
                root.openAccount(made.id, name)
            }, root.failed)
        })
    }
    function openAccount(id, name) {
        accountWindow.accountId = id
        accountWindow.accountName = name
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
                    root.openAccount(made.id, "")
                }, root.failed)
        })
    }

    onAboutToShow: {
        if (root.returning) {
            return
        }
        root.system = null
        root.admins = null
        root.accounts = null
        root.errorText = ""
        client.forget()
        client.open(root.kTargets, root.show)
    }
    onOpened: if (root.returning) { root.refresh() }

    Timer {
        interval: root.kRefreshMs
        repeat: true
        running: root.opened
        onTriggered: if (!client.busy) { root.refresh() }
    }

    ServerClient {
        id: client
        objectName: "client"
        session: root.session
        host: root.host
    }

    ServerNotice {
        id: notice
        window: root
        session: root.session
        client: client
        owner: root
    }

    BotConfirm { id: confirm }
    BotAskText { id: askText }

    ShareLinkSheet {
        id: inviteSheet
        title: qsTr("Invite an admin")
    }

    BotHostSystemWindow {
        id: systemWindow
        serverName: root.name
        session: root.session
        host: root.host
    }

    BotAccountWindow {
        id: accountWindow
        objectName: "account"
        serverName: root.name
        session: root.session
        host: root.host
    }

    FileDialog {
        id: importDialog
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Bazarish backup") + " (*.bazarish)", qsTr("All files") + " (*)"]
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
                qsTr("The server keeps running, and this account's rights on it do not change"), qsTr("Remove"), true,
                function() {
                    root.session.forgetServer(root.host)
                    root.goBack()
                })
        }
    }

    component AccountRow: ItemDelegate {
        id: row
        property var account: null
        padding: 12
        focusPolicy: Theme.pressFocus
        background: BlockFrame { pressed: row.down; hovered: row.hovered }
        contentItem: RowLayout {
            spacing: 10
            Rectangle {
                Layout.preferredWidth: Theme.presenceDot
                Layout.preferredHeight: Theme.presenceDot
                radius: Theme.presenceDot / 2
                color: row.account !== null && row.account.running ? Theme.success : Theme.textFaint
            }
            Label {
                Layout.fillWidth: true
                text: row.account === null ? " " : row.account.name.length > 0 ? row.account.name
                    : qsTr("unnamed account")
                color: Theme.text
                elide: Text.ElideRight
                Bone {
                    visible: row.account === null
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
            Label {
                visible: row.account !== null && !row.account.enabled
                text: qsTr("off")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }
        }
        enabled: row.account !== null
        onClicked: root.openAccount(row.account.id, row.account.name)
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.name
            busy: client.busy
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
            IconButton {
                iconName: "gear"
                Accessible.name: qsTr("Server settings")
                enabled: root.reached
                opacity: enabled ? 1 : root.kIdleOpacity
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
            coveredBelow: notice.covered

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                BotFact {
                    ready: root.reached
                    label: qsTr("Memory now / peak / on the server")
                    value: root.system ? App.humanBytes(root.system.memory.residentBytes) + " / "
                        + App.humanBytes(root.system.memory.peakBytes) + " / "
                        + App.humanBytes(root.system.memory.totalBytes) : ""
                }
                BotFact {
                    ready: root.reached
                    label: qsTr("Disk used / free / on the server")
                    value: root.system ? App.humanBytes(root.system.disk.stateBytes) + " / "
                        + App.humanBytes(root.system.disk.freeBytes) + " / "
                        + App.humanBytes(root.system.disk.totalBytes) : ""
                }
            }

            BotSectionTitle { text: qsTr("Admins") }
            Repeater {
                model: root.admins !== null ? root.admins.length : 1
                delegate: ListBlock {
                    id: adminRow
                    required property int index
                    readonly property string admin: root.admins !== null && adminRow.index < root.admins.length
                        ? root.admins[adminRow.index] : ""
                    readonly property bool other: adminRow.admin.length > 0 && adminRow.admin !== root.you
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.minimumHeight: root.admins !== null && root.admins.length > 1
                            ? removeAdminButton.implicitHeight : 0
                        spacing: 8
                        MiddleElided {
                            Layout.fillWidth: true
                            full: adminRow.other || adminRow.admin.length === 0 ? adminRow.admin
                                : qsTr("%1 (this account)").arg(adminRow.admin)
                            color: Theme.text
                            font.pixelSize: Theme.fontSmall
                            Bone {
                                visible: adminRow.admin.length === 0
                                width: parent.width
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                        IconButton {
                            id: removeAdminButton
                            visible: adminRow.other
                            iconName: "trash"
                            working: client.doing("DELETE /ui/admins/" + encodeURIComponent(adminRow.admin))
                            Accessible.name: qsTr("Remove")
                            onClicked: root.removeAdmin(adminRow.admin)
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                MenuButton {
                    iconName: "link"
                    text: qsTr("Invite an admin")
                    enabled: root.reached
                    working: client.doing("POST /ui/admins/invites")
                    onClicked: root.inviteAdmin()
                }
            }

            Repeater {
                model: root.kinds
                delegate: ColumnLayout {
                    id: section
                    required property var modelData
                    readonly property var listed: root.ofKind(modelData.kind)
                    Layout.fillWidth: true
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        BotSectionTitle {
                            Layout.topMargin: 0
                            text: section.modelData.title
                        }
                        IconButton {
                            iconName: "plus"
                            enabled: root.reached
                            opacity: enabled ? 1 : root.kIdleOpacity
                            Accessible.name: section.modelData.create
                            onClicked: root.create(section.modelData)
                        }
                    }
                    BotHint {
                        visible: root.accounts !== null && section.listed.length === 0
                        text: section.modelData.none
                    }
                    Repeater {
                        model: root.accounts !== null ? section.listed.length : 1
                        delegate: AccountRow {
                            required property int index
                            Layout.fillWidth: true
                            account: index < section.listed.length ? section.listed[index] : null
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8
                Item { Layout.fillWidth: true }
                MenuButton {
                    text: qsTr("Import an account")
                    enabled: root.reached
                    working: client.doing("POST /ui/accounts import")
                    onClicked: importDialog.open()
                }
            }
        }
    }
}
