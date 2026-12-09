// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    readonly property var wallet: session ? session.aliasWallet : ({})
    readonly property var deposits: wallet.deposits ? wallet.deposits : []
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice
    readonly property int kCopiedMs: 1500
    readonly property int kSecondsPerMinute: 60
    readonly property int kTickMs: 1000
    readonly property int kMsPerSecond: 1000
    readonly property int kClockDigits: 2
    readonly property string kDefaultDepositUsd: "10"
    readonly property int kMaxDepositUsd: 100000
    property int nowSecs: 0
    property var askedFor: ({})
    hugsContent: true
    margins: Theme.spacing

    function tick() {
        root.nowSecs = Math.floor(Date.now() / root.kMsPerSecond)
    }
    function refreshQuotes() {
        if (!root.opened || !root.canAct) {
            return
        }
        for (const deposit of root.deposits) {
            const until = deposit.quoteUntil !== undefined ? deposit.quoteUntil : 0
            if (!deposit.known || until > root.nowSecs || root.askedFor[deposit.id] === until) {
                continue
            }
            root.askedFor[deposit.id] = until
            root.session.quoteAliasDeposit(deposit.id)
        }
    }
    function countdown(until) {
        const left = Math.max(0, until - root.nowSecs)
        const seconds = left % root.kSecondsPerMinute
        return Math.floor(left / root.kSecondsPerMinute) + ":" + String(seconds).padStart(root.kClockDigits, "0")
    }
    function moneroUri(address, xmr) {
        return "monero:" + address + (xmr.length > 0 ? "?tx_amount=" + xmr : "")
    }

    onDepositsChanged: root.refreshQuotes()
    onOpened: {
        root.askedFor = ({})
        root.tick()
        root.refreshQuotes()
    }

    Timer {
        interval: root.kTickMs
        repeat: true
        running: root.opened
        onTriggered: {
            root.tick()
            root.refreshQuotes()
        }
    }

    ShareLinkSheet {
        id: depositQr
        title: qsTr("Deposit address")
        note: qsTr("A Monero wallet reads this code")
    }

    component Hint: Label {
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Wallet")
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            Label {
                text: qsTr("%1 USD").arg(root.wallet.balanceUsd !== undefined ? root.wallet.balanceUsd : "...")
                color: Theme.text
                font.pixelSize: Theme.fontLarge
                Layout.fillWidth: true
            }
            Hint {
                text: qsTr("The wallet is paid in Monero through a deposit address")
            }
            FormField {
                id: depositUsd
                visible: root.deposits.length > 0
                Layout.fillWidth: true
                label: qsTr("USD into the wallet")
                text: root.kDefaultDepositUsd
                validator: IntValidator { bottom: 1; top: root.kMaxDepositUsd }
                inputField.inputMethodHints: Qt.ImhDigitsOnly
            }
            Repeater {
                model: root.deposits
                delegate: ColumnLayout {
                    id: depositRow
                    required property var modelData
                    property bool copied: false
                    property bool amountCopied: false
                    readonly property bool quoted: modelData.quoteUntil !== undefined
                        && modelData.quoteUntil > root.nowSecs
                    readonly property string xmr: quoted
                        ? root.session.aliasDepositXmr(modelData.rate, modelData.leftoverMicroUsd,
                            modelData.feeUsd, parseInt(depositUsd.text) || 0)
                        : ""
                    Layout.fillWidth: true
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        MiddleElided {
                            full: depositRow.modelData.address
                            color: Theme.text
                            Layout.fillWidth: true
                        }
                        IconButton {
                            iconName: depositRow.copied ? "check" : "copy"
                            tint: depositRow.copied ? Theme.success : Theme.textDim
                            Accessible.name: qsTr("Copy")
                            onClicked: {
                                App.copyText(depositRow.modelData.address)
                                depositRow.copied = true
                                addressCopied.restart()
                            }
                            Timer { id: addressCopied; interval: root.kCopiedMs; onTriggered: depositRow.copied = false }
                        }
                        IconButton {
                            iconName: "qr"
                            tint: Theme.textDim
                            onClicked: {
                                depositQr.link = root.moneroUri(depositRow.modelData.address, depositRow.xmr)
                                depositQr.open()
                            }
                        }
                    }
                    Hint {
                        visible: depositRow.modelData.known
                        text: qsTr("Received: %1 USD").arg(depositRow.modelData.credited)
                    }
                    RowLayout {
                        visible: depositRow.xmr.length > 0
                        Layout.fillWidth: true
                        spacing: 4
                        Label {
                            text: qsTr("Send exactly %1 XMR").arg(depositRow.xmr)
                            color: Theme.text
                            wrapMode: Text.WrapAnywhere
                            Layout.fillWidth: true
                        }
                        IconButton {
                            iconName: depositRow.amountCopied ? "check" : "copy"
                            tint: depositRow.amountCopied ? Theme.success : Theme.textDim
                            Accessible.name: qsTr("Copy")
                            onClicked: {
                                App.copyText(depositRow.xmr)
                                depositRow.amountCopied = true
                                amountCopiedTimer.restart()
                            }
                            Timer {
                                id: amountCopiedTimer
                                interval: root.kCopiedMs
                                onTriggered: depositRow.amountCopied = false
                            }
                        }
                    }
                    Hint {
                        visible: depositRow.xmr.length > 0 && depositRow.modelData.feeUsd > 0
                        text: qsTr("Including a one-time %1 USD for the wallet").arg(depositRow.modelData.feeUsd)
                    }
                    Hint {
                        visible: depositRow.quoted
                        text: qsTr("1 XMR = %1 USD, fixed for %2").arg(depositRow.modelData.rateText ? depositRow.modelData.rateText : "")
                            .arg(root.countdown(depositRow.modelData.quoteUntil ? depositRow.modelData.quoteUntil : 0))
                    }
                    Hint {
                        visible: depositRow.modelData.known && !depositRow.quoted
                        text: qsTr("No fixed rate yet")
                    }
                    MenuButton {
                        visible: depositRow.modelData.known && depositRow.modelData.takeable > 0
                        Layout.fillWidth: true
                        positive: true
                        text: qsTr("Take %1 USD into the wallet").arg(depositRow.modelData.takeable)
                        enabled: root.canAct
                        onClicked: root.session.redeemAliasDeposit(depositRow.modelData.id)
                    }
                }
            }
            Hint {
                visible: root.deposits.length === 0
                text: qsTr("No deposits yet")
            }
            MenuButton {
                Layout.fillWidth: true
                iconName: "plus"
                text: qsTr("New deposit address")
                enabled: root.canAct
                onClicked: root.session.openAliasDeposit()
            }
            AliasSyncNote { }
        }
    }
}
