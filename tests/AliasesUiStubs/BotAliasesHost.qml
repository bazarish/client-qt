// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

ApplicationWindow {
    id: host
    width: 600
    height: 900
    visible: true
    property var sent: []
    property string running: ""
    property var done: undefined
    property int quoteUntil: 0
    property int takeable: 0
    property var held: []
    property bool silent: false
    property int unanswered: 0

    function state() {
        const answer = { aliases: held, checking: false, busy: running, renewalShort: false,
            wallet: { ready: true, storageFeeUsd: 10, balanceUsd: 20, maxDeposits: 10, gifts: [],
                deposits: [{ id: "dep0", address: "8" + "A".repeat(94), known: true, credited: "0.00", takeable: takeable,
                    feeUsd: 0, leftoverMicroUsd: 0, rate: 346600000, rateText: "346.60", quoteUntil: quoteUntil }] } }
        if (done !== undefined) {
            answer.done = done
        }
        return answer
    }
    function finish(ok, error) {
        done = { action: running, ok: ok, error: error, subject: "", code: running === "offer" ? "offer-code" : "", usd: 0 }
        running = ""
        pane.refresh()
    }

    QtObject {
        id: fakeClient
        property string crumbs: "Bot server - Registry"
        property string silence: ""
        property double answeredAt: 0
        function listen(path, onDone, onFailed) {
            if (host.silent) {
                host.unanswered += 1
                return
            }
            onDone(host.state())
        }
        function call(method, path, body, onDone, onFailed) {
            if (method === "POST") {
                if (host.running.length > 0) {
                    onFailed("another alias action is running on this account")
                    return
                }
                host.sent = host.sent.concat([body.action])
                host.running = body.action
                host.done = undefined
            }
            onDone(host.state())
        }
    }
    QtObject {
        id: fakeSession
        function aliasProblem(name) { return "" }
        function aliasPriceUsd(name) { return 5 }
        function aliasDepositXmr(rate, leftover, fee, usd) { return "0.028851702" }
    }
    BotAliasesPane {
        id: pane
        objectName: "botAliases"
        anchors.fill: parent
        session: fakeSession
        client: fakeClient
    }
}
