// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property string alias: ""
    readonly property var holding: {
        const held = session ? session.aliasHoldings : []
        for (const row of held) {
            if (row.alias === root.alias) {
                return row
            }
        }
        return null
    }
    readonly property bool busy: session !== null && session.aliasBusy
    readonly property bool checking: session !== null && session.aliasWalletChecking
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice && !busy
    readonly property var wallet: session ? session.aliasWallet : ({})
    readonly property int renewPrice: session && root.alias.length > 0 ? session.aliasPriceUsd(root.alias) : 0
    readonly property string fullName: root.holding ? "!" + root.holding.alias
        + (root.holding.word.length > 0 ? "-" + root.holding.word : "") : ""
    property string renewRefusal: ""
    property string offerCode: ""
    hugsContent: true
    margins: Theme.spacing
    onClosed: {
        root.renewRefusal = ""
        root.offerCode = ""
        offerReceiving.text = ""
    }
    onHoldingChanged: {
        if (root.opened && root.holding === null) {
            root.close()
        }
    }

    Connections {
        target: root.session
        ignoreUnknownSignals: true
        function onAliasCodeReady(kind, code) {
            if (kind !== "receive" && root.opened) {
                root.offerCode = code
            }
        }
    }

    BotConfirm { id: confirm }

    component Hint: Label {
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.fullName
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            Label {
                text: root.holding ? root.holding.paidUntil : ""
                color: Theme.text
                Layout.fillWidth: true
            }
            AliasBusyNote { busy: root.checking && root.offerCode.length === 0 }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    text: qsTr("Leads to this account")
                    color: Theme.text
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Toggle {
                    checked: root.holding !== null && root.holding.resolving
                    enabled: root.canAct
                    onToggled: {
                        root.renewRefusal = ""
                        bindingNote.follow("alias-binding-" + root.alias)
                        root.session.setAliasBinding(root.alias, checked)
                    }
                }
            }
            AliasBusyNote { id: bindingNote }
            MenuButton {
                Layout.fillWidth: true
                text: qsTr("Renew for a year")
                enabled: root.canAct && !renewNote.opRunning && root.renewPrice > 0
                    && root.wallet.balanceUsd !== undefined && root.wallet.balanceUsd >= root.renewPrice
                onClicked: {
                    root.renewRefusal = root.holding.renewRefusal
                    if (root.renewRefusal.length === 0) {
                        confirm.ask(qsTr("Renew %1?").arg(root.fullName),
                            qsTr("%1 USD will be taken from the wallet").arg(root.renewPrice),
                            qsTr("Renew for a year"), false, function() {
                                renewNote.follow("alias-renew-" + root.alias)
                                root.session.renewAlias(root.alias)
                            })
                    }
                }
            }
            Label {
                visible: root.renewRefusal.length > 0
                text: root.renewRefusal
                color: Theme.danger
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            AliasBusyNote { id: renewNote }

            Hairline { Layout.topMargin: 8 }
            Label {
                text: qsTr("Give away")
                color: Theme.text
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Hint {
                text: qsTr("Ask the receiver for a receiving code and make an offer code from it")
            }
            FormField {
                id: offerReceiving
                Layout.fillWidth: true
                label: qsTr("Receiving code")
                onDisplayTextChanged: root.offerCode = ""
            }
            MenuButton {
                Layout.fillWidth: true
                danger: true
                text: qsTr("Make an offer code")
                enabled: root.canAct && offerReceiving.displayText.trim().length > 0
                onClicked: {
                    root.renewRefusal = ""
                    offerNote.follow("alias-offer-" + root.alias)
                    root.session.offerAlias(root.alias, offerReceiving.displayText)
                }
            }
            AliasCodeBox { code: root.offerCode }
            AliasBusyNote {
                id: offerNote
                busy: root.checking && root.offerCode.length > 0
            }
        }
    }
}
