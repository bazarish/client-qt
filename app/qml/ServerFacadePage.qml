// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ScrollColumn {
    id: root
    property var session: null
    property var client: null
    property string name: ""
    property var settings: null
    property bool fresh: false
    property alias errorText: footer.errorText
    property alias savedText: footer.savedText
    property string addressNote: ""
    readonly property string query: "service=" + encodeURIComponent(root.name)
    readonly property var logLevels: ["error", "warn", "info", "debug"]
    readonly property var i2pLogLevels: ["none", "error", "warn", "info", "debug"]
    readonly property var privacies: ["minimal", "middle", "max"]
    signal openLogs(string query)
    inset: Theme.contentInset
    spacing: 8
    ready: root.settings !== null
    settled: root.fresh

    function load() {
        root.client.open(["/api/service-settings?" + root.query], function(got, fresh) {
            const data = got[0]
            root.settings = data
            root.fresh = fresh
            level.currentIndex = Math.max(0, root.logLevels.indexOf(data.logLevel || "info"))
            i2pLevel.currentIndex = Math.max(0, root.i2pLogLevels.indexOf(data.i2pLogLevel || "none"))
            privacy.currentIndex = Math.max(0, root.privacies.indexOf(data.i2pPrivacy || "max"))
            tunnels.text = String(data.i2pTunnelQuantity)
            listen.endpoint = data.listen
            ops.endpoint = data.opsListen
            direct.endpoint = data.directListen
            messaging.endpoint = data.messaging
            serverService.endpoint = data.serverService
        }, root.fresh)
    }
    function save() {
        const sockets = [listen, ops, messaging, serverService]
        if (sockets.some(function(field) { return !field.valid }) || (!direct.empty && !direct.valid)) {
            footer.errorText = qsTr("Each socket needs a port from 1 to 65535")
            return
        }
        const body = {
            logLevel: root.logLevels[level.currentIndex], i2pLogLevel: root.i2pLogLevels[i2pLevel.currentIndex],
            i2pPrivacy: root.privacies[privacy.currentIndex], i2pTunnelQuantity: parseInt(tunnels.text || "0"),
            listen: listen.value(), opsListen: ops.value(), messaging: messaging.value(),
            serverService: serverService.value()
        }
        if (!direct.empty) {
            body.directListen = direct.value()
        }
        root.client.call("PUT", "/api/service-settings?" + root.query, body, function(answer) {
            const failed = answer.gatewayLinkErrors || []
            footer.errorText = failed.length > 0 ? qsTr("Saved, but the gateways were not linked: %1").arg(failed.join(", ")) : ""
            footer.savedText = failed.length > 0 ? "" : qsTr("Saved. Logging applies now, the rest after a restart")
        }, function(problem) { footer.errorText = problem })
    }
    function newAddress() {
        confirm.ask(qsTr("Give %1 a new address?").arg(root.name),
            qsTr("Clients with only the old address lose the server until they get the new link"),
            qsTr("New address"), true, function() {
                root.client.call("POST", "/api/facade/new-address?" + root.query, {}, function(answer) {
                    root.settings.address = answer.address
                    root.settingsChanged()
                    const lines = [answer.descriptorError ? qsTr("The descriptor was not changed: %1").arg(answer.descriptorError)
                        : qsTr("The descriptor carries the new address")]
                    answer.gateways.forEach(function(gateway) {
                        if (gateway.error) {
                            lines.push(qsTr("Gateway %1 was not reached: %2").arg(gateway.name).arg(gateway.error))
                        } else if (gateway.changed) {
                            lines.push(qsTr("Gateway %1 routes the new address directly").arg(gateway.name))
                        }
                    })
                    root.addressNote = lines.join("\n")
                }, function(problem) { root.addressNote = problem })
            })
    }

    Component.onCompleted: root.load()

    BotConfirm { id: confirm }

    BotSectionTitle { text: root.name }
    BotFact {
        label: qsTr("I2P address")
        value: root.settings ? root.settings.address : ""
        copyable: root.settings !== null
    }
    BotHint {
        visible: root.addressNote.length > 0
        text: root.addressNote
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            danger: true
            text: qsTr("New address")
            working: root.client.doing("POST /api/facade/new-address?" + root.query)
            enabled: working || !root.client.acting
            onClicked: root.newAddress()
        }
    }
    BotSectionTitle { text: qsTr("I2P") }
    Label { text: qsTr("Privacy"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    Dropdown { id: privacy; Layout.fillWidth: true; model: root.privacies }
    BotHint { text: qsTr("Tunnel length: minimal is one, max is three") }
    FormField {
        id: tunnels
        Layout.fillWidth: true
        label: root.settings ? qsTr("Tunnels, up to %1").arg(root.settings.i2pTunnelQuantityMax) : qsTr("Tunnels")
        inputField.inputMethodHints: Qt.ImhDigitsOnly
        inputField.validator: IntValidator { bottom: 1; top: root.settings ? root.settings.i2pTunnelQuantityMax : 1 }
    }
    BotSectionTitle { text: qsTr("Sockets") }
    EndpointField { id: listen; Layout.fillWidth: true; label: qsTr("API") }
    EndpointField { id: ops; Layout.fillWidth: true; label: qsTr("Operator") }
    BotHint { text: qsTr("This panel connects here. Not public.") }
    EndpointField { id: direct; Layout.fillWidth: true; label: qsTr("Direct") }
    BotHint { text: qsTr("For gateways with a route to this facade, over TLS. Empty: off.") }
    BotSectionTitle { text: qsTr("Backends") }
    EndpointField { id: messaging; Layout.fillWidth: true; label: qsTr("Messaging server") }
    EndpointField { id: serverService; Layout.fillWidth: true; label: qsTr("Server service") }
    BotSectionTitle { text: qsTr("Logs") }
    Label { text: qsTr("Log level"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    Dropdown { id: level; Layout.fillWidth: true; model: root.logLevels }
    Label { text: qsTr("I2P router log"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    Dropdown { id: i2pLevel; Layout.fillWidth: true; model: root.i2pLogLevels }
    ServerPaneFooter {
        id: footer
        Layout.fillWidth: true
        session: root.session
        client: root.client
        restartQuery: root.query
        logsQuery: root.query
        canSave: root.settings !== null
        onSave: root.save()
        onOpenLogs: function(query) { root.openLogs(query) }
    }
    BotFact { label: qsTr("Version"); value: root.settings ? root.settings.version : "" }
    ServerRouterFacts {
        Layout.fillWidth: true
        session: root.session
        client: root.client
        query: root.query
    }
}
