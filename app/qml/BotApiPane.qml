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
    property string issued: ""
    property string issuedName: ""
    property string listen: ""
    property bool known: false
    property string errorText: ""
    readonly property var tokens: root.account ? root.account.tokens : []
    readonly property int kMsPerSecond: 1000
    readonly property string kDocsUrl: "https://bazarish.org/bot-api.html"
    readonly property string apiAddress: root.account && root.account.apiAddress ? root.account.apiAddress : ""
    signal changed()

    inset: Theme.contentInset
    spacing: 8
    ready: root.known

    function failed(problem) {
        root.errorText = problem
    }
    function issue() {
        Qt.inputMethod.commit()
        const name = tokenName.text.trim()
        root.errorText = ""
        root.client.call("POST", root.base + "/tokens", {name: name}, function(token) {
            root.issued = token.token
            root.issuedName = name
            tokenName.text = ""
            root.changed()
        }, root.failed)
    }
    function revoke(name) {
        confirm.ask(qsTr("Revoke the token?"), name, qsTr("Revoke"), true, function() {
            root.client.call("DELETE", root.base + "/tokens/" + encodeURIComponent(name), undefined, function() {
                if (name === root.issuedName) {
                    root.issued = ""
                    root.issuedName = ""
                }
                root.changed()
            }, root.failed)
        })
    }

    function addAddress() {
        root.errorText = ""
        root.client.call("POST", root.base + "/api-address", undefined, root.changed, root.failed)
    }
    function removeAddress() {
        confirm.ask(qsTr("Remove the I2P address"), qsTr("The address stops answering for good. Continue?"),
            qsTr("Delete"), true, function() {
                root.client.call("DELETE", root.base + "/api-address", undefined, root.changed, root.failed)
            })
    }

    onClientChanged: if (root.client) {
        root.client.open(["/ui/settings"], function(got) {
            root.listen = got[0].listen
            root.known = true
        })
    }

    BotConfirm { id: confirm }

    BotHint {
        text: qsTr("The API takes a token in the Authorization header. A token opens this account only. It is shown once, when issued.")
    }

    BotSectionTitle { text: qsTr("Access") }
    BotFact {
        visible: root.listen.length > 0
        label: qsTr("Locally, always on")
        value: "http://" + root.listen
        copyable: true
    }
    BotFact {
        visible: root.apiAddress.length > 0
        label: qsTr("Over I2P")
        value: root.apiAddress
        copyable: true
    }
    BotHint {
        visible: root.apiAddress.length === 0
        text: qsTr("For non-local use, the API can answer on an I2P address")
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            visible: root.apiAddress.length === 0
            text: qsTr("Add an I2P address")
            working: root.client !== null && root.client.doing("POST " + root.base + "/api-address")
            onClicked: root.addAddress()
        }
        MenuButton {
            visible: root.apiAddress.length > 0
            danger: true
            text: qsTr("Remove the I2P address")
            working: root.client !== null && root.client.doing("DELETE " + root.base + "/api-address")
            onClicked: root.removeAddress()
        }
    }

    BotSectionTitle { text: qsTr("Issue a token") }
    FormField {
        id: tokenName
        Layout.fillWidth: true
        label: qsTr("Name")
        placeholder: qsTr("what this token is for")
        inputField.onAccepted: if (tokenName.displayText.trim().length > 0) { root.issue() }
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            primary: true
            text: qsTr("Issue")
            working: root.client !== null && root.client.doing("POST " + root.base + "/tokens")
            enabled: tokenName.displayText.trim().length > 0
            onClicked: root.issue()
        }
    }
    BotFact {
        visible: root.issued.length > 0
        label: qsTr("Token")
        value: root.issued
        copyable: true
    }

    BotSectionTitle { text: qsTr("Issued tokens") }
    BotHint {
        visible: root.tokens.length === 0
        text: qsTr("No tokens issued")
    }
    Repeater {
        model: root.tokens
        delegate: ListBlock {
            required property var modelData
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Label {
                        Layout.fillWidth: true
                        text: modelData.name
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("issued %1").arg(new Date(modelData.createdAt * root.kMsPerSecond)
                            .toLocaleDateString(Qt.locale(Tr.language), Locale.ShortFormat))
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                    }
                }
                MenuButton {
                    danger: true
                    text: qsTr("Revoke")
                    working: root.client !== null && root.client.doing("DELETE " + root.base + "/tokens/"
                        + encodeURIComponent(modelData.name))
                    onClicked: root.revoke(modelData.name)
                }
            }
        }
    }

    BotHint {
        Layout.topMargin: 8
        text: qsTr("The API is described in the documentation: %1").arg(App.linksHtml(root.kDocsUrl))
        textFormat: Text.StyledText
        linkColor: Theme.accent
        onLinkActivated: function(link) { docsWarning.ask(link) }
    }
    LinkWarningDialog { id: docsWarning }
}
