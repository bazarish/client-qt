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
    readonly property string query: "service=" + encodeURIComponent(root.name)
    readonly property var logLevels: ["error", "warn", "info", "debug"]
    readonly property var i2pLogLevels: ["none", "error", "warn", "info", "debug"]
    readonly property var privacies: ["minimal", "middle", "max"]
    readonly property var pools: [
        {key: "streamPool", label: qsTr("Streams")},
        {key: "callPool", label: qsTr("Calls")},
        {key: "watchPool", label: qsTr("Watching")},
        {key: "torrentPool", label: qsTr("Torrents")}
    ]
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
            privacy.currentIndex = Math.max(0, root.privacies.indexOf(data.i2pPrivacy || "minimal"))
            address.text = data.publicAddress || ""
        }, root.fresh)
    }
    function saveAddress() {
        front.errorText = ""
        front.savedText = ""
        root.client.call("PUT", "/api/service-settings?" + root.query, {publicAddress: address.text.trim()}, function() {
            front.savedText = qsTr("Saved")
            root.load()
        }, function(problem) { front.errorText = problem })
    }
    function save() {
        const body = {
            logLevel: root.logLevels[level.currentIndex], i2pLogLevel: root.i2pLogLevels[i2pLevel.currentIndex],
            i2pPrivacy: root.privacies[privacy.currentIndex], publicAddress: root.settings.publicAddress
        }
        for (let i = 0; i < poolFields.count; ++i) {
            const field = poolFields.itemAt(i)
            body[field.key] = parseInt(field.text || "0")
        }
        root.client.call("PUT", "/api/service-settings?" + root.query, body, function() {
            footer.savedText = qsTr("Saved. Logging applies now, the rest after a restart")
        }, function(problem) { footer.errorText = problem })
    }

    Component.onCompleted: root.load()

    ShareLinkSheet {
        id: shareSheet
        title: qsTr("Share gateway")
        note: qsTr("The link connects another device to this gateway")
        link: root.settings && root.settings.link ? root.settings.link : ""
    }

    BotSectionTitle { text: root.name }
    MenuButton {
        Layout.fillWidth: true
        iconName: "link"
        text: qsTr("Public address")
        onClicked: frontWindow.open()
    }
    ServerNotice {
        window: frontWindow
        session: root.session
        client: root.client
        owner: front
    }
    KeyboardDialog {
        id: frontWindow
        objectName: "gatewayAddress"
        padding: 0
        height: Math.min(implicitHeight, (parent ? parent.height : implicitHeight) - 2 * Theme.spacing)
        header: WindowHeader {
            title: qsTr("Public address")
            crumbs: root.client ? root.client.crumbs : ""
            busy: root.client.busy
            onCloseClicked: frontWindow.close()
        }
        contentItem: ScrollColumn {
            inset: Theme.contentInset
            spacing: 8
            BotHint { text: qsTr("The server sets up the web server and the certificate") }
            FrontForm {
                id: front
                Layout.fillWidth: true
                session: root.session
                client: root.client
                query: root.query
                active: true
                onFrontChanged: {
                    if (front.front !== null && front.front.applied !== null && !front.pending) {
                        root.load()
                    }
                }
            }
            FormField {
                id: address
                label: qsTr("Address")
                placeholder: "https://gateway.example"
                inputField.inputMethodHints: Qt.ImhUrlCharactersOnly
            }
            BotHint {
                text: qsTr("Base URL for clients. Schemes https and http; the address is a domain, IPv4 or IPv6 (in square brackets)")
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                MenuButton {
                    text: qsTr("Save")
                    working: root.client.doing("PUT /api/service-settings?" + root.query)
                    enabled: root.settings !== null && (working || !root.client.acting)
                    onClicked: root.saveAddress()
                }
            }
        }
    }
    RowLayout {
        visible: root.settings !== null && Boolean(root.settings.link)
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            iconName: "link"
            text: qsTr("Share")
            onClicked: shareSheet.open()
        }
    }
    BotHint {
        visible: root.settings !== null && Boolean(root.settings.link)
        text: qsTr("Give the link only to your users")
    }
    BotSectionTitle { text: qsTr("Tunnels") }
    Label { text: qsTr("Privacy"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    Dropdown { id: privacy; Layout.fillWidth: true; model: root.privacies }
    BotHint {
        text: root.settings ? qsTr("Tunnel length: minimal is one, max is three. Calls always use %1.")
            .arg(root.settings.callPrivacy) : ""
    }
    Label { text: qsTr("Warm pools"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 8
        rowSpacing: 6
        Repeater {
            id: poolFields
            model: root.pools
            delegate: FormField {
                required property var modelData
                readonly property string key: modelData.key
                Layout.fillWidth: true
                label: modelData.label
                text: root.settings ? String(root.settings[modelData.key]) : ""
                inputField.inputMethodHints: Qt.ImhDigitsOnly
                inputField.validator: IntValidator { bottom: 0; top: root.settings ? root.settings.poolMax : 0 }
            }
        }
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
    BotFact { label: qsTr("Version"); value: root.settings ? root.settings.version : "" }
    ServerRouterFacts {
        Layout.fillWidth: true
        session: root.session
        client: root.client
        query: root.query
    }
}
