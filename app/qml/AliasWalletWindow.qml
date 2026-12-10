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
    readonly property var newest: deposits.length > 0 ? deposits[0] : null
    readonly property var earlier: deposits.slice(1)
    readonly property var gifts: wallet.gifts ? wallet.gifts : []
    readonly property bool busy: session !== null && session.aliasBusy
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice && !busy
    readonly property int kCopiedMs: 1500
    readonly property int kSecondsPerMinute: 60
    readonly property int kTickMs: 1000
    readonly property int kMsPerSecond: 1000
    readonly property string kDateFormat: "yyyy-MM-dd"
    readonly property int kPollMs: 30000
    readonly property int kClockDigits: 2
    readonly property string kDefaultDepositUsd: "10"
    readonly property int kMaxDepositUsd: 100000
    property int nowSecs: 0
    property var askedQuote: ({})
    property var askedState: ({})
    hugsContent: true
    margins: Theme.spacing

    function tick() {
        root.nowSecs = Math.floor(Date.now() / root.kMsPerSecond)
    }
    function quoted(deposit) {
        return deposit !== null && deposit.quoteUntil !== undefined && deposit.quoteUntil > root.nowSecs
    }
    function refreshQuote() {
        const deposit = root.newest
        if (!root.opened || !root.canAct || deposit === null || !deposit.known || root.quoted(deposit)) {
            return
        }
        const until = deposit.quoteUntil !== undefined ? deposit.quoteUntil : 0
        if (root.askedQuote[deposit.id] === until) {
            return
        }
        root.askedQuote[deposit.id] = until
        root.session.quoteAliasDeposit(deposit.id)
    }
    function askState(deposit) {
        if (root.askedState[deposit.id] === true) {
            return
        }
        root.askedState[deposit.id] = true
        root.session.checkAliasDeposit(deposit.id)
    }
    function countdown(until) {
        const left = Math.max(0, until - root.nowSecs)
        const seconds = left % root.kSecondsPerMinute
        return Math.floor(left / root.kSecondsPerMinute) + ":" + String(seconds).padStart(root.kClockDigits, "0")
    }
    function moneroUri(address, xmr) {
        return "monero:" + address + (xmr.length > 0 ? "?tx_amount=" + xmr : "")
    }

    onDepositsChanged: root.refreshQuote()
    onAboutToShow: {
        root.askedQuote = ({})
        root.askedState = ({})
    }
    onOpened: {
        root.tick()
        root.refreshQuote()
    }

    Timer {
        interval: root.kTickMs
        repeat: true
        running: root.opened
        onTriggered: {
            root.tick()
            root.refreshQuote()
        }
    }
    Timer {
        interval: root.kPollMs
        repeat: true
        running: root.opened && root.quoted(root.newest)
        onTriggered: {
            if (root.canAct) {
                root.session.checkAliasDeposit(root.newest.id)
            }
        }
    }

    AliasSendWindow { id: sendWindow; session: root.session }
    AliasTakeWindow { id: takeWindow; session: root.session }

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

    component CopyButton: IconButton {
        id: copyButton
        property string value: ""
        property bool copied: false
        iconName: copied ? "check" : "copy"
        tint: copied ? Theme.success : Theme.textDim
        Accessible.name: qsTr("Copy")
        onClicked: {
            App.copyText(copyButton.value)
            copyButton.copied = true
            copiedTimer.restart()
        }
        Timer { id: copiedTimer; interval: root.kCopiedMs; onTriggered: copyButton.copied = false }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Wallet")
            onCloseClicked: root.close()
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: contentHeight + topMargin + bottomMargin
            clip: true
            topMargin: Theme.contentInset
            bottomMargin: Theme.contentInset
            spacing: 8
            model: root.earlier
            ScrollBar.vertical: ScrollBar { }

            header: ColumnLayout {
                id: head
                readonly property var deposit: root.newest
                readonly property bool quoted: root.quoted(deposit)
                readonly property string xmr: quoted
                    ? root.session.aliasDepositXmr(deposit.rate, deposit.leftoverMicroUsd,
                        deposit.feeUsd, parseInt(depositUsd.text) || 0)
                    : ""
                x: Theme.contentInset
                width: list.width - 2 * Theme.contentInset
                spacing: 8

                Label {
                    text: root.wallet.balanceUsd !== undefined ? qsTr("%1 USD").arg(root.wallet.balanceUsd) : "..."
                    color: Theme.text
                    font.pixelSize: Theme.fontLarge
                    Layout.fillWidth: true
                }
                Hint {
                    text: qsTr("The wallet is paid in Monero through a deposit address")
                }
                Hint {
                    visible: head.deposit === null
                    text: qsTr("No deposits yet")
                }
                MenuButton {
                    visible: head.deposit === null
                    Layout.fillWidth: true
                    primary: true
                    iconName: "plus"
                    text: qsTr("New deposit address")
                    enabled: root.canAct
                    onClicked: root.session.openAliasDeposit()
                }

                Rectangle {
                    visible: head.deposit !== null
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    implicitHeight: payColumn.implicitHeight + 2 * Theme.contentInset
                    radius: 10
                    color: Theme.surface
                    border.color: Theme.controlEdge
                    ColumnLayout {
                        id: payColumn
                        anchors.fill: parent
                        anchors.margins: Theme.contentInset
                        spacing: 8
                        FormField {
                            id: depositUsd
                            Layout.fillWidth: true
                            label: qsTr("Rate calculator")
                            text: root.kDefaultDepositUsd
                            validator: IntValidator { bottom: 1; top: root.kMaxDepositUsd }
                            inputField.inputMethodHints: Qt.ImhDigitsOnly
                        }
                        RowLayout {
                            visible: head.xmr.length > 0
                            Layout.fillWidth: true
                            spacing: 4
                            Label {
                                text: qsTr("Send exactly %1 XMR to get %2 USD").arg(head.xmr).arg(parseInt(depositUsd.text) || 0)
                                color: Theme.text
                                font.weight: Font.DemiBold
                                wrapMode: Text.WrapAnywhere
                                Layout.fillWidth: true
                            }
                            CopyButton { value: head.xmr }
                        }
                        Hint {
                            visible: head.xmr.length > 0 && head.deposit.feeUsd > 0
                            text: visible ? qsTr("Including a one-time %1 USD for the wallet").arg(head.deposit.feeUsd) : ""
                        }
                        Hint {
                            visible: head.deposit !== null && head.deposit.known && !head.quoted
                            text: qsTr("No fixed rate yet")
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            MiddleElided {
                                full: head.deposit !== null ? head.deposit.address : ""
                                color: Theme.text
                                Layout.fillWidth: true
                            }
                            CopyButton { value: head.deposit !== null ? head.deposit.address : "" }
                            IconButton {
                                iconName: "qr"
                                tint: Theme.textDim
                                Accessible.name: qsTr("Deposit address")
                                onClicked: {
                                    depositQr.link = root.moneroUri(head.deposit.address, head.xmr)
                                    depositQr.open()
                                }
                            }
                        }
                        Hint {
                            visible: head.quoted
                            text: head.quoted
                                ? qsTr("1 XMR = %1 USD, fixed for %2").arg(head.deposit.rateText)
                                    .arg(root.countdown(head.deposit.quoteUntil))
                                : ""
                        }
                        Hint {
                            visible: head.deposit !== null && head.deposit.known
                            text: visible ? qsTr("Received: %1 USD").arg(head.deposit.credited) : ""
                        }
                        MenuButton {
                            visible: head.deposit !== null && head.deposit.known && head.deposit.takeable > 0
                            Layout.fillWidth: true
                            primary: true
                            text: visible ? qsTr("Take %1 USD into the wallet").arg(head.deposit.takeable) : ""
                            enabled: root.canAct
                            onClicked: root.session.redeemAliasDeposit(head.deposit.id)
                        }
                    }
                }
                AliasBusyNote { busy: root.busy }
                Label {
                    visible: root.earlier.length > 0
                    text: qsTr("Earlier deposits")
                    color: Theme.text
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                }
            }

            delegate: Item {
                id: depositRow
                required property var modelData
                width: ListView.view.width
                implicitHeight: depositCard.implicitHeight
                readonly property bool wanted: root.opened && !depositRow.modelData.known
                onWantedChanged: {
                    if (depositRow.wanted) {
                        root.askState(depositRow.modelData)
                    }
                }
                Component.onCompleted: {
                    if (depositRow.wanted) {
                        root.askState(depositRow.modelData)
                    }
                }
                Rectangle {
                    id: depositCard
                    x: Theme.contentInset
                    width: parent.width - 2 * Theme.contentInset
                    implicitHeight: rowColumn.implicitHeight + 2 * Theme.contentInset
                    radius: 10
                    color: Theme.surface
                    border.color: Theme.controlEdge
                    ColumnLayout {
                        id: rowColumn
                        anchors.fill: parent
                        anchors.margins: Theme.contentInset
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            MiddleElided {
                                full: depositRow.modelData.address
                                color: Theme.text
                                Layout.fillWidth: true
                            }
                            CopyButton { value: depositRow.modelData.address }
                        }
                        Hint {
                            text: depositRow.modelData.known
                                ? qsTr("Received: %1 USD").arg(depositRow.modelData.credited) : "..."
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
            }

            footer: ColumnLayout {
                x: Theme.contentInset
                width: list.width - 2 * Theme.contentInset
                spacing: 8
                MenuButton {
                    visible: root.newest !== null
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    iconName: "plus"
                    text: qsTr("New deposit address")
                    enabled: root.canAct
                    onClicked: root.session.openAliasDeposit()
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    MenuButton {
                        Layout.fillWidth: true
                        iconName: "send"
                        text: qsTr("Send")
                        enabled: root.canAct && root.wallet.balanceUsd > 0
                        onClicked: sendWindow.open()
                    }
                    MenuButton {
                        Layout.fillWidth: true
                        iconName: "down"
                        text: qsTr("Receive")
                        enabled: root.canAct
                        onClicked: takeWindow.open()
                    }
                }
                Label {
                    visible: root.gifts.length > 0
                    text: qsTr("Sent, not received")
                    color: Theme.text
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                }
                Repeater {
                    model: root.gifts
                    delegate: Rectangle {
                        id: giftCard
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: giftColumn.implicitHeight + 2 * Theme.contentInset
                        radius: 10
                        color: Theme.surface
                        border.color: Theme.controlEdge
                        ColumnLayout {
                            id: giftColumn
                            anchors.fill: parent
                            anchors.margins: Theme.contentInset
                            spacing: 8
                            Label {
                                text: qsTr("%1 USD, valid until %2").arg(giftCard.modelData.usd)
                                    .arg(Qt.formatDate(new Date(giftCard.modelData.until * root.kMsPerSecond),
                                        root.kDateFormat))
                                color: Theme.text
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                MenuButton {
                                    Layout.fillWidth: true
                                    iconName: "qr"
                                    text: qsTr("Show the code")
                                    onClicked: sendWindow.showGift(giftCard.modelData.id, giftCard.modelData.usd)
                                }
                                MenuButton {
                                    Layout.fillWidth: true
                                    iconName: "down"
                                    text: qsTr("Return to the wallet")
                                    enabled: root.canAct
                                    onClicked: root.session.returnAliasGift(giftCard.modelData.id, giftCard.modelData.usd)
                                }
                            }
                        }
                    }
                }
                AliasSyncNote { Layout.topMargin: 8 }
            }
        }
    }
}
