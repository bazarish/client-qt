// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ScrollColumn {
    id: root
    property var session: null
    property var client: null
    property var panel: null
    property var settings: null
    property bool fresh: false
    property alias errorText: footer.errorText
    property alias savedText: footer.savedText
    readonly property string query: "kind=server-core"
    readonly property var logLevels: ["error", "warn", "info", "debug"]
    readonly property var i2pLogLevels: ["none", "error", "warn", "info", "debug"]
    readonly property var privacies: ["minimal", "middle", "max"]
    signal changed()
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
            listen.endpoint = data.listen
            gateways.endpoint = data.gatewayListen
            serverService.text = data.serverService || ""
        }, root.fresh)
    }
    function save() {
        if (!listen.valid || (!gateways.empty && !gateways.valid)) {
            footer.errorText = qsTr("Each socket needs a port from 1 to 65535")
            return
        }
        const body = {
            logLevel: root.logLevels[level.currentIndex], i2pLogLevel: root.i2pLogLevels[i2pLevel.currentIndex],
            i2pPrivacy: root.privacies[privacy.currentIndex], listen: listen.value(),
            serverService: serverService.text.trim()
        }
        if (!gateways.empty) {
            body.gatewayListen = gateways.value()
        }
        root.client.call("PUT", "/api/service-settings?" + root.query, body, function(answer) {
            const failed = answer.gatewayLinkErrors || []
            footer.errorText = failed.length > 0 ? qsTr("Saved, but the gateways were not linked: %1").arg(failed.join(", ")) : ""
            footer.savedText = failed.length > 0 ? "" : qsTr("Saved. Logging applies now, the rest after a restart")
        }, function(problem) { footer.errorText = problem })
    }

    Component.onCompleted: root.load()

    BotFact { label: qsTr("Fingerprint"); value: root.settings ? root.settings.fingerprint : ""; copyable: true }
    BotFact { label: qsTr("Version"); value: root.settings ? root.settings.version : "" }
    BotSectionTitle { text: qsTr("I2P") }
    Label { text: qsTr("Privacy"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    Dropdown { id: privacy; Layout.fillWidth: true; model: root.privacies }
    BotHint { text: qsTr("Tunnel length: minimal is one, max is three") }
    BotSectionTitle { text: qsTr("Connections") }
    EndpointField { id: listen; Layout.fillWidth: true; label: qsTr("Listens on") }
    BotHint { text: qsTr("The facade and the server service connect here. Not public.") }
    EndpointField { id: gateways; Layout.fillWidth: true; label: qsTr("Gateway socket") }
    BotHint { text: qsTr("Gateways connect here without I2P. Not public.") }
    FormField {
        id: serverService
        Layout.fillWidth: true
        label: qsTr("Server service")
        placeholder: "http://127.0.0.1:8421"
    }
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
    ServerRouterFacts {
        Layout.fillWidth: true
        session: root.session
        client: root.client
        query: root.query
    }
}
