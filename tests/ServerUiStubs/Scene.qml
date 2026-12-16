// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

ApplicationWindow {
    width: 480
    height: 800
    visible: true

    QtObject {
        id: session
        objectName: "session"
        readonly property string kFingerprint: "abcdefghijklmnopqrstuvwxyz234567abcdefghijklmnopqrst"
        readonly property string kHost: "panel.b32.i2p"
        property var servers: []
        property var asked: []
        property string saved: ""
        property int seq: 0
        signal serverAnswer(string call, int status, var data, string problem)
        signal botHostUploadProgress(string call, real sent, real total)

        readonly property var service: ({url: "https://127.0.0.1:8428", up: true, version: "1", uptime: "1h",
            ramBytes: 1, ramPeakBytes: 2, latencyMs: 3, sessions: 4, destinations: 5, streams: 6,
            requestsLastMinute: 7, requestsLastHour: 8, requestsLastDay: 9})
        readonly property var router: ({version: "2.59", uptimeSeconds: 7200, v4: {status: "OK"}, v6: {status: "OK"},
            tunnels: {inbound: 1, outbound: 2, transit: 3}, traffic: {receivedBytes: 4, sentBytes: 5},
            netDb: {routers: 6}})
        readonly property var settings: ({requireApproval: true, registrationMessage: "wait",
            loginConsumer: {name: "Portal", place: ["https://p.example"], role: "Owner"},
            portalLinks: ["https://p.example"], reseeds: ["https://p.example/", "https://seed.example/"],
            portalListen: {host: "127.0.0.1", port: 8422}, logLevel: "info", facades: ["f.b32.i2p"],
            descriptor: "descriptor", listen: {host: "127.0.0.1", port: 8421}, messaging: {host: "127.0.0.1", port: 8420},
            accounts: 3, allocatedBytes: 10, diskUsedBytes: null, diskError: "no disk", defaultQuotaBytes: 104857600,
            idleDeleteDays: 180})

        function reply(target) {
            const path = target.split("?")[0]
            const fixed = {
                "/hello": {kind: "server", version: "1"},
                "/api/admin/join": {ok: true, you: kFingerprint},
                "/api/admin/invite": {link: "https://bazari.sh/#serveradmin?v=1&dest=x&key=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa&invite=y", qr: ""},
                "/api/me": {you: kFingerprint, version: "1", manageAddress: kHost},
                "/api/panel": {admins: [kFingerprint, "other"], consumer: {name: "Panel", place: [], role: "Admin"},
                    services: [{name: "core", kind: "server-core", url: "https://127.0.0.1:8428", pin: "p1"},
                        {name: "service", kind: "server-service", url: "https://127.0.0.1:8429", pin: "p2"},
                        {name: "facade-1", kind: "facade", url: "https://127.0.0.1:8430", pin: "p3"},
                        {name: "gw", kind: "gateway", url: "https://127.0.0.1:8431", pin: "p4"}],
                    listen: {host: "127.0.0.1", port: 8460}, fingerprint: kFingerprint, configPath: "/etc/x.json",
                    version: "1"},
                "/api/services": {services: [Object.assign({name: "core", kind: "server-core"}, service),
                    Object.assign({name: "facade-1", kind: "facade"}, service),
                    Object.assign({name: "gw", kind: "gateway"}, service),
                    {name: "service", kind: "server-service", up: false, error: "refused", latencyMs: 1}]},
                "/api/settings": settings,
                "/api/service-front": {applied: {name: "p.example", port: 443, tls: "selfsigned"}, pending: null, error: ""},
                "/api/users": {total: 1, users: [{user: kFingerprint, dest: "u.b32.i2p", approval: "approved",
                    quotaBytes: 104857600, registeredAt: 1700000000, banned: false, registered: true}]},
                "/api/account": {usedBytes: 1, quotaBytes: 2, devices: 1},
                "/api/facades": {facades: [{name: "facade-1", address: "f.b32.i2p", inDescriptor: true}]},
                "/api/service-router": router
            }
            if (path === "/api/service-settings") {
                return {logLevel: "info", i2pLogLevel: "none", i2pPrivacy: "max", listen: {host: "127.0.0.1", port: 1},
                    opsListen: {host: "127.0.0.1", port: 2}, messaging: {host: "127.0.0.1", port: 3},
                    serverService: target.indexOf("facade") >= 0 ? {host: "127.0.0.1", port: 4} : "http://127.0.0.1:8421",
                    address: "f.b32.i2p", i2pTunnelQuantity: 4, i2pTunnelQuantityMax: 16, fingerprint: kFingerprint,
                    version: "1", poolMax: 8, streamPool: 1, callPool: 1, watchPool: 1, torrentPool: 1,
                    callPrivacy: "minimal", link: "https://bazari.sh/#gateway?x", publicAddress: "https://gw.example"}
            }
            if (path === "/api/service-logs") {
                if (target.indexOf("after=0") < 0) {
                    return undefined
                }
                return {instance: "a", first: 1, lines: [{seq: 1, t: 1700000000000, level: "warn", text: "log line"}]}
            }
            return fixed[path]
        }
        function callServer(host, method, target, body) {
            seq += 1
            const call = String(seq)
            asked = asked.concat([method + " " + target])
            const data = reply(target)
            if (data !== undefined) {
                Qt.callLater(function() { session.serverAnswer(call, 200, data, "") })
            }
            return call
        }
        function readServerLink(link) {
            return link.indexOf("#serveradmin?") >= 0 ? {host: kHost, invite: "secret"} : {}
        }
        function saveServer(host, name, kind) { saved = host + " " + name + " " + kind }
        function forgetServer(host) {}
    }

    AddServerWindow {
        id: add
        objectName: "add"
        session: session
    }
    ServerWindow {
        id: server
        objectName: "server"
        session: session
        host: session.kHost
        name: "Mine"
    }
}
