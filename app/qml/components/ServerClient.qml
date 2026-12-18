// Bazarish project (c) 2026
import QtQuick

Item {
    id: root
    property var session: null
    property string host: ""
    property var pending: ({})
    readonly property bool busy: Object.keys(root.pending).length > 0
    readonly property int kUnauthorized: 401
    signal uploadProgress(string call, real sent, real total)

    function hold(call, done, failed) {
        const now = root.pending
        now[call] = {done: done, failed: failed}
        root.pending = now
        return call
    }
    function call(method, target, body, done, failed) {
        return root.hold(root.session.callServer(root.host, method, target, body === undefined ? null : body),
            done, failed)
    }
    function download(method, target, fileUrl, done, failed, body) {
        return root.hold(root.session.downloadFromBotHost(root.host, method, target, fileUrl,
            body === undefined ? null : body), done, failed)
    }
    function upload(target, fileUrl, done, failed) {
        return root.hold(root.session.uploadToBotHost(root.host, target, fileUrl), done, failed)
    }
    function avatar(target, grab, done, failed) {
        return root.hold(root.session.avatarToBotHost(root.host, target, grab), done, failed)
    }
    function forget() {
        root.pending = ({})
    }

    Connections {
        target: root.session
        function onServerAnswer(call, status, data, problem) {
            const waiting = root.pending[call]
            if (waiting === undefined) {
                return
            }
            const now = root.pending
            delete now[call]
            root.pending = now
            if (problem.length > 0) {
                if (waiting.failed) {
                    waiting.failed(status === root.kUnauthorized ? qsTr("Access denied") : problem, status)
                }
                return
            }
            if (waiting.done) {
                waiting.done(data)
            }
        }
        function onBotHostUploadProgress(call, sent, total) {
            if (root.pending[call] !== undefined) {
                root.uploadProgress(call, sent, total)
            }
        }
    }
}
