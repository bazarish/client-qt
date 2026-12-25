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
    property var seen: null
    property string signature: ""
    property bool signing: false
    property string errorText: ""
    readonly property string typed: challenge.text.trim()
    readonly property int kChallengeHeight: 120

    inset: Theme.contentInset
    spacing: 8

    function describe() {
        root.seen = null
        root.signing = false
        root.signature = ""
        root.errorText = ""
        const asked = root.typed
        if (asked.length === 0 || !root.client) {
            return
        }
        root.client.call("POST", root.base + "/sign", {challenge: asked}, function(data) {
            if (root.typed === asked) {
                root.seen = data
            }
        }, function(problem) { root.errorText = problem })
    }
    function sign() {
        root.signing = true
        root.client.call("POST", root.base + "/sign", {challenge: root.typed, sign: true},
            function(data) { root.signature = data.signature },
            function(problem) { root.errorText = problem })
    }

    BotHint {
        text: qsTr("Paste the challenge from a site that signs in with a Bazarish key")
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        TextArea {
            id: challenge
            color: Theme.text
            placeholderTextColor: Theme.textDim
            selectByMouse: true
            background: Rectangle {
                radius: Theme.radius
                color: Theme.control
                border.color: challenge.activeFocus ? Theme.accent : Theme.controlEdge
            }
            Layout.fillWidth: true
            Layout.preferredHeight: root.kChallengeHeight
            placeholderText: qsTr("Paste the challenge")
            wrapMode: TextEdit.WrapAnywhere
            onTextChanged: root.describe()
        }
        QrScanButton {
            Layout.alignment: Qt.AlignTop
            onDecoded: function(text) { challenge.text = text }
        }
    }

    ColumnLayout {
        visible: root.seen !== null
        Layout.fillWidth: true
        spacing: 4
        BotHint {
            visible: root.seen !== null && !root.seen.ok
            text: root.seen && !root.seen.ok ? qsTr("This challenge cannot be signed: %1").arg(root.seen.problem) : ""
        }
        ColumnLayout {
            visible: root.seen !== null && root.seen.ok
            Layout.fillWidth: true
            spacing: 2
            BotHint { text: qsTr("You are signing in to") }
            BotSectionTitle {
                Layout.topMargin: 0
                text: root.seen && root.seen.ok ? root.seen.name : ""
            }
            Repeater {
                model: root.seen && root.seen.ok ? root.seen.place : []
                delegate: Label {
                    required property string modelData
                    Layout.fillWidth: true
                    text: modelData
                    color: Theme.text
                    wrapMode: Text.WrapAnywhere
                }
            }
            BotHint {
                visible: root.seen !== null && root.seen.ok && root.seen.role.length > 0
                text: root.seen && root.seen.ok ? qsTr("as %1").arg(root.seen.role) : ""
            }
            BotHint {
                text: root.seen && root.seen.ok && root.seen.place.length > 1
                    ? qsTr("Do not sign if the site you came from is not in the list")
                    : qsTr("Do not sign if this is not the site you came from")
                color: Theme.warn
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            primary: true
            text: qsTr("Sign")
            working: root.signing && root.client !== null && root.client.doing("POST " + root.base + "/sign")
            enabled: root.seen !== null && root.seen.ok
            onClicked: root.sign()
        }
    }

    BotFact {
        visible: root.signature.length > 0
        label: qsTr("Signature")
        value: root.signature
        copyable: true
    }
}
