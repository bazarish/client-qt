// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property string host: ""
    property string name: ""
    property var status: null
    property var front: null
    property var settings: null
    property bool editingFront: false
    property bool fresh: false
    readonly property var kTargets: ["/ui/status", "/ui/front", "/ui/settings"]
    property string errorText: ""
    property string savedText: ""
    property bool useAsked: false
    readonly property bool reached: root.status !== null && root.front !== null && root.settings !== null
    readonly property bool linked: root.status === null || root.status.link.length > 0
    readonly property bool frontPending: root.front !== null && root.front.pending !== null
    readonly property bool frontSet: root.front !== null && root.front.applied !== null
    readonly property bool wizard: root.reached && (root.editingFront || (!root.frontSet && !root.frontPending))
    readonly property int kRefreshMs: 30000
    readonly property int kFrontPollMs: 3000
    readonly property int kDefaultPort: 443
    readonly property int kPlainPort: 80
    readonly property var tlsKinds: [
        {value: "selfsigned", label: qsTr("Self-signed"),
            hint: qsTr("Works with an IP address")},
        {value: "letsencrypt", label: qsTr("Let's Encrypt"),
            hint: qsTr("Needs a domain pointing to the server and port 80 open")},
        {value: "none", label: qsTr("No TLS"),
            hint: qsTr("For private networks and overlays such as Yggdrasil")}
    ]
    readonly property var covers: [
        {value: "stub", label: qsTr("Placeholder page")},
        {value: "proxy", label: qsTr("Another site")},
        {value: "notfound", label: qsTr("Not found")}
    ]
    readonly property var privacies: ["minimal", "middle", "max"]
    readonly property var pools: [
        {key: "streamPool", label: qsTr("Streams")},
        {key: "callPool", label: qsTr("Calls")},
        {key: "watchPool", label: qsTr("Watching")},
        {key: "torrentPool", label: qsTr("Torrents")}
    ]

    function failed(problem) {
        root.errorText = problem
    }
    function frontUrl(spec) {
        const plain = spec.tls === "none"
        const host = spec.name.indexOf(":") >= 0 ? "[" + spec.name + "]" : spec.name
        const standard = plain ? root.kPlainPort : root.kDefaultPort
        return (plain ? "http://" : "https://") + host + (spec.port === standard ? "" : ":" + spec.port)
    }

    function indexOf(list, value) {
        for (let i = 0; i < list.length; ++i) {
            if (list[i].value === value) {
                return i
            }
        }
        return 0
    }
    function refresh() {
        if (!root.opened) {
            return
        }
        client.load(root.kTargets, root.show)
    }
    function show(got, fresh) {
        root.status = got[0]
        root.front = got[1]
        if (!root.fresh) {
            root.settings = got[2]
        }
        root.fresh = root.fresh || fresh
    }
    function fillWizard() {
        const shown = root.front.pending || root.front.applied
            || {name: "", port: root.kDefaultPort, tls: "selfsigned", cover: "stub", proxyTo: ""}
        frontName.text = shown.name
        frontPort.text = String(shown.port)
        frontTls.currentIndex = root.indexOf(root.tlsKinds, shown.tls)
        frontCover.currentIndex = root.indexOf(root.covers, shown.cover)
        frontProxy.text = shown.proxyTo || ""
    }
    function applyFront() {
        const asked = {
            name: frontName.text.trim(),
            port: parseInt(frontPort.text || "0"),
            tls: root.tlsKinds[frontTls.currentIndex].value,
            cover: root.covers[frontCover.currentIndex].value
        }
        if (asked.cover === "proxy") {
            asked.proxyTo = frontProxy.text.trim()
        }
        root.errorText = ""
        client.call("PUT", "/ui/front", asked, function(data) {
            root.front = data
            root.editingFront = false
            root.refresh()
        }, root.failed)
    }
    function saveSettings() {
        const body = {i2pPrivacy: root.privacies[privacyChoice.currentIndex]}
        for (let i = 0; i < poolFields.count; ++i) {
            const field = poolFields.itemAt(i)
            body[field.key] = parseInt(field.text || "0")
        }
        root.savedText = ""
        client.call("PUT", "/ui/settings", body, function(data) {
            root.settings = data
            root.savedText = qsTr("Saved, applied after a restart")
        }, root.failed)
    }
    function restart() {
        confirm.ask(qsTr("Restart the gateway?"), qsTr("Devices using it reconnect"), qsTr("Restart"), false,
            function() {
                client.call("POST", "/ui/restart", {}, function() {
                    root.savedText = qsTr("Restarting...")
                }, root.failed)
            })
    }

    onAboutToShow: {
        if (root.returning) {
            return
        }
        root.status = null
        root.front = null
        root.settings = null
        root.editingFront = false
        root.fresh = false
        root.errorText = ""
        root.savedText = ""
        client.forget()
        client.open(root.kTargets, root.show)
    }
    onOpened: if (root.returning) { root.refresh() }
    onWizardChanged: {
        if (root.wizard) {
            root.fillWizard()
        }
    }

    Timer {
        interval: root.frontPending ? root.kFrontPollMs : root.kRefreshMs
        repeat: true
        running: root.opened
        onTriggered: if (!client.busy) { root.refresh() }
    }

    Connections {
        target: I2p
        function onGatewaySaved() {
            if (root.useAsked) {
                root.useAsked = false
                I2p.useGateway(true)
            }
        }
        function onGatewayRefused(reason) {
            if (root.useAsked) {
                root.useAsked = false
                root.errorText = reason
            }
        }
    }

    ServerClient {
        id: client
        session: root.session
        host: root.host
    }

    ServerNotice {
        id: notice
        window: root
        session: root.session
        client: client
        owner: root
    }

    BotConfirm { id: confirm }
    BotAskText { id: askText }

    ShareLinkSheet {
        id: shareSheet
        title: qsTr("Share gateway")
        note: qsTr("The link connects another device to this gateway")
        link: root.status ? root.status.link : ""
    }

    ContextMenu {
        id: hostMenu
        ContextMenuItem {
            text: qsTr("Rename")
            iconName: "edit"
            onTriggered: askText.ask(qsTr("Rename the server"), qsTr("Server name"), root.name, qsTr("Save"),
                function(name) {
                    root.session.saveServer(root.host, name, "gateway")
                    root.name = name
                })
        }
        ContextMenuItem {
            text: qsTr("Restart")
            iconName: "refresh"
            enabled: root.reached
            onTriggered: root.restart()
        }
        ContextMenuItem {
            text: qsTr("Remove from the list")
            iconName: "trash"
            danger: true
            onTriggered: confirm.ask(qsTr("Remove the server from the list?"),
                qsTr("The server keeps running, and this account's rights on it do not change"), qsTr("Remove"), true,
                function() {
                    root.session.forgetServer(root.host)
                    root.close()
                })
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.name
            busy: client.busy
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
            IconButton {
                id: moreButton
                iconName: "more"
                Accessible.name: qsTr("Actions")
                onClicked: hostMenu.popup(moreButton, 0, moreButton.height)
            }
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8
            coveredBelow: notice.covered

            ColumnLayout {
                visible: root.wizard
                Layout.fillWidth: true
                spacing: 10

                BotSectionTitle { text: qsTr("Address for devices") }
                BotHint {
                    text: qsTr("Devices connect to the gateway at this address")
                }
                FormField {
                    id: frontName
                    Layout.fillWidth: true
                    label: qsTr("Domain or IP address")
                }
                FormField {
                    id: frontPort
                    Layout.preferredWidth: 120
                    label: qsTr("Port")
                    inputField.inputMethodHints: Qt.ImhDigitsOnly
                    inputField.validator: IntValidator { bottom: 1; top: 65535 }
                }
                Label { text: qsTr("Certificate"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Dropdown {
                    id: frontTls
                    Layout.fillWidth: true
                    model: root.tlsKinds.map(function(entry) { return entry.label })
                    onActivated: function(index) {
                        const plain = root.tlsKinds[index].value === "none"
                        const from = plain ? root.kDefaultPort : root.kPlainPort
                        if (parseInt(frontPort.text || "0") === from) {
                            frontPort.text = String(plain ? root.kPlainPort : root.kDefaultPort)
                        }
                    }
                }
                BotHint { text: root.tlsKinds[frontTls.currentIndex].hint }
                Label { text: qsTr("For other visitors"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Dropdown {
                    id: frontCover
                    Layout.fillWidth: true
                    model: root.covers.map(function(entry) { return entry.label })
                }
                FormField {
                    id: frontProxy
                    visible: frontCover.currentIndex === 1
                    Layout.fillWidth: true
                    label: qsTr("Site to show")
                    placeholder: "https://example.com/"
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        visible: root.editingFront
                        text: qsTr("Cancel")
                        onClicked: root.editingFront = false
                    }
                    MenuButton {
                        primary: true
                        text: qsTr("Apply")
                        working: client.doing("PUT /ui/front")
                        enabled: root.fresh && frontName.displayText.trim().length > 0
                            && parseInt(frontPort.displayText || "0") > 0
                        onClicked: root.applyFront()
                    }
                }
            }

            ColumnLayout {
                visible: !root.wizard
                Layout.fillWidth: true
                spacing: 8

                RowLayout {
                    visible: root.frontPending
                    Layout.fillWidth: true
                    spacing: 8
                    BeamSpinner {
                        Layout.preferredWidth: Theme.iconInline
                        Layout.preferredHeight: Theme.iconInline
                        beam: 2
                        color: Theme.textDim
                        running: root.frontPending
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Applying...")
                        color: Theme.textDim
                        wrapMode: Text.Wrap
                    }
                }
                CopyableError {
                    visible: root.front !== null && root.front.error.length > 0 && !root.frontPending
                    Layout.fillWidth: true
                    session: root.session
                    reason: root.front ? root.front.error : ""
                }

                BotSectionTitle { text: qsTr("Gateway") }
                BotFact {
                    ready: root.reached
                    label: qsTr("Address for devices")
                    value: root.frontSet && root.status ? root.frontUrl(root.front.applied) + " (" + root.status.listen + ")" : ""
                }
                BotFact {
                    ready: root.reached
                    label: qsTr("Sessions / destinations / streams")
                    value: root.status ? root.status.sessions + " / " + root.status.destinations + " / "
                        + root.status.streams : ""
                }
                BotFact {
                    ready: root.reached
                    label: qsTr("I2P network")
                    value: root.status ? root.status.router.v4.status : ""
                }
                BotFact {
                    ready: root.reached
                    label: qsTr("Tunnels in / out")
                    value: root.status ? root.status.router.tunnels.inbound + " / " + root.status.router.tunnels.outbound : ""
                }
                RowLayout {
                    visible: root.linked
                    Layout.fillWidth: true
                    spacing: 8
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        text: qsTr("Change address")
                        enabled: root.reached
                        onClicked: root.editingFront = true
                    }
                    MenuButton {
                        iconName: "link"
                        text: qsTr("Share")
                        enabled: root.reached
                        onClicked: {
                            root.close()
                            shareSheet.openFrom(root)
                        }
                    }
                }
                MenuButton {
                    readonly property bool inUse: I2p.transport === "gateway" && root.frontSet
                        && I2p.gatewayOrigin === root.frontUrl(root.front.applied)
                    visible: root.linked
                    Layout.fillWidth: true
                    primary: !inUse
                    enabled: root.reached && !I2p.gatewayChecking && !inUse
                    text: I2p.gatewayChecking ? qsTr("Checking...")
                        : inUse ? qsTr("This device uses it") : qsTr("Use on this device")
                    onClicked: {
                        root.useAsked = true
                        I2p.checkAndSaveGateway(root.status.link)
                    }
                }

                BotSectionTitle { text: qsTr("Tunnels") }
                Label { text: qsTr("Privacy"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Dropdown {
                    id: privacyChoice
                    Layout.fillWidth: true
                    model: root.privacies
                    enabled: root.fresh
                    currentIndex: root.settings ? Math.max(0, root.privacies.indexOf(root.settings.i2pPrivacy)) : -1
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
                            enabled: root.fresh
                            label: modelData.label
                            text: root.settings ? String(root.settings[modelData.key]) : ""
                            inputField.inputMethodHints: Qt.ImhDigitsOnly
                            inputField.validator: IntValidator {
                                bottom: 0
                                top: root.settings ? root.settings.poolMax : 0
                            }
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        text: qsTr("Restart")
                        enabled: root.reached && (!client.acting || working)
                        working: client.doing("POST /ui/restart")
                        onClicked: root.restart()
                    }
                    MenuButton {
                        primary: true
                        text: qsTr("Save")
                        enabled: root.fresh && (!client.acting || working)
                        working: client.doing("PUT /ui/settings")
                        onClicked: root.saveSettings()
                    }
                }
            }
        }
    }
}
