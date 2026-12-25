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
    readonly property var logLevels: ["error", "warn", "info", "debug"]
    signal changed()
    signal openLogs(string query)
    signal connectAsked(string link)
    inset: Theme.contentInset
    spacing: 8
    ready: root.settings !== null
    settled: root.fresh

    function load() {
        root.client.open(["/api/settings"], function(got, fresh) {
            const data = got[0]
            root.settings = data
            root.fresh = fresh
            level.currentIndex = Math.max(0, root.logLevels.indexOf(data.logLevel || "info"))
            reseeds.text = (data.reseeds || []).join("\n")
            listen.endpoint = data.listen
            messaging.endpoint = data.messaging
        }, root.fresh)
    }
    function save() {
        const list = reseeds.text.split("\n").map(function(line) { return line.trim() })
            .filter(function(line) { return line.length > 0 })
        const wrong = list.filter(function(line) { return /\.b32\.i2p/i.test(line) })
        if (wrong.length > 0) {
            footer.errorText = qsTr("A reseed cannot be a .b32.i2p address: %1").arg(wrong[0])
            return
        }
        if (!listen.valid || !messaging.valid) {
            footer.errorText = qsTr("Each socket needs a port from 1 to 65535")
            return
        }
        root.client.call("PUT", "/api/settings", {
            reseeds: list, listen: listen.value(), messaging: messaging.value(), logLevel: root.logLevels[level.currentIndex]
        }, function() {
            footer.savedText = qsTr("Saved")
        }, function(problem) { footer.errorText = problem })
    }

    Component.onCompleted: root.load()

    BotSectionTitle { text: qsTr("Connecting to the server") }
    BotFact {
        label: qsTr("Descriptor")
        value: root.settings && root.settings.descriptor ? root.settings.descriptor : qsTr("not set")
        copyable: root.settings !== null && Boolean(root.settings.descriptor)
    }
    BotHint { text: qsTr("Used to connect clients") }
    RowLayout {
        visible: root.session !== null && !root.session.connected
            && root.settings !== null && Boolean(root.settings.descriptor)
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            text: qsTr("Connect this account")
            onClicked: root.connectAsked(root.settings.descriptor)
        }
    }
    Repeater {
        model: root.settings ? root.settings.facades || [] : []
        delegate: BotFact {
            required property string modelData
            required property int index
            label: index === 0 ? qsTr("Facades") : ""
            value: modelData
        }
    }
    Label { text: qsTr("Reseeds"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    TextArea {
        id: reseeds
        color: Theme.text
        placeholderTextColor: Theme.textDim
        background: Rectangle { radius: Theme.radius; color: Theme.control; border.color: Theme.controlEdge }
        Layout.fillWidth: true
        placeholderText: "https://host:port/"
        wrapMode: TextEdit.WrapAnywhere
    }
    BotHint { text: qsTr("One per line. Clients without an I2P router start from these.") }

    BotSectionTitle { text: qsTr("Server service") }
    EndpointField {
        id: listen
        Layout.fillWidth: true
        label: qsTr("API")
    }
    BotHint { text: qsTr("Facades and the messaging server connect here. Not public.") }
    EndpointField {
        id: messaging
        Layout.fillWidth: true
        label: qsTr("Messaging server")
    }
    Label { text: qsTr("Log level"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    Dropdown {
        id: level
        Layout.fillWidth: true
        model: root.logLevels
    }
    ServerPaneFooter {
        id: footer
        Layout.fillWidth: true
        session: root.session
        client: root.client
        note: qsTr("Applies now. Sockets change after a restart.")
        restartQuery: "kind=server-service"
        logsQuery: "kind=server-service"
        canSave: root.settings !== null
        onSave: root.save()
        onOpenLogs: function(query) { root.openLogs(query) }
    }
}
