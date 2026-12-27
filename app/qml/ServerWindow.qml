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
    property var services: null
    property var panel: null
    property string section: ""
    property string logsQuery: ""
    property string errorText: ""
    property string savedText: ""
    readonly property int kHealthPollMs: 15000
    readonly property int kExpectedServices: 4
    readonly property var kTargets: ["/api/panel", "/api/services"]
    readonly property int kQuarterTurn: 90
    readonly property real kIdleOpacity: 0.5
    readonly property var kinds: root.panel ? root.panel.services.map(function(entry) { return entry.kind }) : []
    readonly property var sections: {
        const all = [
            {key: "users", kind: "server-service",
                title: qsTr("Users")},
            {key: "registration", kind: "server-service",
                title: qsTr("Registration")},
            {key: "portal", kind: "server-service",
                title: qsTr("Portal")},
            {key: "addresses", kind: "server-service",
                title: qsTr("Addresses")},
            {key: "accounts", kind: "server-service",
                title: qsTr("Accounts")},
            {key: "server", kind: "server-core",
                title: qsTr("Messaging server")},
            {key: "facades", kind: "facade",
                title: qsTr("Facades")},
            {key: "gateways", kind: "gateway",
                title: qsTr("Gateways")},
            {key: "panel", kind: "",
                title: qsTr("Panel")},
            {key: "logs", kind: "",
                title: qsTr("Logs")}
        ]
        return all.filter(function(entry) { return entry.kind.length === 0 || root.panel === null || root.kinds.indexOf(entry.kind) >= 0 })
    }
    readonly property string sectionTitle: {
        const found = root.sections.find(function(entry) { return entry.key === root.section })
        return found ? found.title : ""
    }

    function failed(problem) {
        root.errorText = problem
    }
    function refresh() {
        if (!root.opened) {
            return
        }
        client.load(root.kTargets, root.show)
    }
    function show(got) {
        root.panel = got[0]
        root.services = got[1].services
    }
    function leaveSection() {
        if (pane.item && pane.item.leaveItem && pane.item.leaveItem()) {
            return
        }
        root.section = ""
        root.refresh()
    }

    onSectionChanged: {
        paneClient.disown()
        if (root.section.length === 0 || root.panel === null) {
            pane.source = ""
            return
        }
        const given = {session: root.session, client: paneClient, panel: root.panel}
        if (root.section === "logs") {
            given.query = root.logsQuery
        }
        root.logsQuery = ""
        root.errorText = ""
        root.savedText = ""
        pane.setSource(pane.files[root.section], given)
    }
    function factsOf(service) {
        if (!service.up) {
            return (service.error || qsTr("no answer")) + (service.status ? " (HTTP " + service.status + ")" : "")
        }
        const lines = [qsTr("version %1, up %2").arg(service.version || "-").arg(App.humanUptime(service.uptimeSeconds)),
            qsTr("memory %1, peak %2").arg(App.humanBytes(service.ramBytes)).arg(App.humanBytes(service.ramPeakBytes))]
        if (service.kind === "facade") {
            lines.push(qsTr("requests %1/min, %2/h, %3/day").arg(service.requestsLastMinute)
                .arg(service.requestsLastHour).arg(service.requestsLastDay))
        }
        if (service.kind === "gateway") {
            lines.push(qsTr("sessions %1, destinations %2, streams %3").arg(service.sessions)
                .arg(service.destinations).arg(service.streams))
        }
        return lines.join("\n")
    }
    function inviteAdmin() {
        client.call("POST", "/api/admin/invite", {}, function(data) {
            inviteSheet.link = data.link
            root.close()
            inviteSheet.openFrom(root)
        }, root.failed)
    }
    function restartPanel() {
        confirm.ask(qsTr("Restart the panel?"), qsTr("The services keep running"), qsTr("Restart"), false, function() {
            client.call("POST", "/api/panel/restart", {}, function() {
                root.savedText = qsTr("Restarting...")
            }, root.failed)
        })
    }

    onAboutToShow: {
        if (root.returning) {
            return
        }
        root.services = null
        root.panel = null
        root.section = ""
        root.errorText = ""
        root.savedText = ""
        client.forget()
        paneClient.forget()
        client.open(root.kTargets, root.show)
    }
    onOpened: if (root.returning) { root.refresh() }
    backStaysInside: root.section.length > 0

    Shortcut {
        sequences: [StandardKey.Cancel, "Back"]
        enabled: root.opened && root.section.length > 0
        onActivated: root.leaveSection()
    }

    Timer {
        interval: root.kHealthPollMs
        repeat: true
        running: root.opened && root.section.length === 0
        onTriggered: if (!client.busy) { root.refresh() }
    }

    ServerClient {
        id: client
        session: root.session
        host: root.host
    }

    ServerClient {
        id: paneClient
        objectName: "paneClient"
        place: [root.name, pane.item && typeof pane.item.selected === "string" ? pane.item.selected : ""]
        session: root.session
        host: root.host
    }

    ServerNotice {
        id: notice
        window: root
        session: root.session
        client: root.section.length === 0 ? client : paneClient
        owner: root.section.length === 0 ? root : pane.item && pane.item.speaker ? pane.item.speaker : pane.item
    }

    Binding {
        target: pane.item
        property: "coveredBelow"
        value: notice.covered
        when: pane.item !== null && pane.item.coveredBelow !== undefined
    }

    BotConfirm { id: confirm }
    BotAskText { id: askText }

    ShareLinkSheet {
        id: inviteSheet
        title: qsTr("Invite an administrator")
        note: qsTr("Open the link in the app of the account that will manage the server. It works once, for 10 minutes")
    }

    ContextMenu {
        id: hostMenu
        ContextMenuItem {
            text: qsTr("Rename")
            iconName: "edit"
            onTriggered: askText.ask(qsTr("Rename the server"), qsTr("Server name"), root.name, qsTr("Save"),
                function(name) {
                    root.session.saveServer(root.host, name, "server")
                    root.name = name
                })
        }
        ContextMenuItem {
            text: qsTr("Invite an administrator")
            iconName: "link"
            enabled: root.panel !== null
            onTriggered: root.inviteAdmin()
        }
        ContextMenuItem {
            text: qsTr("Restart the panel")
            iconName: "refresh"
            enabled: root.panel !== null
            onTriggered: root.restartPanel()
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
            title: root.section.length > 0 ? root.sectionTitle : root.name
            busy: client.busy || paneClient.busy
            crumbs: root.section.length > 0 ? paneClient.crumbs : ""
            showBack: root.section.length > 0 || root.returnTo !== null
            onBackClicked: root.section.length > 0 ? root.leaveSection() : root.goBack()
            onCloseClicked: root.close()
            IconButton {
                id: moreButton
                visible: root.section.length === 0
                iconName: "more"
                Accessible.name: qsTr("Actions")
                onClicked: hostMenu.popup(moreButton, 0, moreButton.height)
            }
        }

        ScrollColumn {
            visible: root.section.length === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8
            coveredBelow: notice.covered

            Label {
                visible: root.services !== null && root.services.length === 0
                Layout.fillWidth: true
                text: qsTr("No services yet. Add them in the panel section")
                color: Theme.textDim
                wrapMode: Text.Wrap
            }

            Repeater {
                model: root.services !== null ? root.services.length : root.kExpectedServices
                delegate: ListBlock {
                    id: serviceRow
                    required property int index
                    readonly property var service: root.services !== null && serviceRow.index < root.services.length
                        ? root.services[serviceRow.index] : null
                    spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Rectangle {
                            Layout.preferredWidth: Theme.spacing
                            Layout.preferredHeight: Theme.spacing
                            radius: width / 2
                            color: serviceRow.service === null ? Theme.pressed
                                : serviceRow.service.up ? Theme.success : Theme.danger
                        }
                        Label {
                            Layout.fillWidth: true
                            text: serviceRow.service === null ? " "
                                : serviceRow.service.name === serviceRow.service.kind ? serviceRow.service.name
                                : serviceRow.service.name + " - " + serviceRow.service.kind
                            color: Theme.text
                            elide: Text.ElideRight
                            Bone {
                                visible: serviceRow.service === null
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: serviceRow.service !== null ? root.factsOf(serviceRow.service) : "\n"
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                    }
                }
            }

            Hairline {
                Layout.topMargin: 4
            }

            Repeater {
                model: root.sections
                delegate: ItemDelegate {
                    id: entryRow
                    required property var modelData
                    Layout.fillWidth: true
                    padding: 10
                    enabled: root.panel !== null
                    opacity: enabled ? 1 : root.kIdleOpacity
                    focusPolicy: Theme.pressFocus
                    background: Rectangle {
                        radius: Theme.radius
                        color: entryRow.down ? Theme.pressed : (entryRow.hovered ? Theme.rowHover : "transparent")
                    }
                    contentItem: RowLayout {
                        Label {
                            Layout.fillWidth: true
                            text: entryRow.modelData.title
                            color: Theme.text
                        }
                        Icon {
                            name: "chevron"
                            color: Theme.textDim
                            rotation: entryRow.mirrored ? root.kQuarterTurn : -root.kQuarterTurn
                        }
                    }
                    onClicked: root.section = entryRow.modelData.key
                }
            }
        }

        Loader {
            id: pane
            visible: root.section.length > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            readonly property var files: ({
                users: "ServerUsersPane.qml", registration: "ServerRegistrationPane.qml",
                portal: "ServerPortalPane.qml", addresses: "ServerAddressesPane.qml",
                accounts: "ServerAccountsPane.qml", server: "ServerCorePane.qml",
                facades: "ServerFacadesPane.qml", gateways: "ServerGatewaysPane.qml",
                panel: "ServerPanelPane.qml", logs: "ServerLogsPane.qml"
            })
            Connections {
                target: pane.item
                ignoreUnknownSignals: true
                function onChanged() { root.refresh() }
                function onConnectAsked(link) {
                    root.close()
                    App.openLink(link)
                }
                function onOpenLogs(query) {
                    root.logsQuery = query
                    root.section = "logs"
                }
            }
        }
    }
}
