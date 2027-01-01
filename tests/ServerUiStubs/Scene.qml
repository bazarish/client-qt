// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

ApplicationWindow {
    width: 480
    height: 800
    visible: true
    property string toast: ""
    property bool rightToLeft: false
    LayoutMirroring.enabled: rightToLeft
    LayoutMirroring.childrenInherit: true

    function showToast(text) { toast = text }
    function remembered() { return Object.keys(ServerMemory.answers) }
    function closeAccount(id) { App.accountClosed(id) }

    QtObject {
        id: session
        objectName: "session"
        readonly property string kFingerprint: "abcdefghijklmnopqrstuvwxyz234567abcdefghijklmnopqrst"
        readonly property string kHost: "panel.b32.i2p"
        property var servers: []
        property var asked: []
        property string saved: ""
        property int seq: 0
        property string accountId: "me"
        property bool holding: false
        property string problem: ""
        property int problemStatus: 0
        property var held: []
        property var botLines: []
        function talk(count) {
            const lines = []
            for (let i = count - 1; i >= 0; --i) {
                lines.push({messageId: "m" + i, type: "text", text: "message " + i + (i % 3 === 0 ? "\nand one more line" : ""),
                    outgoing: i % 2 === 0, sentAt: 1700000000000 + i * 60000, edited: true, status: "delivered",
                    keyboard: i % 5 === 0 ? [[{text: "The first of the buttons"}, {text: "The second of the buttons"}]] : null})
            }
            botLines = lines
        }
        property var admins: [kFingerprint, "other"]
        readonly property var botRouter: ({running: true, online: true, readyDestinations: 2, destinations: 3,
            counted: true, inboundTunnels: 4, outboundTunnels: 5, transitTunnels: 0, knownRouters: 900, floodfills: 90,
            connections: {NTCP2: 3}})
        readonly property var fronts: ({
            "https://gw.example": {name: "gw.example", port: 443, tls: "letsencrypt", cover: "stub"},
            "http://[200:1234:5678:9abc:def0:1234:5678:9abc]:8765":
                {name: "200:1234:5678:9abc:def0:1234:5678:9abc", port: 8765, tls: "none", cover: "notfound"}})
        property var listed: ({pending: false, error: "", addresses: [
            {address: "https://gw.example", check: null},
            {address: "https://192.168.1.5", check: null},
            {address: "http://[200:1234:5678:9abc:def0:1234:5678:9abc]:8765", check: null}].map(function(row) {
                return Object.assign({link: "https://bazari.sh/#gateway?v=1&url=" + row.address,
                    front: fronts[row.address] || null}, row)
            })})
        property var checks: [{state: "answers", error: ""}, {state: "stranger", error: "the gateway's card is not sealed for this link"},
            {state: "silent", error: "connection refused"}]
        function changeAddresses(body) {
            const next = Object.assign({}, listed, {addresses: listed.addresses.slice()})
            if (body.remove !== undefined) {
                next.addresses = next.addresses.filter(function(row) { return row.address !== body.remove })
            } else if (body.add !== undefined) {
                next.addresses.push({address: body.add.address || "https://" + body.add.name, link: "x", front: null, check: null})
            } else {
                next.addresses = next.addresses.map(function(row, i) {
                    return Object.assign({}, row, {check: checks[i % checks.length]})
                })
            }
            listed = next
        }
        property var front: ({applied: {name: "p.example", port: 443, tls: "selfsigned"}, pending: null, error: ""})
        signal serverAnswer(string call, int status, var data, string problem)
        signal serverStage(string call, string stage, bool routerStarting)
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
                "/api/service-front": front,
                "/api/users": {total: 1, users: [{user: kFingerprint, dest: "u.b32.i2p", approval: "approved",
                    quotaBytes: 104857600, registeredAt: 1700000000, banned: false, registered: true}]},
                "/api/account": {usedBytes: 1, quotaBytes: 2, devices: 1},
                "/api/facades": {facades: [{name: "facade-1", address: "f.b32.i2p", inDescriptor: true}]},
                "/api/service-router": router,
                "/ui/system": {memory: {residentBytes: 1, peakBytes: 2, totalBytes: 3}, transport: "embedded",
                    disk: {stateBytes: 1, freeBytes: 2, totalBytes: 3}, router: botRouter, version: "1", uptimeSeconds: 9},
                "/ui/admins": {admins: admins, you: kFingerprint},
                "/ui/accounts": [{id: "a1", name: "Registry", kind: "bot", running: true, enabled: true},
                    {id: "a2", name: "Bridge", kind: "bot", running: true, enabled: true},
                    {id: "a3", name: "Dev group", kind: "group", running: true, enabled: true}],
                "/ui/admins/other": {},
                "/ui/accounts/a1/contacts": [{fingerprint: "p1", name: "Bob"}],
                "/ui/accounts/a1/chats": [{peer: "p1", type: "text", text: "hi", outgoing: false}],
                "/ui/accounts/a1/messages": botLines,
                "/ui/accounts/a1": {id: "a1", name: "Registry", kind: "bot", running: true, enabled: true, status: "running",
                    acceptsContacts: true, history: true, statusText: "", pendingRouting: [], pendingRegistry: false,
                    fingerprint: kFingerprint, destination: "a.b32.i2p", invite: "https://bazari.sh/#invite?x"},
                "/ui/accounts/a1/avatar": "",
                "/ui/accounts/a1/storage": {fileBytes: 4096},
                "/ui/status": {listen: "127.0.0.1:1", sessions: 1, destinations: 2, streams: 3, router: router},
                "/ui/addresses": listed,
                "/api/service-addresses": listed,
                "/ui/settings": {i2pPrivacy: "max", poolMax: 8, streamPool: 1, callPool: 2, watchPool: 3, torrentPool: 4,
                    transport: "embedded", samHost: "127.0.0.1", samPort: 7656, privacy: "max", transit: false,
                    listen: "127.0.0.1:2"}
            }
            if (path === "/api/service-settings") {
                return {logLevel: "info", i2pLogLevel: "none", i2pPrivacy: "max", listen: {host: "127.0.0.1", port: 1},
                    opsListen: {host: "127.0.0.1", port: 2}, messaging: {host: "127.0.0.1", port: 3},
                    serverService: target.indexOf("facade") >= 0 ? {host: "127.0.0.1", port: 4} : "http://127.0.0.1:8421",
                    address: "f.b32.i2p", i2pTunnelQuantity: 4, i2pTunnelQuantityMax: 16, fingerprint: kFingerprint,
                    version: "1", poolMax: 8, streamPool: 1, callPool: 1, watchPool: 1, torrentPool: 1,
                    callPrivacy: "minimal"}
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
            if (method === "PUT" && target.indexOf("addresses") >= 0) {
                changeAddresses(body)
            }
            if (method === "PUT" && target.indexOf("service-front") >= 0 && body.remove) {
                front = {applied: null, pending: null, error: ""}
            }
            const data = reply(target)
            const failure = problem
            const answer = function() { session.serverAnswer(call, failure.length > 0 ? problemStatus : 200, data, failure) }
            if (holding) {
                held = held.concat([answer])
            } else if (data !== undefined || failure.length > 0) {
                Qt.callLater(answer)
            }
            return call
        }
        function release(count) {
            const now = held.slice(0, count)
            held = held.slice(count)
            now.forEach(function(answer) { answer() })
        }
        function readServerLink(link) {
            return link.indexOf("#serveradmin?") >= 0 ? {host: kHost, invite: "secret"} : {}
        }
        function saveServer(host, name, kind) { saved = host + " " + name + " " + kind }
        function forgetServer(host) {}
        function defaultSaveUrl(name) { return "" }
    }

    AddServerWindow {
        id: add
        objectName: "add"
        session: session
    }
    BotHostWindow {
        objectName: "bots"
        session: session
        host: "bots.b32.i2p"
        name: "Bot server"
    }
    GatewayWindow {
        objectName: "gateway"
        session: session
        host: "gateway.b32.i2p"
        name: "My gateway"
    }
    ServerWindow {
        id: server
        objectName: "server"
        session: session
        host: session.kHost
        name: "Mine"
    }
}
