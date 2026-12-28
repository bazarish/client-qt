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
    property var aliasState: ({aliases: [], checking: false, busy: ""})
    property string errorText: ""
    property bool known: false
    property string doneText: ""
    property var pending: null
    property var queued: null
    property bool backgroundError: false
    property string chosenDeposit: ""
    property var askedQuote: ({})
    property real lastDepositCheckMs: 0
    property int nowSecs: Math.floor(Date.now() / kMsPerSecond)
    property string receivingCode: ""
    property string tokensCode: ""
    property string tokensNote: ""
    property string tokensGift: ""
    readonly property int kPollMs: 1000
    readonly property int kIdlePollMs: 5000
    readonly property int kDepositCheckMs: 120000
    readonly property int kMsPerSecond: 1000
    readonly property int kSecondsPerMinute: 60
    readonly property int kClockDigits: 2
    readonly property int kDateChars: 10
    readonly property int kWalletTab: 3
    readonly property var kBackgroundActions: ["refresh", "deposit.quote", "deposit.check"]
    readonly property string kDefaultDepositUsd: "10"
    readonly property string kTrocadorPayUrl: "https://trocador.app/anonpay/?ticker_to=xmr&network_to=Mainnet"
    readonly property string kTrocadorRef: "NkGyQ90sT4"
    readonly property string kTrocadorName: "Trocador"
    readonly property var wallet: root.aliasState.wallet !== undefined ? root.aliasState.wallet
        : ({deposits: [], gifts: [], ready: false})
    readonly property var deposits: root.wallet.deposits
    readonly property var current: {
        const chosen = root.deposits.find(deposit => deposit.id === root.chosenDeposit)
        return chosen !== undefined ? chosen : (root.deposits.length > 0 ? root.deposits[0] : null)
    }
    readonly property bool asking: root.aliasState.busy !== "" || root.pending !== null
    readonly property bool busy: root.queued !== null
        || (root.asking && !root.inBackground(root.pending !== null ? root.pending.action : root.aliasState.busy))
    readonly property string runningLabel: root.queued !== null ? root.queued.label
        : (root.pending !== null ? root.pending.label : "")
    readonly property bool depositsFull: root.wallet.maxDeposits !== undefined
        && root.deposits.length >= root.wallet.maxDeposits

    inset: Theme.contentInset
    spacing: 8
    ready: root.wallet.balanceUsd !== undefined || root.known

    function leaveItem() {
        if (tabs.currentIndex < 0) {
            return false
        }
        tabs.currentIndex = -1
        return true
    }
    function failed(problem) {
        root.errorText = problem
    }
    function inBackground(action) {
        return root.kBackgroundActions.includes(action)
    }
    function show(data) {
        root.aliasState = data
        root.known = true
        root.settle()
        root.sendQueued()
    }
    function refresh() {
        poll.stop()
        root.client.listen(root.base + "/aliases", function(data) {
            poll.start()
            root.show(data)
            root.upkeep()
        }, function(problem) {
            poll.start()
            root.failed(problem)
        })
    }
    function check() {
        root.errorText = ""
        root.client.call("POST", root.base + "/aliases", {check: true}, root.show, root.failed)
    }
    function act(body, onDone) {
        const action = body.action !== undefined ? body.action : "point"
        if (!root.inBackground(action)) {
            root.errorText = ""
            root.doneText = ""
            root.backgroundError = false
        }
        if (root.asking) {
            root.queued = {body: body, onDone: onDone, label: root.runningText(body)}
            return
        }
        const started = {action: action, onDone: onDone, accepted: false, label: root.runningText(body)}
        root.pending = started
        root.client.call("POST", root.base + "/aliases", body, function(data) {
            started.accepted = true
            root.show(data)
        }, function(problem) {
            root.pending = null
            root.backgroundError = root.inBackground(action)
            root.failed(problem)
            root.sendQueued()
        })
    }
    function sendQueued() {
        if (root.queued === null || root.asking) {
            return
        }
        const next = root.queued
        root.queued = null
        root.act(next.body, next.onDone)
    }
    function settle() {
        const done = root.aliasState.done
        if (root.pending === null || !root.pending.accepted || root.aliasState.busy !== "" || done === undefined
                || done.action !== root.pending.action) {
            return
        }
        const finished = root.pending
        root.pending = null
        root.lastDepositCheckMs = Date.now()
        const background = root.inBackground(finished.action)
        if (!done.ok) {
            if (finished.action !== "deposit.check") {
                root.backgroundError = background
                root.errorText = done.error
            }
            return
        }
        if (background) {
            if (root.backgroundError) {
                root.errorText = ""
            }
            return
        }
        root.doneText = root.doneSaid(done)
        if (finished.onDone) {
            finished.onDone(done)
        }
    }
    function runningText(body) {
        switch (body.action) {
        case undefined: return (body.resolving ? qsTr("Pointing %1 here") : qsTr("Unpointing %1")).arg(body.alias)
        case "deposit.open": return qsTr("Opening a deposit")
        case "deposit.redeem": return qsTr("Taking the deposit into the wallet")
        case "deposit.remove": return qsTr("Deleting the deposit")
        case "buy": return qsTr("Buying %1").arg(body.subject)
        case "renew": return qsTr("Renewing %1").arg(body.subject)
        case "receive": return qsTr("Making a receiving code for %1").arg(body.subject)
        case "offer": return qsTr("Giving %1 away").arg(body.subject)
        case "accept": return qsTr("Taking %1").arg(body.subject)
        case "tokens.give": return qsTr("Sending %1 USD").arg(body.usd)
        case "tokens.take":
        case "gift.return": return qsTr("Receiving into the wallet")
        case "cell.make": return qsTr("Creating the wallet storage")
        }
        return ""
    }
    function doneSaid(done) {
        const usd = done.usd !== undefined ? done.usd : 0
        switch (done.action) {
        case "point": return qsTr("Done")
        case "deposit.open": return qsTr("Opened")
        case "deposit.redeem": return qsTr("%1 USD taken").arg(usd)
        case "deposit.remove": return qsTr("Deleted")
        case "buy": return qsTr("Bought")
        case "renew": return qsTr("Renewed")
        case "accept": return qsTr("Taken")
        case "tokens.take": return qsTr("%1 USD received").arg(usd)
            + (done.storageUsd !== undefined ? ". " + qsTr("%1 USD paid for the wallet storage").arg(done.storageUsd) : "")
        case "cell.make": return qsTr("Wallet storage created")
        case "gift.return": return usd === 0 ? qsTr("The code was already used") : qsTr("%1 USD returned").arg(usd)
        }
        return ""
    }
    function quoted(deposit) {
        return deposit !== null && deposit.quoteUntil !== undefined && deposit.quoteUntil > root.nowSecs
    }
    function upkeep() {
        root.nowSecs = Math.floor(Date.now() / root.kMsPerSecond)
        const deposit = root.current
        if (root.asking || tabs.currentIndex !== root.kWalletTab || deposit === null || !deposit.known) {
            return
        }
        if (!root.quoted(deposit)) {
            const until = deposit.quoteUntil !== undefined ? deposit.quoteUntil : 0
            if (root.askedQuote[deposit.id] !== until) {
                root.askedQuote[deposit.id] = until
                root.act({action: "deposit.quote", subject: deposit.id})
            }
            return
        }
        if (deposit.takeable === 0 && Date.now() - root.lastDepositCheckMs >= root.kDepositCheckMs) {
            root.act({action: "deposit.check", subject: deposit.id})
        }
    }
    function fullName(alias) {
        return alias.alias + (alias.word.length > 0 ? "-" + alias.word : "")
    }
    function dateText(seconds) {
        return new Date(seconds * root.kMsPerSecond).toISOString().slice(0, root.kDateChars)
    }
    function stateText(alias) {
        const until = qsTr("%1 USD/year").arg(alias.priceUsd) + ", "
            + qsTr("until %1").arg(root.dateText(alias.notAfter))
        if (!alias.resolving) {
            return until + ", " + qsTr("answers nobody")
        }
        return until + ", " + (alias.live ? qsTr("leads here") : qsTr("pointing it here..."))
    }
    function countdown(until) {
        const left = Math.max(0, until - root.nowSecs)
        return Math.floor(left / root.kSecondsPerMinute) + ":"
            + String(left % root.kSecondsPerMinute).padStart(root.kClockDigits, "0")
    }
    function moneroUri(address, xmr) {
        return "monero:" + address + (xmr.length > 0 ? "?tx_amount=" + xmr : "")
    }
    function showQr(title, text) {
        qrSheet.title = title
        qrSheet.link = text
        qrSheet.open()
    }

    onClientChanged: if (root.client) {
        root.client.call("GET", root.base + "/aliases", undefined, function(data) {
            poll.start()
            root.show(data)
            if (data.busy === "") {
                root.act({action: "refresh"})
            }
        }, function(problem) {
            poll.start()
            root.failed(problem)
        })
    }

    Timer {
        id: poll
        interval: root.asking || root.aliasState.checking === true ? root.kPollMs : root.kIdlePollMs
        onTriggered: root.refresh()
    }

    KeyboardDialog {
        id: options
        objectName: "aliasOptions"
        property string alias: ""
        property string offerCode: ""
        readonly property var holding: root.aliasState.aliases.find(entry => entry.alias === options.alias) || null
        function show(alias) {
            options.alias = alias
            options.open()
        }
        padding: 0
        height: Math.min(implicitHeight, (parent ? parent.height : implicitHeight) - 2 * Theme.spacing)
        onHoldingChanged: {
            if (options.opened && options.holding === null) {
                options.close()
            }
        }
        onClosed: {
            options.offerCode = ""
            offerReceiving.text = ""
        }
        header: WindowHeader {
            title: options.holding !== null ? App.aliasSigil + root.fullName(options.holding) : ""
            crumbs: root.client ? root.client.crumbs : ""
            onCloseClicked: options.close()
        }
        contentItem: ScrollColumn {
            inset: Theme.contentInset
            spacing: 8
            coveredBelow: notice.covered
            Label {
                Layout.fillWidth: true
                text: options.holding !== null ? root.stateText(options.holding) : ""
                color: Theme.text
                wrapMode: Text.Wrap
            }
            MenuButton {
                Layout.fillWidth: true
                text: qsTr("Renew for a year")
                enabled: !root.busy && options.holding !== null && root.wallet.balanceUsd !== undefined
                    && root.wallet.balanceUsd >= options.holding.priceUsd
                onClicked: confirm.ask(qsTr("Renew %1?").arg(App.aliasSigil + root.fullName(options.holding)),
                    qsTr("%1 USD will be taken from the wallet").arg(options.holding.priceUsd),
                    qsTr("Renew for a year"), false,
                    function() { root.act({action: "renew", subject: options.alias}) })
            }
            BotHint {
                visible: text.length > 0
                text: root.busy ? root.runningLabel : root.doneText
            }
            Hairline { Layout.topMargin: Theme.spacing }
            BotSectionTitle { text: qsTr("Give away") }
            BotHint { text: qsTr("Ask the receiver for a receiving code and make an offer code from it") }
            FormField {
                id: offerReceiving
                Layout.fillWidth: true
                label: qsTr("Receiving code")
                inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                onDisplayTextChanged: options.offerCode = ""
            }
            MenuButton {
                Layout.fillWidth: true
                danger: true
                text: qsTr("Make an offer code")
                enabled: !root.busy && offerReceiving.displayText.trim().length > 0
                onClicked: root.act({action: "offer", subject: options.alias, code: offerReceiving.displayText.trim()},
                    function(done) { options.offerCode = done.code })
            }
            AliasCodeBox { code: options.offerCode }
        }
    }
    ServerNotice {
        id: notice
        window: options
        session: root.session
        client: root.client
        owner: root
    }
    ShareLinkSheet { id: qrSheet }
    LinkWarningDialog { id: trocadorWarning }

    RowLayout {
        Layout.fillWidth: true
        visible: root.wallet.balanceUsd !== undefined
        spacing: 8
        Label {
            text: root.wallet.balanceUsd !== undefined ? qsTr("Balance: %1 USD").arg(root.wallet.balanceUsd) : ""
            color: Theme.text
            font.pixelSize: Theme.fontLarge
        }
        BeamSpinner {
            Layout.preferredWidth: Theme.iconInline
            Layout.preferredHeight: Theme.iconInline
            beam: 2
            color: Theme.textDim
            visible: root.asking || root.queued !== null
            running: visible
        }
        Label {
            Layout.fillWidth: true
            text: root.runningLabel
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
    }
    BotHint {
        visible: root.aliasState.renewalShort === true
        text: qsTr("The wallet does not cover the next renewal")
    }
    BotHint {
        visible: !root.busy && root.doneText.length > 0
        text: root.doneText
    }

    AliasStorageOffer {
        wallet: root.wallet
        canAct: !root.busy
        onAsked: root.act({action: "cell.make"})
    }

    Item {
        id: tabs
        property int currentIndex: -1
        visible: false
    }
    Repeater {
        model: [qsTr("My aliases"), qsTr("Buy an alias"), qsTr("Receive an alias"), qsTr("Wallet"),
            qsTr("Send from the wallet")]
        delegate: MenuButton {
            required property int index
            required property string modelData
            visible: tabs.currentIndex < 0
            Layout.fillWidth: true
            Layout.topMargin: index === 0 ? Theme.spacing : 0
            text: modelData
            onClicked: tabs.currentIndex = index
        }
    }

    ColumnLayout {
        visible: tabs.currentIndex === 0
        Layout.fillWidth: true
        spacing: 8

        BotHint {
            visible: root.aliasState.aliases.length === 0
            text: qsTr("No aliases yet")
        }
        Repeater {
            model: root.aliasState.aliases
            delegate: ListBlock {
                id: aliasRow
                required property var modelData
                spacing: 8
                Label {
                    Layout.fillWidth: true
                    text: App.aliasSigil + root.fullName(aliasRow.modelData)
                    color: Theme.text
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: root.stateText(aliasRow.modelData)
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        text: aliasRow.modelData.resolving ? qsTr("Point nowhere") : qsTr("Point here")
                        enabled: !root.busy
                        onClicked: root.act({alias: aliasRow.modelData.alias, resolving: !aliasRow.modelData.resolving})
                    }
                    IconButton {
                        iconName: "gear"
                        Accessible.name: qsTr("Settings")
                        onClicked: options.show(aliasRow.modelData.alias)
                    }
                }
            }
        }
        BotHint {
            visible: root.aliasState.checked !== undefined && root.aliasState.checked !== null
                && !(root.aliasState.checked.ok && root.aliasState.aliases.length === 0)
            text: visible ? root.aliasState.checked.note : ""
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                text: qsTr("Check aliases")
                working: root.aliasState.checking === true
                onClicked: root.check()
            }
        }
    }

    ColumnLayout {
        visible: tabs.currentIndex === 1
        Layout.fillWidth: true
        spacing: 8
        readonly property string typed: buyName.displayText.trim()
        readonly property string problem: root.session && typed.length > 0 ? root.session.aliasProblem(typed) : ""
        readonly property int price: root.session && typed.length > 0 && problem.length === 0
            ? root.session.aliasPriceUsd(typed) : 0

        FormField {
            id: buyName
            Layout.fillWidth: true
            label: qsTr("Alias, with a word after a dash if wanted")
            placeholder: qsTr("name or name-word")
            inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        Label {
            visible: text.length > 0
            color: parent.problem.length > 0 ? Theme.warn : Theme.textDim
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            text: parent.problem.length > 0 ? parent.problem
                : (parent.price > 0 ? qsTr("%1 USD a year").arg(parent.price) : "")
        }
        MenuButton {
            Layout.fillWidth: true
            primary: true
            text: qsTr("Buy for one year")
            enabled: !root.busy && parent.price > 0 && root.wallet.balanceUsd !== undefined
                && root.wallet.balanceUsd >= parent.price
            onClicked: root.act({action: "buy", subject: parent.typed}, function() { buyName.text = "" })
        }
    }

    ColumnLayout {
        visible: tabs.currentIndex === 2
        Layout.fillWidth: true
        spacing: 8
        readonly property string typed: receiveName.displayText.trim()
        readonly property bool nameOk: root.session !== null && typed.length > 0
            && root.session.aliasProblem(typed).length === 0

        BotHint { text: qsTr("Give the receiving code to the holder, take the alias with the offer code they return") }
        FormField {
            id: receiveName
            Layout.fillWidth: true
            label: qsTr("Alias to receive")
            inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        MenuButton {
            Layout.fillWidth: true
            text: qsTr("Make a receiving code")
            enabled: !root.busy && parent.nameOk
            onClicked: root.act({action: "receive", subject: parent.typed},
                function(done) { root.receivingCode = done.code })
        }
        AliasCodeBox { code: root.receivingCode }
        FormField {
            id: acceptOffer
            Layout.fillWidth: true
            label: qsTr("Offer code")
            inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        MenuButton {
            Layout.fillWidth: true
            primary: true
            text: qsTr("Take the alias")
            enabled: !root.busy && parent.nameOk && acceptOffer.displayText.trim().length > 0
            onClicked: root.act({action: "accept", subject: parent.typed, code: acceptOffer.displayText.trim()},
                function() {
                    acceptOffer.text = ""
                    root.receivingCode = ""
                })
        }
    }

    ColumnLayout {
        id: depositPane
        visible: tabs.currentIndex === root.kWalletTab
        Layout.fillWidth: true
        spacing: 8
        readonly property var deposit: root.current
        readonly property bool quoted: root.quoted(deposit)
        readonly property string xmr: quoted && root.session
            ? root.session.aliasDepositXmr(deposit.rate, deposit.leftoverMicroUsd, deposit.feeUsd,
                parseInt(depositUsd.text) || 0)
            : ""

        BotHint { text: qsTr("The wallet is paid in Monero through a deposit address") }
        BotHint {
            visible: depositPane.deposit === null
            text: qsTr("No deposits yet")
        }
        ColumnLayout {
            visible: depositPane.deposit !== null
            Layout.fillWidth: true
            spacing: 8
            BotSectionTitle { text: qsTr("Deposit address") }
            MiddleElided {
                full: depositPane.deposit !== null ? depositPane.deposit.address : ""
                color: Theme.text
                Layout.fillWidth: true
            }
            ButtonRow {
                Layout.fillWidth: true
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Copy")
                    onClicked: App.copyText(depositPane.deposit.address)
                }
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("QR code")
                    onClicked: root.showQr(qsTr("Deposit address"),
                        root.moneroUri(depositPane.deposit.address, depositPane.xmr))
                }
            }
            BotHint {
                visible: depositPane.deposit !== null && depositPane.deposit.known
                text: visible ? qsTr("Received: %1 USD").arg(depositPane.deposit.credited) : ""
            }
            BotHint {
                visible: depositPane.deposit !== null && depositPane.deposit.failure !== undefined
                text: visible ? depositPane.deposit.failure : ""
            }
            BotHint {
                visible: depositPane.deposit !== null && depositPane.deposit.known
                text: depositPane.quoted
                    ? qsTr("1 XMR = %1 USD, fixed for %2").arg(depositPane.deposit.rateText)
                        .arg(root.countdown(depositPane.deposit.quoteUntil))
                    : qsTr("Waiting for the registry's XMR/USD rate")
            }
            FormField {
                id: depositUsd
                Layout.fillWidth: true
                label: qsTr("Rate calculator")
                text: root.kDefaultDepositUsd
                inputField.inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 1 }
            }
            BotHint {
                visible: depositPane.xmr.length > 0
                text: qsTr("Send exactly %1 XMR to get %2 USD").arg(depositPane.xmr).arg(parseInt(depositUsd.text) || 0)
            }
            BotHint {
                visible: depositPane.xmr.length > 0 && depositPane.deposit.feeUsd > 0
                text: visible ? qsTr("Including a one-time %1 USD for the wallet storage").arg(depositPane.deposit.feeUsd) : ""
            }
            ButtonRow {
                Layout.fillWidth: true
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Pay with another cryptocurrency via %1").arg(root.kTrocadorName)
                    onClicked: trocadorWarning.ask(root.kTrocadorPayUrl + "&address="
                        + encodeURIComponent(depositPane.deposit.address) + "&ref=" + root.kTrocadorRef)
                }
            }
            MenuButton {
                visible: depositPane.deposit !== null && depositPane.deposit.known && depositPane.deposit.takeable > 0
                Layout.fillWidth: true
                primary: true
                text: visible ? qsTr("Take %1 USD into the wallet").arg(depositPane.deposit.takeable) : ""
                enabled: !root.busy
                onClicked: root.act({action: "deposit.redeem", subject: depositPane.deposit.id})
            }
            BotHint {
                visible: depositPane.deposit !== null && depositPane.deposit.known && depositPane.deposit.takeable > 0
                    && depositPane.deposit.feeUsd > 0
                text: visible ? qsTr("Less a one-time %1 USD for the wallet storage").arg(depositPane.deposit.feeUsd) : ""
            }
        }
        BotSectionTitle {
            visible: root.deposits.length > 1
            text: qsTr("Deposits: %1").arg(root.deposits.length)
        }
        Repeater {
            model: root.deposits.length > 1 ? root.deposits : []
            delegate: ListBlock {
                id: depositRow
                required property var modelData
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    MiddleElided {
                        full: depositRow.modelData.address
                        color: depositRow.modelData.id === (root.current ? root.current.id : "") ? Theme.text : Theme.textDim
                        Layout.fillWidth: true
                    }
                    MenuButton {
                        visible: depositRow.modelData.id !== (root.current ? root.current.id : "")
                        text: qsTr("Select")
                        onClicked: root.chosenDeposit = depositRow.modelData.id
                    }
                    IconButton {
                        iconName: "trash"
                        Accessible.name: qsTr("Delete")
                        enabled: !root.busy
                        onClicked: confirm.ask(qsTr("Delete the deposit?"),
                            qsTr("Payments to this address will no longer show in the wallet."), qsTr("Delete"), true,
                            function() { root.act({action: "deposit.remove", subject: depositRow.modelData.id}) })
                    }
                }
            }
        }
        BotHint {
            visible: root.depositsFull
            text: qsTr("At most %1 deposits").arg(root.wallet.maxDeposits)
        }
        MenuButton {
            Layout.fillWidth: true
            text: qsTr("New deposit address")
            enabled: !root.busy && !root.depositsFull
            onClicked: root.act({action: "deposit.open"}, function() { root.chosenDeposit = "" })
        }
    }

    ColumnLayout {
        visible: tabs.currentIndex === 4
        Layout.fillWidth: true
        spacing: 8

        BotHint { text: qsTr("The balance is handed over through a code. Whoever uses the code first receives it.") }
        FormField {
            id: sendSum
            Layout.fillWidth: true
            label: qsTr("Sum, USD")
            inputField.inputMethodHints: Qt.ImhDigitsOnly
            validator: IntValidator { bottom: 1 }
        }
        MenuButton {
            Layout.fillWidth: true
            primary: true
            text: qsTr("Make a code")
            enabled: !root.busy && (parseInt(sendSum.text) || 0) > 0
            onClicked: root.act({action: "tokens.give", usd: parseInt(sendSum.text)}, function(done) {
                sendSum.text = ""
                root.tokensNote = qsTr("%1 USD left the wallet").arg(done.usd)
                root.tokensGift = ""
                root.tokensCode = done.code
            })
        }
        BotHint {
            visible: root.tokensCode.length > 0
            text: root.tokensNote
        }
        AliasCodeBox { code: root.tokensCode }
        MenuButton {
            visible: root.tokensCode.length > 0
            Layout.fillWidth: true
            text: qsTr("QR code")
            onClicked: root.showQr(qsTr("Transfer code"), root.tokensCode)
        }
        MenuButton {
            visible: root.tokensCode.length > 0 && root.tokensGift.length > 0
            Layout.fillWidth: true
            text: qsTr("Return to the wallet")
            enabled: !root.busy
            onClicked: root.act({action: "gift.return", subject: root.tokensGift}, function() {
                root.tokensCode = ""
                root.tokensGift = ""
            })
        }

        BotSectionTitle { text: qsTr("Receive into the wallet") }
        FormField {
            id: takeCode
            Layout.fillWidth: true
            label: qsTr("Transfer code")
            inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        BotHint {
            visible: root.wallet.ready === false && root.wallet.storageFeeUsd !== undefined
            text: visible ? qsTr("A transfer above %1 USD pays %1 USD once for the wallet storage, which syncs the wallet between devices").arg(root.wallet.storageFeeUsd) : ""
        }
        MenuButton {
            Layout.fillWidth: true
            text: qsTr("Receive")
            enabled: !root.busy && takeCode.displayText.trim().length > 0
            onClicked: root.act({action: "tokens.take", code: takeCode.displayText.trim()}, function() { takeCode.text = "" })
        }

        BotSectionTitle {
            visible: root.wallet.gifts.length > 0
            text: qsTr("Recent transfers")
        }
        Repeater {
            model: root.wallet.gifts
            delegate: ListBlock {
                id: giftRow
                required property var modelData
                spacing: 8
                Label {
                    Layout.fillWidth: true
                    text: qsTr("%1 USD, valid until %2").arg(giftRow.modelData.usd).arg(root.dateText(giftRow.modelData.until))
                    color: Theme.text
                    wrapMode: Text.Wrap
                }
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Show the code")
                    enabled: !root.busy
                    onClicked: root.act({action: "gift.code", subject: giftRow.modelData.id}, function(done) {
                        root.tokensNote = qsTr("The code works once")
                        root.tokensGift = giftRow.modelData.id
                        root.tokensCode = done.code
                    })
                }
            }
        }
    }

    BotConfirm { id: confirm }
}
