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
    property string errorText: ""
    readonly property var tokens: root.account ? root.account.tokens : []
    readonly property int kMsPerSecond: 1000
    // i2pd serves its HTTP proxy here by default.
    readonly property string kI2pHttpProxy: "http://127.0.0.1:4444"
    readonly property string apiAddress: root.account && root.account.apiAddress ? root.account.apiAddress : ""
    readonly property string examplePath: root.account && root.account.kind === "group" ? "/v1/group"
        : "/v1/events?since=0\\&wait=60"
    signal changed()

    inset: Theme.contentInset
    spacing: 8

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
        root.client.call("GET", "/ui/settings", undefined, function(data) { root.listen = data.listen }, root.failed)
    }

    BotConfirm { id: confirm }

    BotHint {
        text: qsTr("The API takes a token in the Authorization header. A token opens this account only. It is shown once, when issued.")
    }

    CopyableError {
        visible: root.errorText.length > 0
        Layout.fillWidth: true
        session: root.session
        reason: root.errorText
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
        text: qsTr("The API can also answer on an I2P address of this account, through the router of this host")
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            visible: root.apiAddress.length === 0
            text: qsTr("Add an I2P address")
            enabled: !root.client || !root.client.busy
            onClicked: root.addAddress()
        }
        MenuButton {
            visible: root.apiAddress.length > 0
            danger: true
            text: qsTr("Remove the I2P address")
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
        delegate: RowLayout {
            required property var modelData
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
                onClicked: root.revoke(modelData.name)
            }
        }
    }

    BotSectionTitle { text: qsTr("Example request") }
    BotFact {
        visible: root.listen.length > 0
        value: "curl -s http://" + root.listen + root.examplePath + " \\\n  -H \"Authorization: Bearer $TOKEN\""
        copyable: true
    }
    BotHint {
        visible: root.apiAddress.length > 0
        text: qsTr("Over I2P, through the HTTP proxy of an I2P router:")
    }
    BotFact {
        visible: root.apiAddress.length > 0
        value: "curl -s -x " + root.kI2pHttpProxy + " http://" + root.apiAddress + root.examplePath
            + " \\\n  -H \"Authorization: Bearer $TOKEN\""
        copyable: true
    }
    BotHint {
        text: qsTr("More in the documentation: %1").arg("https://bazarish.org/bot-api.html")
    }
}
