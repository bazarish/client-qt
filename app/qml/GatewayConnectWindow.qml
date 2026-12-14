// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property string joinedHost: ""
    property string errorText: ""
    property string prefill: ""
    readonly property var parsed: root.session ? root.session.readGatewayAdminLink(linkField.text) : ({})
    readonly property bool linkReady: root.parsed.host !== undefined
    readonly property string kInstallCommand:
        "curl -fsSL https://bazarish.org/setup.sh | sudo sh -s bazarish-gateway"
    readonly property int kUnauthorized: 401
    hugsContent: true
    margins: Theme.spacing
    bottomMargin: Theme.spacing + (typing ? App.keyboardInset : 0)
    signal connected(string host, string name)

    function openLink(link, from) {
        root.prefill = link
        root.openFrom(from)
    }
    function joined() {
        root.joinedHost = client.host
        nameField.text = qsTr("My gateway")
        nameField.inputField.forceActiveFocus()
        nameField.inputField.selectAll()
    }
    function join() {
        if (!root.linkReady || client.busy) {
            return
        }
        root.errorText = ""
        client.host = root.parsed.host
        if (root.parsed.invite.length === 0) {
            client.call("GET", "/ui/status", undefined, root.joined, function(problem, status) {
                root.errorText = status === root.kUnauthorized
                    ? qsTr("This account does not manage this gateway") : problem
            })
            return
        }
        client.call("POST", "/ui/admin/join", {invite: root.parsed.invite}, root.joined, function(problem) {
            root.errorText = problem
        })
    }
    function save() {
        const name = nameField.text.trim()
        if (name.length === 0) {
            return
        }
        root.session.saveServer(root.joinedHost, name, "gateway")
        const host = root.joinedHost
        root.close()
        root.connected(host, name)
    }

    onAboutToShow: {
        root.joinedHost = ""
        root.errorText = ""
        linkField.text = root.prefill
        root.prefill = ""
        client.forget()
    }

    ServerClient {
        id: client
        session: root.session
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Add your own server")
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 12

            ColumnLayout {
                visible: root.joinedHost.length === 0
                Layout.fillWidth: true
                spacing: 12

                BotFact {
                    label: qsTr("Install command for your own Linux server")
                    value: root.kInstallCommand
                    copyable: true
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Paste the link the server printed, or scan its QR code")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    FormField {
                        id: linkField
                        Layout.fillWidth: true
                        label: qsTr("Link")
                        enabled: !client.busy
                        inputField.onAccepted: root.join()
                    }
                    QrScanButton {
                        Layout.alignment: Qt.AlignBottom
                        enabled: !client.busy
                        onDecoded: function(text) { linkField.text = text }
                    }
                }
                Label {
                    visible: linkField.text.trim().length > 0 && !root.linkReady
                    Layout.fillWidth: true
                    text: qsTr("This is not a link to a gateway")
                    color: Theme.warn
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    visible: client.busy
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
                        text: qsTr("Connecting...")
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
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        primary: true
                        text: qsTr("Connect")
                        enabled: root.linkReady && !client.busy
                        onClicked: root.join()
                    }
                }
            }

            ColumnLayout {
                visible: root.joinedHost.length > 0
                Layout.fillWidth: true
                spacing: 12

                Label {
                    Layout.fillWidth: true
                    text: qsTr("This account manages the gateway now")
                    color: Theme.success
                    wrapMode: Text.Wrap
                }
                FormField {
                    id: nameField
                    Layout.fillWidth: true
                    label: qsTr("Server name")
                    inputField.onAccepted: root.save()
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        primary: true
                        text: qsTr("Save")
                        enabled: nameField.text.trim().length > 0
                        onClicked: root.save()
                    }
                }
            }
        }
    }
}
