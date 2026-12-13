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
    property string savedText: ""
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
        root.contentItem.contentY = root.contentItem.originY
    }
    function said(text) {
        root.errorText = ""
        root.savedText = text
    }
    function loadAvatar() {
        root.client.call("GET", root.base + "/avatar", undefined, function(data) {
            root.avatar = typeof data === "string" ? data : ""
        }, function() { root.avatar = "" })
    }
    function loadStorage() {
        root.client.call("GET", root.base + "/storage", undefined, function(data) {
            root.storageText = App.humanBytes(data.fileBytes)
        }, root.failed)
    }
    function act(body, done) {
        root.client.call("POST", root.base, body, function(data) {
            if (done) {
                done(data)
            }
            root.changed()
        }, root.failed)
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

    CopyableError {
        visible: root.errorText.length > 0
        Layout.fillWidth: true
        session: root.session
        reason: root.errorText
    }
    BotHint {
        visible: root.savedText.length > 0 && root.errorText.length === 0
        text: root.savedText
        color: Theme.success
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
                clip: true
                Image {
                    anchors.fill: parent
                    visible: root.avatar.length > 0
                    source: root.avatar
                    fillMode: Image.PreserveAspectCrop
                }
            }
            MenuButton {
                text: qsTr("Choose a picture")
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
                onClicked: root.client.call("DELETE", root.base + "/avatar", undefined, root.loadAvatar, root.failed)
            }
        }

        BotSectionTitle { text: qsTr("Status") }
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
                onClicked: root.act({action: "set-status", status: statusField.text.trim()}, function() {
                    root.said(qsTr("Saved"))
                })
            }
        }

        BotSectionTitle { text: qsTr("Keys") }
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
                delegate: RowLayout {
                    required property string modelData
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: modelData
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        elide: Text.ElideMiddle
                    }
                    MenuButton {
                        text: qsTr("Retry")
                        onClicked: root.act({action: "retry-routing", peer: modelData}, function() {
                            root.said(qsTr("Sent. The list clears on delivery."))
                        })
                    }
                }
            }
        }

        BotSectionTitle { text: qsTr("Database") }
        BotHint { text: root.storageText }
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
                onToggled: {
                    const keeps = keepsHistory.checked
                    if (keeps) {
                        root.act({action: "history", keeps: true})
                        return
                    }
                    keepsHistory.checked = true
                    confirm.ask(qsTr("Stop keeping the history?"), qsTr("Stored history is deleted"), qsTr("Delete"), true,
                        function() {
                            keepsHistory.checked = false
                            root.act({action: "history", keeps: false})
                        })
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
                onClicked: {
                    root.said(qsTr("Compacting..."))
                    root.client.call("POST", root.base + "/storage/compact", undefined, function(data) {
                        root.storageText = App.humanBytes(data.fileBytes)
                        root.said(qsTr("Compacted"))
                    }, root.failed)
                }
            }
        }

        BotSectionTitle { text: qsTr("Back up this account") }
        BotHint {
            visible: root.isGroup
            text: qsTr("Members, posts and group settings are not in the backup")
            color: Theme.warn
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                text: qsTr("Export")
                onClicked: {
                    askText.allowEmpty = true
                    askText.secret = true
                    askText.ask(qsTr("Back up this account"), qsTr("Password for the backup"), "", qsTr("Continue"),
                        function(password) {
                            root.exportPassword = password
                            exportDialog.open()
                        })
                }
            }
        }

        BotSectionTitle { text: qsTr("Switch off") }
        BotHint { text: qsTr("The account stops answering, and its I2P address goes down") }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                text: qsTr("Switch off")
                onClicked: root.act({action: "disable"})
            }
        }
    }

    BotSectionTitle { text: qsTr("Remove this account") }
    BotHint {
        text: qsTr("Closes the account and deletes its file, mailbox, conversations and tokens. To keep the account, export it first.")
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            danger: true
            text: qsTr("Delete")
            onClicked: confirm.ask(qsTr("Delete the account?"), "", qsTr("Delete"), true, function() {
                root.client.call("DELETE", root.base, undefined, root.removed, root.failed)
            })
        }
    }
}
