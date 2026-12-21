// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    readonly property var wallet: session ? session.aliasWallet : ({})
    readonly property int balance: wallet.balanceUsd !== undefined ? wallet.balanceUsd : 0
    readonly property bool busy: session !== null && session.aliasBusy
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice && !busy
    readonly property int sum: parseInt(sendUsd.text) || 0
    property string code: ""
    property int sentUsd: 0
    property bool asked: false
    property string giftId: ""
    hugsContent: true
    margins: Theme.spacing

    function showGift(id, usd) {
        root.open()
        root.giftId = id
        root.sentUsd = usd
        root.asked = true
        root.session.showAliasGift(id)
    }

    onAboutToShow: {
        root.code = ""
        root.giftId = ""
        root.asked = false
        sendUsd.text = ""
    }

    Connections {
        target: root.session
        ignoreUnknownSignals: true
        function onAliasCodeReady(kind, code) {
            if (kind === "tokens" && root.asked) {
                root.asked = false
                root.code = code
            }
        }
    }

    ShareLinkSheet {
        id: codeQr
        title: qsTr("Transfer code")
        note: qsTr("The code works once")
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Send from the wallet")
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            Label {
                visible: root.wallet.balanceUsd !== undefined
                text: visible ? qsTr("%1 USD").arg(root.wallet.balanceUsd) : ""
                color: Theme.text
                font.pixelSize: Theme.fontLarge
                Layout.fillWidth: true
            }
            Label {
                text: qsTr("The balance is handed over through a code. Whoever uses the code first receives it.")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            ColumnLayout {
                visible: root.code.length === 0
                Layout.fillWidth: true
                spacing: 8
                FormField {
                    id: sendUsd
                    Layout.fillWidth: true
                    label: qsTr("Sum, USD")
                    validator: IntValidator { bottom: 1; top: Math.max(1, root.balance) }
                    inputField.inputMethodHints: Qt.ImhDigitsOnly
                }
                MenuButton {
                    Layout.fillWidth: true
                    primary: true
                    iconName: "send"
                    text: qsTr("Make a code")
                    enabled: root.canAct && root.sum > 0 && root.sum <= root.balance
                    onClicked: {
                        root.asked = true
                        root.sentUsd = root.sum
                        root.session.giveAliasTokens(root.sum)
                    }
                }
            }
            ColumnLayout {
                visible: root.code.length > 0
                Layout.fillWidth: true
                spacing: 8
                Label {
                    text: qsTr("%1 USD left the wallet").arg(root.sentUsd)
                    color: Theme.text
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                AliasCodeBox { code: root.code }
                MenuButton {
                    Layout.fillWidth: true
                    iconName: "qr"
                    text: qsTr("QR code")
                    onClicked: {
                        codeQr.link = root.code
                        codeQr.open()
                    }
                }
                MenuButton {
                    visible: root.giftId.length > 0
                    Layout.fillWidth: true
                    iconName: "down"
                    text: qsTr("Return to the wallet")
                    enabled: root.canAct
                    onClicked: {
                        root.session.returnAliasGift(root.giftId, root.sentUsd)
                        root.close()
                    }
                }
            }
            AliasBusyNote { busy: root.busy }
        }
    }
}
