// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property string host: ""
    property string serverName: ""
    property var system: null
    property var settings: null
    property bool fresh: false
    property string errorText: ""
    property string savedText: ""
    property string backupText: ""
    property bool savingTransit: false
    readonly property int kPercent: 100
    readonly property var transports: [
        {key: "embedded", label: qsTr("Built-in router")},
        {key: "sam", label: qsTr("External router over SAM")}
    ]
    readonly property var privacies: [
        {key: "minimal", label: qsTr("Minimal")},
        {key: "middle", label: qsTr("Middle")},
        {key: "max", label: qsTr("Max")}
    ]

    function failed(problem) {
        root.errorText = problem
    }
    function refresh() {
        client.open(["/ui/system", "/ui/settings"], root.show, root.fresh)
    }
    function show(got, fresh) {
        const data = got[1]
        root.system = got[0]
        root.settings = data
        root.fresh = fresh
        transport.currentIndex = data.transport === "sam" ? 1 : 0
        samHost.text = data.samHost
        samPort.text = String(data.samPort)
        privacy.currentIndex = Math.max(0, root.privacies.findIndex(function(entry) {
            return entry.key === data.privacy
        }))
        transit.checked = data.transit
    }
    function connections(links) {
        const kinds = Object.keys(links)
        return kinds.length === 0 ? "0" : kinds.map(function(kind) { return kind + " " + links[kind] }).join(", ")
    }
    function saveTransport() {
        root.savingTransit = false
        root.savedText = ""
        client.call("POST", "/ui/settings", {
            transport: root.transports[transport.currentIndex].key,
            samHost: samHost.text.trim(),
            samPort: Number(samPort.text),
            privacy: root.privacies[privacy.currentIndex].key
        }, function() { root.savedText = qsTr("Saved, applies after a restart") }, root.failed)
    }
    function saveTransit(on) {
        root.savingTransit = true
        client.call("POST", "/ui/settings", {transit: on},
            function() { root.savedText = qsTr("Saved, applies after a restart") },
            function(problem) {
                transit.checked = !on
                root.failed(problem)
            })
    }
    function restart() {
        confirm.ask(qsTr("Restart the server?"), qsTr("Every account goes offline for a while"), qsTr("Restart"),
            true, function() {
                client.call("POST", "/ui/system/restart", {}, function() {
                    root.backupText = qsTr("Restarting...")
                }, root.failed)
            })
    }
    function restore(fileUrl) {
        confirm.ask(qsTr("Replace all server data?"),
            qsTr("Importing replaces all service data except the administrators and the management address"),
            qsTr("Import"), true, function() {
                root.backupText = qsTr("Uploading...")
                client.upload("/ui/system/restore", fileUrl, function() {
                    client.call("POST", "/ui/system/restore/commit", {}, function() {
                        root.backupText = qsTr("Restoring and restarting...")
                    }, root.failed)
                }, function(problem) {
                    root.backupText = ""
                    root.failed(problem)
                })
            })
    }

    onAboutToShow: {
        root.system = null
        root.settings = null
        root.errorText = ""
        root.savedText = ""
        root.backupText = ""
        root.fresh = false
        client.forget()
        root.refresh()
    }

    ServerClient {
        id: client
        session: root.session
        host: root.host
        onUploadProgress: function(call, sent, total) {
            root.backupText = qsTr("Uploading %1%").arg(Math.round(sent * root.kPercent / total))
        }
    }

    ServerNotice {
        id: notice
        window: root
        session: root.session
        client: client
        owner: root
    }

    BotConfirm { id: confirm }

    FileDialog {
        id: backupDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: "zip"
        nameFilters: [qsTr("Zip archive") + " (*.zip)", qsTr("All files") + " (*)"]
        currentFile: root.session ? root.session.defaultSaveUrl("bazarish-bot-backup.zip") : ""
        onAccepted: {
            root.backupText = qsTr("Downloading...")
            client.download("GET", "/ui/system/backup", selectedFile,
                function() { root.backupText = qsTr("Saved") },
                function(problem) {
                    root.backupText = ""
                    root.failed(problem)
                })
        }
    }
    FileDialog {
        id: restoreDialog
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Zip archive") + " (*.zip)", qsTr("All files") + " (*)"]
        onAccepted: root.restore(selectedFile)
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Server settings")
            crumbs: root.serverName
            busy: client.busy
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8
            ready: root.settings !== null
            settled: root.fresh
            coveredBelow: notice.covered

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                BotSectionTitle {
                    Layout.topMargin: 0
                    text: root.system && root.system.transport === "sam"
                        ? qsTr("External router over SAM") : qsTr("Built-in router")
                }
                BotHint {
                    visible: root.system !== null
                    text: !root.system ? "" : !root.system.router.running ? qsTr("Router stopped")
                        : root.system.router.online ? qsTr("Online in I2P") : qsTr("No link to I2P")
                }
                BotFact {
                    visible: root.system !== null
                    label: qsTr("Destinations ready / all")
                    value: root.system ? root.system.router.readyDestinations + " / " + root.system.router.destinations : ""
                }
                ColumnLayout {
                    visible: root.system !== null && root.system.router.counted
                    Layout.fillWidth: true
                    spacing: 8
                    BotFact {
                        label: qsTr("Tunnels in / out")
                        value: root.system ? root.system.router.inboundTunnels + " / "
                            + root.system.router.outboundTunnels : ""
                    }
                    BotFact {
                        label: qsTr("Transit tunnels")
                        value: root.system ? String(root.system.router.transitTunnels) : ""
                    }
                    BotFact {
                        label: qsTr("Known routers / floodfills")
                        value: root.system ? root.system.router.knownRouters + " / " + root.system.router.floodfills : ""
                    }
                    BotFact {
                        label: qsTr("Connections")
                        value: root.system && root.system.router.connections
                            ? root.connections(root.system.router.connections) : ""
                    }
                }
                RowLayout {
                    visible: root.settings !== null && root.settings.transport !== "sam"
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Transit tunnels")
                        color: Theme.text
                        wrapMode: Text.Wrap
                    }
                    Toggle {
                        id: transit
                        working: root.savingTransit && client.doing("POST /ui/settings")
                        onToggled: root.saveTransit(transit.checked)
                    }
                }

                BotSectionTitle { text: qsTr("Service") }
                BotFact {
                    label: qsTr("Version")
                    value: root.system ? root.system.version : ""
                }
                BotFact {
                    label: qsTr("Uptime")
                    value: root.system ? App.humanUptime(root.system.uptimeSeconds) : ""
                }

                BotSectionTitle { text: qsTr("Transport") }
                BotHint { text: qsTr("All accounts on this server use one router") }
                Dropdown {
                    id: transport
                    Layout.fillWidth: true
                    model: root.transports.map(function(entry) { return entry.label })
                }
                FormField {
                    id: samHost
                    visible: transport.currentIndex === 1
                    Layout.fillWidth: true
                    label: qsTr("SAM host")
                }
                FormField {
                    id: samPort
                    visible: transport.currentIndex === 1
                    Layout.fillWidth: true
                    label: qsTr("SAM port")
                    inputField.inputMethodHints: Qt.ImhDigitsOnly
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Tunnel length")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                Dropdown {
                    id: privacy
                    Layout.fillWidth: true
                    model: root.privacies.map(function(entry) { return entry.label })
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        primary: true
                        text: qsTr("Save")
                        working: !root.savingTransit && client.doing("POST /ui/settings")
                        onClicked: root.saveTransport()
                    }
                }

                BotSectionTitle { text: qsTr("Restart") }
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        danger: true
                        text: qsTr("Restart")
                        working: client.doing("POST /ui/system/restart")
                        onClicked: root.restart()
                    }
                }

                BotSectionTitle { text: qsTr("Backup") }
                BotHint { text: qsTr("An archive of all service data") }
                BotHint {
                    visible: root.backupText.length > 0
                    text: root.backupText
                    color: Theme.text
                }
                ButtonRow {
                    Layout.fillWidth: true
                    MenuButton {
                        text: qsTr("Export")
                        working: client.doing("FILE /ui/system/backup")
                        enabled: working || !client.acting
                        onClicked: backupDialog.open()
                    }
                    MenuButton {
                        danger: true
                        text: qsTr("Import")
                        working: client.doing("FILE /ui/system/restore")
                        enabled: working || !client.acting
                        onClicked: restoreDialog.open()
                    }
                }
            }
        }
    }
}
