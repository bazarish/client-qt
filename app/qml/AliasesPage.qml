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
    readonly property var held: session ? session.aliasHoldings : []
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice
    readonly property int kBuyYears: 1
    readonly property int kCopiedMs: 1500
    property string receivingCode: ""
    property string offerCode: ""
    readonly property int kSecondsPerMinute: 60
    readonly property int kTickMs: 1000
    readonly property int kMsPerSecond: 1000
    readonly property int kClockDigits: 2
    readonly property string kDefaultDepositUsd: "10"
    readonly property int kMaxDepositUsd: 100000
    property int nowSecs: 0
    property var askedFor: ({})

    x: 0
    y: 0
    width: parent ? parent.width : implicitWidth
    height: parent ? parent.height : implicitHeight
    margins: 0
    background: Rectangle { color: Theme.bg }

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
        receivingCode = ""
        offerCode = ""
        root.askedFor = ({})
        root.tick()
        if (root.canAct) {
            root.session.refreshAliasWallet()
        }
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

    Connections {
        target: root.session
        ignoreUnknownSignals: true
        function onAliasCodeReady(kind, code) {
            if (kind === "receive") {
                root.receivingCode = code
            } else {
                root.offerCode = code
            }
        }
    }

    component SectionTitle: Label {
        color: Theme.text
        font.weight: Font.DemiBold
        wrapMode: Text.Wrap
        Layout.fillWidth: true
        Layout.topMargin: 8
    }

    component Hint: Label {
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }

    component CodeBox: ColumnLayout {
        id: codeBox
        property string code: ""
        property bool copied: false
        visible: code.length > 0
        Layout.fillWidth: true
        spacing: 4
        TextArea {
            Layout.fillWidth: true
            readOnly: true
            wrapMode: TextArea.WrapAnywhere
            text: codeBox.code
            selectByMouse: true
        }
        MenuButton {
            Layout.fillWidth: true
            iconName: codeBox.copied ? "check" : "copy"
            text: codeBox.copied ? qsTr("Copied") : qsTr("Copy")
            onClicked: {
                App.copyText(codeBox.code)
                codeBox.copied = true
                codeCopied.restart()
            }
            Timer { id: codeCopied; interval: root.kCopiedMs; onTriggered: codeBox.copied = false }
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Alias registry")
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
            IconButton {
                iconName: "refresh"
                tint: Theme.textDim
                enabled: root.canAct
                Accessible.name: qsTr("Check")
                onClicked: root.session.refreshAliasWallet()
            }
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            Label {
                text: qsTr("Wallet: %1 USD").arg(root.wallet.balanceUsd !== undefined ? root.wallet.balanceUsd : "...")
                color: Theme.text
                font.pixelSize: Theme.fontLarge
                Layout.fillWidth: true
            }
            Hint {
                text: qsTr("The wallet is paid in Monero through a deposit address")
            }

            SectionTitle { text: qsTr("Deposits") }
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

            Hairline { Layout.topMargin: 8 }
            SectionTitle { text: qsTr("Buy an alias") }
            FormField {
                id: buyName
                label: qsTr("Alias, with a word after a dash if wanted")
                placeholder: qsTr("name or name-word")
                inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }
            Hint {
                readonly property string problem: root.session && buyName.displayText.trim().length > 0
                    ? root.session.aliasProblem(buyName.displayText) : ""
                readonly property int price: root.session && buyName.displayText.trim().length > 0 && problem.length === 0
                    ? root.session.aliasPriceUsd(buyName.displayText) : 0
                visible: text.length > 0
                color: problem.length > 0 ? Theme.warn : Theme.textDim
                text: problem.length > 0 ? problem
                    : (price > 0 ? qsTr("%1 USD a year").arg(price) : "")
            }
            MenuButton {
                Layout.fillWidth: true
                primary: true
                text: qsTr("Buy for one year")
                enabled: root.canAct && buyName.displayText.trim().length > 0
                    && root.session.aliasProblem(buyName.displayText).length === 0
                onClicked: root.session.buyAlias(buyName.displayText, root.kBuyYears)
            }

            Hairline { Layout.topMargin: 8; visible: root.held.length > 0 }
            SectionTitle { visible: root.held.length > 0; text: qsTr("Renew") }
            Repeater {
                model: root.held
                delegate: RowLayout {
                    id: heldRow
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 8
                    Label {
                        text: "!" + heldRow.modelData.alias
                        color: Theme.text
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: heldRow.modelData.term
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                    }
                    MenuButton {
                        text: qsTr("Renew for a year")
                        enabled: root.canAct
                        onClicked: root.session.renewAlias(heldRow.modelData.alias)
                    }
                }
            }

            Hairline { Layout.topMargin: 8 }
            SectionTitle { text: qsTr("Transfer") }
            Hint {
                text: qsTr("The receiver makes a receiving code, the holder turns it into an offer code, the receiver takes the alias with it")
            }
            FormField {
                id: receiveName
                label: qsTr("Alias to receive")
                placeholder: qsTr("name or name-word")
                inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }
            MenuButton {
                Layout.fillWidth: true
                text: qsTr("Make a receiving code")
                enabled: root.canAct && receiveName.displayText.trim().length > 0
                    && root.session.aliasProblem(receiveName.displayText).length === 0
                onClicked: root.session.makeAliasReceivingCode(receiveName.displayText)
            }
            CodeBox { code: root.receivingCode }

            FormField {
                id: offerName
                label: qsTr("Own alias to give away")
                placeholder: qsTr("name")
                inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }
            FormField {
                id: offerReceiving
                label: qsTr("Receiving code")
            }
            MenuButton {
                Layout.fillWidth: true
                danger: true
                text: qsTr("Make an offer code")
                enabled: root.canAct && offerName.displayText.trim().length > 0
                    && offerReceiving.displayText.trim().length > 0
                onClicked: root.session.offerAlias(offerName.displayText.trim(), offerReceiving.displayText)
            }
            CodeBox { code: root.offerCode }

            FormField {
                id: acceptName
                label: qsTr("Alias to take")
                placeholder: qsTr("name or name-word")
                inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }
            FormField {
                id: acceptOffer
                label: qsTr("Offer code")
            }
            MenuButton {
                Layout.fillWidth: true
                positive: true
                text: qsTr("Take the alias")
                enabled: root.canAct && acceptOffer.displayText.trim().length > 0
                    && root.session.aliasProblem(acceptName.displayText).length === 0
                    && acceptName.displayText.trim().length > 0
                onClicked: root.session.acceptAlias(acceptName.displayText, acceptOffer.displayText)
            }
        }
    }
}
