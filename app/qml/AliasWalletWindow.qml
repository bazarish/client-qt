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
    readonly property string choice: session ? session.aliasDepositChoice : ""
    readonly property var current: {
        const chosen = root.deposits.find(deposit => deposit.id === root.choice)
        return chosen !== undefined ? chosen : (root.deposits.length > 0 ? root.deposits[0] : null)
    }
    readonly property int maxDeposits: wallet.maxDeposits !== undefined ? wallet.maxDeposits : 0
    readonly property bool depositsKnown: wallet.maxDeposits !== undefined
    readonly property bool depositsFull: deposits.length >= maxDeposits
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
    readonly property string kTrocadorPayUrl: "https://trocador.app/anonpay/?ticker_to=xmr&network_to=Mainnet"
    readonly property string kTrocadorRef: "NkGyQ90sT4"
    readonly property string kTrocadorLink: "<a href=\"trocador\">Trocador</a>"
    property int nowSecs: 0
    property string askedState: ""
    property var askedQuote: ({})
    property string quoting: ""
    property bool quoteSeen: false
    property string redeeming: ""
    property bool redeemSeen: false
    property bool storageMade: false
    readonly property bool canTake: session !== null && session.connected && session.primaryDevice
        && root.redeeming.length === 0

    // An asked op waits in the worker's queue before it runs: it is over once seen running and gone.
    function trackOps() {
        if (root.quoting.length > 0) {
            if (root.session.operationRunning("alias-quote-" + root.quoting)) {
                root.quoteSeen = true
            } else if (root.quoteSeen) {
                root.quoting = ""
                root.quoteSeen = false
            }
        }
        if (root.redeeming.length > 0) {
            if (root.session.operationRunning("alias-redeem-" + root.redeeming)) {
                root.redeemSeen = true
            } else if (root.redeemSeen) {
                root.redeeming = ""
                root.redeemSeen = false
            }
        }
    }
    Connections {
        target: root.session
        function onOperationsChanged() { root.trackOps() }
        function onAliasCodeReady(kind, code) {
            if (kind === "storage-made") {
                root.storageMade = true
            }
        }
    }
    hugsContent: true
    margins: Theme.spacing

    function tick() {
        root.nowSecs = Math.floor(Date.now() / root.kMsPerSecond)
    }
    function quoted(deposit) {
        return deposit !== null && deposit.quoteUntil !== undefined && deposit.quoteUntil > root.nowSecs
    }
    function refreshQuote() {
        const deposit = root.current
        if (!root.opened || !root.canAct || deposit === null || !deposit.known || root.quoted(deposit)) {
            return
        }
        const until = deposit.quoteUntil !== undefined ? deposit.quoteUntil : 0
        if (root.askedQuote[deposit.id] === until) {
            return
        }
        const asked = Object.assign({}, root.askedQuote)
        asked[deposit.id] = until
        root.askedQuote = asked
        root.quoting = deposit.id
        root.quoteSeen = false
        root.session.quoteAliasDeposit(deposit.id)
    }
    function countdown(until) {
        const left = Math.max(0, until - root.nowSecs)
        const seconds = left % root.kSecondsPerMinute
        return Math.floor(left / root.kSecondsPerMinute) + ":" + String(seconds).padStart(root.kClockDigits, "0")
    }
    function trocadorUrl(address) {
        return root.kTrocadorPayUrl + "&address=" + encodeURIComponent(address) + "&ref=" + root.kTrocadorRef
    }
    function moneroUri(address, xmr) {
        return "monero:" + address + (xmr.length > 0 ? "?tx_amount=" + xmr : "")
    }

    function knowCurrent() {
        const deposit = root.current
        if (!root.opened || !root.canAct || deposit === null || deposit.known || deposit.failure !== undefined
            || root.askedState === deposit.id) {
            return
        }
        root.askedState = deposit.id
        root.session.checkAliasDeposit(deposit.id)
    }

    onDepositsChanged: {
        root.knowCurrent()
        root.refreshQuote()
    }
    onCurrentChanged: root.knowCurrent()
    onAboutToShow: {
        root.askedQuote = ({})
        root.askedState = ""
        root.storageMade = false
    }
    onOpened: {
        root.tick()
        root.knowCurrent()
        root.refreshQuote()
    }

    Timer {
        interval: root.kTickMs
        repeat: true
        running: root.opened
        onTriggered: {
            root.tick()
            root.knowCurrent()
            root.refreshQuote()
        }
    }
    Timer {
        interval: root.kPollMs
        repeat: true
        running: root.opened && root.quoted(root.current)
        onTriggered: {
            if (root.canAct) {
                root.session.checkAliasDeposit(root.current.id)
            }
        }
    }

    AliasSendWindow { id: sendWindow; session: root.session }
    AliasDepositsWindow { id: depositsWindow; session: root.session; currentId: root.current ? root.current.id : "" }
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
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            ColumnLayout {
                id: head
                readonly property var deposit: root.current
                readonly property bool quoted: root.quoted(deposit)
                readonly property string xmr: quoted
                    ? root.session.aliasDepositXmr(deposit.rate, deposit.leftoverMicroUsd,
                        deposit.feeUsd, parseInt(depositUsd.text) || 0)
                    : ""
                Layout.fillWidth: true
                spacing: 8

                AliasWalletBalance {
                    id: balanceRow
                    session: root.session
                    Layout.fillWidth: true
                }
                AliasExpiredNote { session: root.session }
                AliasStorageOffer {
                    wallet: root.wallet
                    canAct: root.canAct
                    onAsked: root.session.makeAliasStorage()
                }
                Label {
                    visible: root.storageMade
                    text: qsTr("Wallet storage created")
                    color: Theme.success
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Hint {
                    text: qsTr("The wallet is paid in Monero through a deposit address")
                }
                Hint {
                    visible: root.depositsKnown && head.deposit === null
                    text: qsTr("No deposits yet")
                }
                MenuButton {
                    visible: head.deposit === null
                    Layout.fillWidth: true
                    primary: true
                    iconName: "plus"
                    text: qsTr("New deposit address")
                    enabled: root.canAct && !root.depositsFull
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
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            CopyButton { value: head.xmr }
                        }
                        Hint {
                            visible: head.xmr.length > 0 && head.deposit.feeUsd > 0
                            text: visible ? qsTr("Including a one-time %1 USD for the wallet storage").arg(head.deposit.feeUsd) : ""
                        }
                        Hint {
                            visible: head.deposit !== null && head.deposit.known && !head.quoted
                                && root.quoting !== head.deposit.id && root.askedQuote[head.deposit.id] !== undefined
                            text: qsTr("No fixed rate yet")
                        }
                        AliasBusyNote {
                            busy: !balanceRow.waiting && head.deposit !== null && head.deposit.known && !head.quoted
                                && (root.quoting === head.deposit.id || root.askedQuote[head.deposit.id] === undefined)
                            text: qsTr("Waiting for the registry's XMR/USD rate")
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
                            color: visible && parseFloat(head.deposit.credited) > 0 ? Theme.text : Theme.textDim
                        }
                        Hint {
                            visible: head.deposit !== null && head.deposit.known && parseFloat(head.deposit.taken) > 0
                            text: visible ? qsTr("Credited to the wallet: %1 USD").arg(head.deposit.taken) : ""
                        }
                        Hint {
                            visible: head.deposit !== null && head.deposit.known && head.deposit.storageUsd > 0
                            text: visible ? qsTr("%1 USD paid for the wallet storage").arg(head.deposit.storageUsd) : ""
                        }
                        RowLayout {
                            visible: head.deposit !== null && !head.deposit.known && head.deposit.failure === undefined
                            Layout.fillWidth: true
                            spacing: 8
                            Hint {
                                text: qsTr("Received:")
                                Layout.fillWidth: false
                            }
                            BeamSpinner {
                                Layout.preferredWidth: Theme.iconInline
                                Layout.preferredHeight: Theme.iconInline
                                beam: 2
                                color: Theme.textDim
                                running: parent.visible
                            }
                            Item { Layout.fillWidth: true }
                        }
                        AliasDepositState {
                            deposit: head.deposit
                            pending: false
                        }
                        Hint {
                            id: trocadorHint
                            text: qsTr("Pay with another cryptocurrency via %1").arg(root.kTrocadorLink)
                            textFormat: Text.StyledText
                            linkColor: Theme.accent
                            onLinkActivated: trocadorWarning.ask(root.trocadorUrl(head.deposit.address))
                            HoverHandler {
                                cursorShape: trocadorHint.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
                            }
                        }
                        MenuButton {
                            visible: head.deposit !== null && head.deposit.known && head.deposit.takeable > 0
                                && root.redeeming !== head.deposit.id
                            Layout.fillWidth: true
                            primary: true
                            text: visible ? qsTr("Take %1 USD into the wallet").arg(head.deposit.takeable) : ""
                            enabled: root.canTake
                            onClicked: {
                                root.redeemSeen = false
                                root.redeeming = head.deposit.id
                                root.session.redeemAliasDeposit(head.deposit.id)
                            }
                        }
                        AliasBusyNote {
                            busy: head.deposit !== null && root.redeeming === head.deposit.id
                            text: head.deposit !== null && head.deposit.feeUsd > 0
                                ? qsTr("Creating the wallet storage and taking the deposit")
                                : qsTr("Taking the deposit into the wallet")
                        }
                        Hint {
                            visible: head.deposit !== null && head.deposit.known && head.deposit.takeable > 0
                                && head.deposit.feeUsd > 0
                            text: visible ? qsTr("Less a one-time %1 USD for the wallet storage").arg(head.deposit.feeUsd) : ""
                        }
                    }
                }
                AliasBusyNote {
                    busy: root.busy && !balanceRow.waiting && root.quoting.length === 0 && root.redeeming.length === 0
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    visible: root.current !== null
                    Layout.fillWidth: true
                    spacing: 8
                    MenuButton {
                        Layout.fillWidth: true
                        iconName: "plus"
                        text: qsTr("New deposit address")
                        enabled: root.canAct && !root.depositsFull
                        onClicked: root.session.openAliasDeposit()
                    }
                    MenuButton {
                        Layout.fillWidth: true
                        iconName: "list"
                        text: qsTr("Deposits: %1").arg(root.deposits.length)
                        onClicked: depositsWindow.open()
                    }
                }
                Label {
                    visible: root.depositsKnown && root.depositsFull
                    text: qsTr("At most %1 deposits").arg(root.maxDeposits)
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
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
                    text: qsTr("Recent transfers")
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
                            MenuButton {
                                Layout.fillWidth: true
                                iconName: "qr"
                                text: qsTr("Show the code")
                                onClicked: sendWindow.showGift(giftCard.modelData.id, giftCard.modelData.usd)
                            }
                        }
                    }
                }
            }
        }
    }

    LinkWarningDialog { id: trocadorWarning }
}
