// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ScrollColumn {
    id: root
    property var session: null
    property var client: null
    property string base: ""
    property var account: null
    property var contacts: []
    property string errorText: ""
    signal changed()
    signal openChat(string peer)

    inset: Theme.contentInset
    spacing: 8

    function failed(problem) {
        root.errorText = problem
    }
    function refresh() {
        root.client.call("GET", root.base + "/contacts", undefined, function(data) { root.contacts = data },
            root.failed)
    }
    function accept(fingerprint) {
        root.errorText = ""
        root.client.call("POST", root.base + "/contacts", {accept: fingerprint}, root.refresh, root.failed)
    }
    function prefill(alias) {
        target.text = alias
    }
    function add() {
        Qt.inputMethod.commit()
        const typed = target.text.trim()
        if (typed.length === 0) {
            return
        }
        root.errorText = ""
        const body = typed.startsWith(App.aliasSigil) ? {alias: typed, text: intro.text}
            : {invite: typed, text: intro.text}
        root.client.call("POST", root.base + "/contacts", body, function() {
            target.text = ""
            root.refresh()
        }, root.failed)
    }

    onClientChanged: if (root.client) { root.refresh() }
    onAccountChanged: if (root.account) { accepts.checked = root.account.acceptsContacts }

    CopyableError {
        visible: root.errorText.length > 0
        Layout.fillWidth: true
        session: root.session
        reason: root.errorText
    }

    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: qsTr("Accept contact requests automatically")
            color: Theme.text
            wrapMode: Text.Wrap
        }
        Toggle {
            id: accepts
            onToggled: root.client.call("POST", root.base, {action: "accept-contacts", accepts: accepts.checked},
                root.changed, function(problem) {
                    accepts.checked = !accepts.checked
                    root.failed(problem)
                })
        }
    }

    BotHint {
        visible: root.contacts.length === 0
        text: qsTr("Nobody yet")
    }

    Repeater {
        model: root.contacts
        delegate: ItemDelegate {
            id: row
            required property var modelData
            Layout.fillWidth: true
            padding: 10
            enabled: !modelData.accepting
            focusPolicy: Theme.pressFocus
            background: Rectangle {
                radius: Theme.radius
                color: row.down ? Theme.pressed : (row.hovered ? Theme.rowHover : "transparent")
            }
            contentItem: RowLayout {
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.name.length > 0 ? row.modelData.name : qsTr("no name yet")
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.fingerprint
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        elide: Text.ElideMiddle
                    }
                }
                Label {
                    text: !row.modelData.pending ? qsTr("Open the chat")
                        : row.modelData.accepting ? qsTr("accepting...") : qsTr("Accept")
                    color: row.modelData.pending ? Theme.green : Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
            }
            onClicked: {
                if (modelData.pending) {
                    root.accept(modelData.fingerprint)
                } else {
                    root.openChat(modelData.fingerprint)
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            iconName: "plus"
            text: qsTr("Add a contact")
            onClicked: adder.open()
        }
    }

    KeyboardDialog {
        id: adder
        padding: 0
        header: WindowHeader {
            title: qsTr("Add a contact")
            showClose: false
        }
        footer: DialogButtons {
            acceptText: qsTr("Send request")
            acceptEnabled: target.displayText.trim().length > 0
            onAccepted: adder.accept()
            onRejected: adder.reject()
        }
        onAccepted: root.add()
        contentItem: ScrollColumn {
            inset: Theme.contentInset
            spacing: 8
            FormField {
                id: target
                Layout.fillWidth: true
                label: qsTr("Invite link or %1alias").arg(App.aliasSigil + "⁠")
            }
            FormField {
                id: intro
                Layout.fillWidth: true
                label: qsTr("Introduction")
                validator: Utf8Limit { maxBytes: App.maxGreetingBytes }
            }
        }
    }
}
