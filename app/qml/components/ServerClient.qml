// Bazarish project (c) 2026
import QtQuick
import Bazarish

Item {
    id: root
    property var session: null
    property string host: ""
    property var place: []
    readonly property string crumbs: root.place.filter(function(name) { return name.length > 0 }).join(" - ")
    property var pending: ({})
    property var unanswered: ({})
    property double answeredAt: 0
    property string cause: ""
    property string stage: ""
    property bool routerStarting: false
    readonly property bool busy: root.any(function(entry) { return !entry.quiet })
    readonly property bool acting: root.any(function(entry) { return !entry.quiet && entry.method !== "GET" })
    readonly property string silence: {
        const targets = Object.keys(root.unanswered)
        return targets.length > 0 ? root.unanswered[targets[0]].problem : ""
    }
    readonly property int kUnauthorized: 401
    onBusyChanged: if (!root.busy) {
        root.stage = ""
        root.routerStarting = false
    }
    signal uploadProgress(string call, real sent, real total)

    function any(test) {
        const held = root.pending
        return Object.keys(held).some(function(call) { return test(held[call]) })
    }
    // What a change asks for once it is answered counts as the change still under way.
    function doing(key) {
        return root.any(function(entry) { return entry.key === key || entry.because === key })
    }
    function doingAny(method) {
        return root.any(function(entry) { return entry.method === method })
    }
    function hold(call, method, target, body, done, failed, quiet) {
        const now = root.pending
        const action = body && body.action !== undefined ? " " + body.action : ""
        now[call] = {method: method, key: method + " " + target + action, because: root.cause, done: done,
            failed: failed, quiet: quiet === true}
        root.pending = now
        return call
    }
    function call(method, target, body, done, failed) {
        return root.hold(root.session.callServer(root.host, method, target, body === undefined ? null : body),
            method, target, body, done, failed, false)
    }
    function listen(target, done, failed) {
        return root.hold(root.session.callServer(root.host, "GET", target, null), "GET", target, null, done, failed,
            true)
    }
    function download(method, target, fileUrl, done, failed, body) {
        return root.hold(root.session.downloadFromBotHost(root.host, method, target, fileUrl,
            body === undefined ? null : body), "FILE", target, null, done, failed, false)
    }
    function upload(target, fileUrl, done, failed) {
        return root.hold(root.session.uploadToBotHost(root.host, target, fileUrl), "FILE", target, null, done, failed,
            false)
    }
    function avatar(target, grab, done, failed) {
        return root.hold(root.session.avatarToBotHost(root.host, target, grab), "FILE", target, null, done, failed,
            false)
    }
    function load(targets, show) {
        const name = targets.join(" ")
        const got = []
        let left = targets.length
        let broken = false
        targets.forEach(function(target, at) {
            root.call("GET", target, undefined, function(data) {
                got[at] = data
                left -= 1
                if (left > 0 || broken) {
                    return
                }
                targets.forEach(function(kept, i) { ServerMemory.renew(root.placeOf(kept), got[i]) })
                root.answeredAt = Date.now()
                root.noteSilence(name, null)
                show(got, true)
            }, function(problem) {
                if (broken) {
                    return
                }
                broken = true
                root.noteSilence(name, {problem: problem, again: function() { root.load(targets, show) }})
            })
        })
    }
    function open(targets, show, known) {
        const kept = known ? [null] : targets.map(function(target) { return ServerMemory.recall(root.placeOf(target)) })
        if (kept.every(function(entry) { return entry !== null })) {
            root.answeredAt = Math.min.apply(null, kept.map(function(entry) { return entry.at }))
            show(kept.map(function(entry) { return entry.data }), false)
        }
        targets.forEach(function(target) { ServerMemory.expect(root.placeOf(target)) })
        root.load(targets, show)
    }
    function placeOf(target) {
        return ServerMemory.placeOf(root.session.accountId, root.host, target)
    }
    function noteSilence(name, entry) {
        const now = Object.assign({}, root.unanswered)
        if (entry === null) {
            delete now[name]
        } else {
            now[name] = entry
        }
        root.unanswered = now
    }
    function retry() {
        const waiting = root.unanswered
        root.unanswered = ({})
        Object.keys(waiting).forEach(function(name) { waiting[name].again() })
    }
    function disown() {
        const held = root.pending
        Object.keys(held).forEach(function(call) {
            held[call].done = null
            held[call].failed = null
        })
        root.unanswered = ({})
    }
    function forget() {
        root.pending = ({})
        root.unanswered = ({})
        root.answeredAt = 0
    }

    Connections {
        target: root.session
        function onServerAnswer(call, status, data, problem) {
            const waiting = root.pending[call]
            if (waiting === undefined) {
                return
            }
            delete root.pending[call]
            root.cause = waiting.because.length > 0 ? waiting.because : waiting.method !== "GET" ? waiting.key : ""
            try {
                if (problem.length > 0) {
                    if (waiting.failed) {
                        waiting.failed(status === root.kUnauthorized ? qsTr("Access denied") : problem, status)
                    }
                } else if (waiting.done) {
                    waiting.done(data)
                }
            } finally {
                root.cause = ""
                root.pending = root.pending
            }
        }
        function onServerStage(call, stage, routerStarting) {
            if (root.pending[call] !== undefined && !root.pending[call].quiet) {
                root.stage = stage
                root.routerStarting = routerStarting
            }
        }
        function onBotHostUploadProgress(call, sent, total) {
            if (root.pending[call] !== undefined) {
                root.uploadProgress(call, sent, total)
            }
        }
    }
}
