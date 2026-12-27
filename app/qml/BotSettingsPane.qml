// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Bazarish

ScrollColumn {
    id: root
    property var session: null
    property var client: null
    property string base: ""
    property var account: null
    property string avatar: ""
    property string storageText: ""
    property string errorText: ""
    property string keyText: ""
    property string exportPassword: ""
    property bool pickingAvatar: false
    property string filledFor: ""
    readonly property bool running: root.account !== null && root.account.running
    readonly property bool isGroup: root.account !== null && root.account.kind === "group"
    signal changed()
    signal removed()

    inset: Theme.contentInset
    spacing: 8

    function failed(problem) {
        root.errorText = problem
        root.keyText = ""
        databaseWindow.note = ""
    }
    function said(text) {
        root.errorText = ""
        window.showToast(text)
    }
    function loadAvatar() {
        root.client.call("GET", root.base + "/avatar", undefined, function(data) {
            root.avatar = typeof data === "string" ? data : ""
        }, function() { root.avatar = "" })
    }
    function loadStorage() {
        root.client.open([root.base + "/storage"], function(got) {
            root.storageText = App.humanBytes(got[0].fileBytes)
        })
    }
    function askExportPassword() {
        askText.allowEmpty = true
        askText.secret = true
        askText.ask(qsTr("Back up this account"), qsTr("Password for the backup"), "", qsTr("Continue"), function(password) {
            root.exportPassword = password
            exportDialog.open()
        })
    }
    function doing(action) {
        return root.client !== null && root.client.doing("POST " + root.base + action)
    }
    function act(body, done) {
        root.errorText = ""
        root.client.call("POST", root.base, body, function(data) {
            if (done) {
                done(data)
            }
            root.changed()
        }, root.failed)
    }

    function keepHistory(keeps) {
        keepsHistory.checked = keeps
        root.errorText = ""
        root.client.call("POST", root.base, {action: "history", keeps: keeps}, function() { root.changed() },
            function(problem) {
                keepsHistory.checked = !keeps
                root.failed(problem)
            })
    }

    onAccountChanged: if (root.account && root.filledFor !== root.account.id) {
        root.filledFor = root.account.id
        nameField.text = root.account.name
        statusField.text = root.account.statusText
        keepsHistory.checked = root.account.history
    }
    onClientChanged: if (root.client && root.running) {
        root.loadAvatar()
        root.loadStorage()
    }

    BotConfirm { id: confirm }
    BotAskText { id: askText }

    FileDialog {
        id: avatarDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["Images (*.png *.jpg *.jpeg *.webp *.bmp)", "All files (*)"]
        onAccepted: avatarCrop.openFor(selectedFile)
    }
    Connections {
        target: App
        enabled: root.pickingAvatar
        function onAvatarPickFailed(reason) {
            root.pickingAvatar = false
            window.showToast(reason)
        }
        function onAvatarPicked(uri) {
            root.pickingAvatar = false
            if (uri.length > 0) {
                avatarCrop.openFor(uri)
            }
        }
    }
    AvatarCropDialog {
        id: avatarCrop
        session: root.session
        onCropped: function(grab) {
            root.client.avatar(root.base + "/avatar", grab, root.loadAvatar, root.failed)
        }
    }
    FileDialog {
        id: exportDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: "bazarish"
        nameFilters: ["Bazarish backup (*.bazarish)", "All files (*)"]
        currentFile: root.session && root.account
            ? root.session.defaultSaveUrl((root.account.name.length > 0 ? root.account.name : "bazarish")
                .replace(/[^A-Za-z0-9._-]+/g, "_") + ".bazarish") : ""
        onAccepted: {
            root.said(qsTr("Downloading..."))
            root.client.download("POST", root.base + "/export", selectedFile, function() {
                root.said(qsTr("Saved"))
            }, root.failed, {bundlePassphrase: root.exportPassword})
            root.exportPassword = ""
        }
    }

    ColumnLayout {
        visible: root.running
        Layout.fillWidth: true
        spacing: 8

        BotSectionTitle { Layout.topMargin: 0; text: qsTr("Name") }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            TextField {
                id: nameField
                Layout.fillWidth: true
                onAccepted: saveName.clicked()
            }
            MenuButton {
                id: saveName
                text: qsTr("Save")
                working: root.doing(" rename")
                onClicked: root.act({action: "rename", name: nameField.text.trim()},
                    function() { root.said(qsTr("Saved")) })
            }
        }

        BotSectionTitle { text: qsTr("Avatar") }
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Rectangle {
                Layout.preferredWidth: Theme.avatar
                Layout.preferredHeight: Theme.avatar
                radius: Theme.avatar / 2
                color: Theme.surfaceAlt
                Image {
                    anchors.fill: parent
                    source: root.avatar.length > 0 ? App.roundPicture(root.avatar) : ""
                    smooth: true
                    mipmap: true
                }
            }
            MenuButton {
                text: qsTr("Choose a picture")
                working: root.client !== null && root.client.doing("FILE " + root.base + "/avatar")
                onClicked: {
                    if (App.mobile && App.canPickPictures) {
                        root.pickingAvatar = true
                        App.pickAvatar()
                    } else {
                        avatarDialog.open()
                    }
                }
            }
            MenuButton {
                visible: root.avatar.length > 0
                danger: true
                text: qsTr("Remove")
                working: root.client !== null && root.client.doing("DELETE " + root.base + "/avatar")
                onClicked: root.client.call("DELETE", root.base + "/avatar", undefined, root.loadAvatar, root.failed)
            }
        }

        BotSectionTitle { text: qsTr("Description") }
        TextArea {
            id: statusField
            color: Theme.text
            placeholderTextColor: Theme.textDim
            selectByMouse: true
            background: Rectangle {
                radius: Theme.radius
                color: Theme.control
                border.color: statusField.activeFocus ? Theme.accent : Theme.controlEdge
            }
            Layout.fillWidth: true
            wrapMode: TextEdit.Wrap
            placeholderText: qsTr("Seen by the contacts")
        }
        RowLayout {
            Layout.fillWidth: true
            BotHint {
                text: Array.from(statusField.text.trim()).length + "/"
                    + (root.account ? root.account.statusMaxChars : 0)
            }
            MenuButton {
                text: qsTr("Save")
                working: root.doing(" set-status")
                onClicked: root.act({action: "set-status", status: statusField.text.trim()}, function() {
                    root.said(qsTr("Saved"))
                })
            }
        }

        MenuButton {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacing
            iconName: "key"
            text: qsTr("Keys")
            onClicked: keysWindow.open()
        }
        MenuButton {
            Layout.fillWidth: true
            iconName: "disk"
            text: qsTr("Database")
            onClicked: {
                databaseWindow.note = ""
                databaseWindow.open()
            }
        }
        MenuButton {
            Layout.fillWidth: true
            iconName: "save"
            text: qsTr("Back up this account")
            working: root.client !== null && root.client.doing("FILE " + root.base + "/export")
            onClicked: {
                if (root.isGroup) {
                    confirm.ask(qsTr("Back up this account"), qsTr("Members, posts and group settings are not in the backup"),
                        qsTr("Continue"), false, root.askExportPassword)
                } else {
                    root.askExportPassword()
                }
            }
        }
        MenuButton {
            Layout.fillWidth: true
            iconName: "stop"
            text: qsTr("Switch off")
            working: root.doing(" disable")
            onClicked: confirm.ask(qsTr("Switch off"), qsTr("The account stops answering, and its I2P address goes down"),
                qsTr("Switch off"), false, function() { root.act({action: "disable"}) })
        }
    }

    MenuButton {
        Layout.fillWidth: true
        danger: true
        iconName: "trash"
        text: qsTr("Delete")
        working: root.client !== null && root.client.doing("DELETE " + root.base)
        onClicked: confirm.ask(qsTr("Delete the account?"),
            qsTr("Closes the account and deletes its file, mailbox, conversations and tokens. To keep the account, export it first."),
            qsTr("Delete"), true, function() {
                root.client.call("DELETE", root.base, undefined, root.removed, root.failed)
            })
    }

    ServerNotice {
        window: keysWindow
        session: root.session
        client: root.client
        owner: root
    }
    ServerNotice {
        window: databaseWindow
        session: root.session
        client: root.client
        owner: root
    }
    KeyboardDialog {
        id: keysWindow
        padding: 0
        header: WindowHeader {
            title: qsTr("Keys")
            crumbs: root.client ? root.client.crumbs : ""
            busy: root.client !== null && root.client.busy
            onCloseClicked: keysWindow.close()
        }
        contentItem: ScrollColumn {
            inset: Theme.contentInset
            spacing: 8
            BotHint {
                text: qsTr("A new address replaces this account's destination key. Invite links already handed out stop working. Contacts receive the new card.")
            }
            BotHint {
                visible: root.keyText.length > 0
                text: root.keyText
                color: Theme.text
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                MenuButton {
                    danger: true
                    text: qsTr("New address")
                    working: root.doing(" new-address")
                    onClicked: confirm.ask(qsTr("New address"), qsTr("The old address stops answering"),
                        qsTr("Continue"), true, function() {
                            root.keyText = qsTr("Creating a new address...")
                            root.act({action: "new-address"}, function() {
                                root.keyText = qsTr("Created. It is published once its tunnels are built.")
                            })
                        })
                }
            }
            ColumnLayout {
                visible: root.account !== null && (root.account.pendingRouting.length > 0 || root.account.pendingRegistry)
                Layout.fillWidth: true
                spacing: 4
                BotHint {
                    text: qsTr("The new card has not reached all contacts")
                    color: Theme.warn
                }
                BotHint {
                    visible: root.account !== null && root.account.pendingRegistry
                    text: qsTr("The alias registry has not accepted the new address yet. It is retried every ten seconds.")
                }
                Repeater {
                    model: root.account ? root.account.pendingRouting : []
                    delegate: ListBlock {
                        required property string modelData
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            MiddleElided {
                                Layout.fillWidth: true
                                full: modelData
                                color: Theme.textDim
                                font.pixelSize: Theme.fontSmall
                            }
                            MenuButton {
                                text: qsTr("Retry")
                                working: root.doing(" retry-routing")
                                onClicked: root.act({action: "retry-routing", peer: modelData}, function() {
                                    root.keyText = qsTr("Sent. The list clears on delivery.")
                                })
                            }
                        }
                    }
                }
            }
        }
    }

    KeyboardDialog {
        id: databaseWindow
        padding: 0
        property string note: ""
        header: WindowHeader {
            title: qsTr("Database")
            crumbs: root.client ? root.client.crumbs : ""
            busy: root.client !== null && root.client.busy
            onCloseClicked: databaseWindow.close()
        }
        contentItem: ScrollColumn {
            inset: Theme.contentInset
            spacing: 8
            BotHint { text: root.storageText }
            BotHint {
                visible: databaseWindow.note.length > 0
                text: databaseWindow.note
                color: Theme.success
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Keep the history")
                    color: Theme.text
                    wrapMode: Text.Wrap
                }
                Toggle {
                    id: keepsHistory
                    objectName: "keepsHistory"
                    working: root.doing(" history")
                    onToggled: {
                        if (keepsHistory.checked) {
                            root.keepHistory(true)
                            return
                        }
                        keepsHistory.checked = true
                        confirm.ask(qsTr("Stop keeping the history?"), qsTr("Stored history is deleted"), qsTr("Delete"), true,
                            function() { root.keepHistory(false) })
                    }
                }
            }
            BotHint {
                visible: !keepsHistory.checked
                text: root.isGroup ? qsTr("The group will keep only a buffer of the latest posts, without keeping history for good")
                    : qsTr("The bot will not keep chats")
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                MenuButton {
                    text: qsTr("Compact")
                    working: root.client !== null && root.client.doing("POST " + root.base + "/storage/compact")
                    onClicked: {
                        databaseWindow.note = qsTr("Compacting...")
                        root.client.call("POST", root.base + "/storage/compact", undefined, function(data) {
                            root.storageText = App.humanBytes(data.fileBytes)
                            databaseWindow.note = qsTr("Compacted")
                        }, root.failed)
                    }
                }
            }
        }
    }
}
