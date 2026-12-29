// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

ApplicationWindow {
    width: 600
    height: 700
    visible: true
    readonly property int kAliases: 500
    readonly property int kDeposits: 300
    readonly property int kQuoteSeconds: 3600
    readonly property int kMsPerSecond: 1000
    readonly property int kCodeChars: 780
    readonly property int kGiftSeconds: 63072000
    readonly property string kCodeAlphabet: "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"

    function heldRows() {
        const rows = []
        for (let i = 0; i < kAliases; ++i) {
            rows.push({ alias: "name" + i, word: i % 2 === 0 ? "" : "word", term: "until 2027-12-09",
                paidUntil: "Paid until 2027-12-09", resolving: i % 3 === 0,
                renewRefusal: i === 1 ? "An alias is paid for at most 2 years ahead" : "" })
        }
        return rows
    }
    function depositRows() {
        const rows = []
        for (let i = 0; i < kDeposits; ++i) {
            rows.push({ id: "dep" + i, address: "8" + "A".repeat(80) + i, known: i === 0, credited: "0.00",
                takeable: 0, feeUsd: 0, storageUsd: 0, leftoverMicroUsd: 0 })
        }
        rows[0].rate = 346600000
        rows[0].rateText = "346.60"
        rows[0].quoteUntil = Math.floor(Date.now() / kMsPerSecond) + kQuoteSeconds
        return rows
    }

    function codeOf(length) {
        let code = ""
        for (let i = 0; i < length; ++i) {
            code += kCodeAlphabet[(i * 37 + 11) % kCodeAlphabet.length]
        }
        return code
    }

    QtObject {
        id: session
        objectName: "session"
        property bool connected: true
        property bool primaryDevice: true
        property bool aliasBusy: false
        property string aliasNote: ""
        property var aliasHoldings: heldRows()
        property var aliasWallet: ({ balanceUsd: 90, ready: true, maxDeposits: 10, deposits: depositRows() })
        property var checked: []
        property int refreshes: 0
        property int givenUsd: 0
        property string takenCode: ""
        property string shownGift: ""
        property string returnedGift: ""
        property string removedDeposit: ""
        property string aliasDepositChoice: ""
        property string aliasStage: ""
        property bool aliasWalletChecking: false
        property var runningOps: []
        signal aliasCodeReady(string kind, string code)
        signal operationsChanged()
        function operationRunning(id) { return runningOps.indexOf(id) >= 0 }
        function setRunningOps(ids) {
            runningOps = ids
            operationsChanged()
        }
        function refreshAliasWallet() { refreshes += 1 }
        function setAliasesShown(shown) {}
        function checkAliasDeposit(id) { checked = checked.concat([id]) }
        function quoteAliasDeposit(id) {}
        function openAliasDeposit() {}
        function redeemAliasDeposit(id) {}
        function makeAliasStorage() {
            aliasWallet = Object.assign({}, aliasWallet, { balanceUsd: 0, ready: true })
            aliasCodeReady("storage-made", "")
        }
        function forgetExpiredAliasTokens() {
            aliasWallet = Object.assign({}, aliasWallet, { expiredUsd: 0 })
        }
        function aliasDepositXmr(rate, leftover, fee, usd) { return "0.028851702" }
        function aliasProblem(name) { return "" }
        function aliasPriceUsd(name) { return 5 }
        function buyAlias(name, years) {}
        property string renewed: ""
        function renewAlias(alias) { renewed = alias }
        function setAliasBinding(alias, on) {}
        function makeAliasReceivingCode(name) {}
        function offerAlias(alias, code) {}
        function acceptAlias(name, code) {
            aliasHoldings = [{ alias: name, word: "", term: "until 2027-12-09", paidUntil: "Paid until 2027-12-09",
                resolving: false, renewRefusal: "" }].concat(aliasHoldings)
        }
        function giveAliasTokens(usd) {
            givenUsd = usd
            const now = Math.floor(Date.now() / kMsPerSecond)
            aliasWallet = Object.assign({}, aliasWallet, { balanceUsd: aliasWallet.balanceUsd - usd,
                gifts: [{ id: "gift0", usd: usd, at: now, until: now + kGiftSeconds }] })
            aliasCodeReady("tokens", codeOf(kCodeChars))
        }
        function showAliasGift(id) {
            shownGift = id
            aliasCodeReady("tokens", codeOf(kCodeChars))
        }
        function returnAliasGift(id, usd) { returnedGift = id }
        function removeAliasDeposit(id) { removedDeposit = id }
        function chooseAliasDeposit(id) { aliasDepositChoice = id }
        function takeAliasTokens(code) {
            takenCode = code
            aliasCodeReady("taken", String(givenUsd))
        }
    }
    AliasesPage { objectName: "aliases"; session: session }
    Component.onCompleted: App.session = session
}
