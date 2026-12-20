// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    readonly property var wallet: session ? session.aliasWallet : ({})
    readonly property bool busy: session !== null && session.aliasBusy
    readonly property bool noWallet: wallet.ready === false
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice
        && !busy && !noWallet
    property string receivingCode: ""
    property string codeFor: ""
    readonly property string typed: receiveName.displayText.trim()
    readonly property string typedName: typed.toLowerCase().replace(/^!/, "").split("-")[0]
    readonly property bool nameOk: session !== null && typed.length > 0 && session.aliasProblem(typed).length === 0
    readonly property var held: session ? session.aliasHoldings : []
    signal topUpWanted()
    signal received(string alias)
    hugsContent: true
    margins: Theme.spacing

    property bool taking: false
    function holds(name) {
        return root.held.some(row => row.alias === name)
    }
    onClosed: {
        root.receivingCode = ""
        receiveName.text = ""
        acceptOffer.text = ""
    }
    onHeldChanged: {
        if (root.taking && root.holds(root.codeFor)) {
            root.taking = false
            root.close()
            root.received(root.codeFor)
            root.codeFor = ""
        }
    }

    Connections {
        target: root.session
        ignoreUnknownSignals: true
        function onAliasCodeReady(kind, code) {
            if (kind === "receive") {
                root.receivingCode = code
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Receive an alias")
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            Label {
                text: qsTr("Give the receiving code to the holder, take the alias with the offer code they return")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            ColumnLayout {
                visible: root.noWallet
                Layout.fillWidth: true
                spacing: 8
                Label {
                    text: qsTr("An alias is received into the wallet, it opens with the first deposit")
                    color: Theme.warn
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                MenuButton {
                    Layout.fillWidth: true
                    primary: true
                    iconName: "plus"
                    text: qsTr("Top up")
                    onClicked: {
                        root.close()
                        root.topUpWanted()
                    }
                }
            }
            ColumnLayout {
                visible: !root.noWallet
                Layout.fillWidth: true
                spacing: 8
                FormField {
                    id: receiveName
                    Layout.fillWidth: true
                    label: qsTr("Alias to receive")
                    inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                    onTextChanged: {
                        if (root.typedName !== root.codeFor) {
                            root.receivingCode = ""
                        }
                    }
                }
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Make a receiving code")
                    enabled: root.canAct && root.nameOk
                    onClicked: {
                        root.codeFor = root.typedName
                        root.session.makeAliasReceivingCode(receiveName.displayText)
                    }
                }
                AliasCodeBox { code: root.receivingCode }
                FormField {
                    id: acceptOffer
                    Layout.fillWidth: true
                    label: qsTr("Offer code")
                }
                MenuButton {
                    Layout.fillWidth: true
                    positive: true
                    text: qsTr("Take the alias")
                    enabled: root.canAct && root.nameOk && acceptOffer.displayText.trim().length > 0
                    onClicked: {
                        root.codeFor = root.typedName
                        root.taking = !root.holds(root.codeFor)
                        root.session.acceptAlias(receiveName.displayText, acceptOffer.displayText)
                    }
                }
            }
            AliasBusyNote { busy: root.busy }
        }
    }
}
