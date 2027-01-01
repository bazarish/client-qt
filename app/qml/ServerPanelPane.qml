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
    property var config: null
    property bool fresh: false
    property alias errorText: footer.errorText
    property alias savedText: footer.savedText
    property string you: ""
    readonly property var serviceKinds: ["server-core", "server-service", "facade", "gateway"]
    readonly property int kNameMax: 96
    readonly property int kRoleMax: 48
    signal changed()
    signal openLogs(string query)
    inset: Theme.contentInset
    spacing: 8
    ready: root.config !== null
    settled: root.fresh

    function load() {
        root.client.open(["/api/panel", "/api/me"], function(got, fresh) {
            const data = got[0]
            root.you = got[1].you
            root.config = data
            root.fresh = fresh
            admins.clear()
            data.admins.forEach(function(admin) { admins.append({fingerprint: admin}) })
            const consumer = data.consumer || {}
            consumerName.text = consumer.name || ""
            consumerPlaces.text = (consumer.place || []).join("\n")
            consumerRole.text = consumer.role || ""
            services.clear()
            data.services.forEach(function(service) {
                services.append({name: service.name, kind: service.kind, url: service.url, pin: service.pin || ""})
            })
            listen.endpoint = data.listen
        }, root.fresh)
    }
    function invite() {
        root.client.call("POST", "/api/admin/invite", {}, function(data) {
            inviteSheet.link = data.link
            inviteSheet.open()
        }, function(problem) { footer.errorText = problem })
    }
    function save() {
        const adminList = []
        for (let i = 0; i < admins.count; ++i) {
            adminList.push(admins.get(i).fingerprint)
        }
        const list = []
        const names = {}
        const singles = {}
        for (let i = 0; i < services.count; ++i) {
            const entry = services.get(i)
            const named = entry.name.trim()
            if (named.length === 0 || entry.url.trim().length === 0 || entry.pin.trim().length === 0) {
                footer.errorText = qsTr("A service needs a name, an https address and a TLS pin")
                return
            }
            if (names[named]) {
                footer.errorText = qsTr("Two services are named %1").arg(named)
                return
            }
            names[named] = true
            if (entry.kind === "server-core" || entry.kind === "server-service") {
                if (singles[entry.kind]) {
                    footer.errorText = qsTr("The panel already has a %1").arg(entry.kind)
                    return
                }
                singles[entry.kind] = true
            }
            list.push({name: named, kind: entry.kind, url: entry.url.trim(), pin: entry.pin.trim()})
        }
        if (!listen.valid) {
            footer.errorText = qsTr("The panel needs a port from 1 to 65535")
            return
        }
        root.client.call("PUT", "/api/panel", {
            admins: adminList,
            consumer: {
                name: consumerName.text.trim(),
                place: consumerPlaces.text.split("\n").map(function(line) { return line.trim() })
                    .filter(function(line) { return line.length > 0 }),
                role: consumerRole.text.trim()
            },
            listen: listen.value(),
            services: list
        }, function(answer) {
            const problems = (answer.descriptorErrors || []).map(function(failed) {
                return qsTr("Saved, but the descriptor was not updated: %1").arg(failed)
            }).concat((answer.gatewayLinkErrors || []).map(function(failed) {
                return qsTr("Saved, but the gateways were not linked: %1").arg(failed)
            }))
            footer.errorText = problems.join("\n")
            footer.savedText = problems.length > 0 ? "" : qsTr("Saved")
            root.changed()
        }, function(problem) { footer.errorText = problem })
    }

    function editService(at) {
        const entry = at < 0 ? {name: "", kind: "facade", url: "", pin: ""} : services.get(at)
        serviceEditor.at = at
        serviceName.text = entry.name
        serviceKind.currentIndex = Math.max(0, root.serviceKinds.indexOf(entry.kind))
        serviceUrl.text = entry.url
        servicePin.text = entry.pin
        serviceEditor.open()
    }
    function keepService() {
        const entry = {name: serviceName.text.trim(), kind: root.serviceKinds[serviceKind.currentIndex],
            url: serviceUrl.text.trim(), pin: servicePin.text.trim()}
        if (serviceEditor.at < 0) {
            services.append(entry)
        } else {
            services.set(serviceEditor.at, entry)
        }
    }

    Component.onCompleted: root.load()

    BotConfirm { id: confirm }
    KeyboardDialog {
        id: serviceEditor
        padding: 0
        property int at: -1
        header: WindowHeader {
            title: serviceEditor.at < 0 ? qsTr("Add service") : serviceName.text
            showClose: false
        }
        footer: DialogButtons {
            acceptText: qsTr("Save")
            onAccepted: serviceEditor.accept()
            onRejected: serviceEditor.reject()
        }
        onAccepted: root.keepService()
        contentItem: ScrollColumn {
            inset: Theme.contentInset
            spacing: 8
            FormField {
                id: serviceName
                Layout.fillWidth: true
                label: qsTr("Name")
            }
            Label { text: qsTr("Kind"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
            Dropdown {
                id: serviceKind
                Layout.fillWidth: true
                model: root.serviceKinds
            }
            FormField {
                id: serviceUrl
                Layout.fillWidth: true
                label: qsTr("Address")
                placeholder: "https://127.0.0.1:8428"
            }
            FormField {
                id: servicePin
                Layout.fillWidth: true
                label: qsTr("TLS pin")
            }
        }
    }
    ShareLinkSheet {
        id: inviteSheet
        title: qsTr("Invite an administrator")
        note: qsTr("Open the link in the app of the account that will manage the server. It works once, for 10 minutes")
    }

    BotSectionTitle { text: qsTr("Administrators") }
    ListModel { id: admins }
    Repeater {
        model: admins
        delegate: ListBlock {
            id: adminRow
            required property int index
            required property string fingerprint
            RowLayout {
                Layout.fillWidth: true
                Layout.minimumHeight: admins.count > 1 ? removeAdminButton.implicitHeight : 0
                spacing: 8
                MiddleElided {
                    Layout.fillWidth: true
                    full: adminRow.fingerprint === root.you ? qsTr("%1 (this account)").arg(adminRow.fingerprint)
                        : adminRow.fingerprint
                    color: Theme.text
                    font.pixelSize: Theme.fontSmall
                }
                IconButton {
                    id: removeAdminButton
                    visible: adminRow.fingerprint !== root.you
                    iconName: "trash"
                    Accessible.name: qsTr("Remove")
                    onClicked: admins.remove(adminRow.index)
                }
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            iconName: "link"
            text: qsTr("Invite an administrator")
            working: root.client.doing("POST /api/admin/invite")
            enabled: working || !root.client.acting
            onClicked: root.invite()
        }
    }
    BotHint { text: qsTr("A removed administrator loses access after Save") }

    BotSectionTitle { text: qsTr("Sign-in") }
    FormField {
        id: consumerName
        Layout.fillWidth: true
        label: qsTr("Name")
        placeholder: qsTr("Bazarish admin panel")
        maximumLength: root.kNameMax
    }
    Label { text: qsTr("Addresses"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    TextArea {
        id: consumerPlaces
        color: Theme.text
        placeholderTextColor: Theme.textDim
        background: Rectangle { radius: Theme.radius; color: Theme.control; border.color: Theme.controlEdge }
        Layout.fillWidth: true
        placeholderText: "http://host:port"
        wrapMode: TextEdit.WrapAnywhere
    }
    BotHint { text: qsTr("Panel addresses for signing in from a browser, one per line") }
    FormField {
        id: consumerRole
        Layout.fillWidth: true
        label: qsTr("Role")
        placeholder: qsTr("Administrator")
        maximumLength: root.kRoleMax
    }

    BotSectionTitle { text: qsTr("Services this panel manages") }
    ListModel { id: services }
    Repeater {
        model: services
        delegate: ListBlock {
            id: serviceRow
            required property int index
            required property string name
            required property string kind
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Label {
                        Layout.fillWidth: true
                        text: serviceRow.name
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    Label {
                        visible: serviceRow.kind !== serviceRow.name
                        Layout.fillWidth: true
                        text: serviceRow.kind
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        elide: Text.ElideRight
                    }
                }
                IconButton {
                    iconName: "gear"
                    Accessible.name: qsTr("Edit")
                    onClicked: root.editService(serviceRow.index)
                }
                IconButton {
                    iconName: "trash"
                    Accessible.name: qsTr("Remove")
                    onClicked: confirm.ask(qsTr("Remove %1 from the panel?").arg(serviceRow.name),
                        qsTr("It is dropped when the list is saved"), qsTr("Remove"), true,
                        function() { services.remove(serviceRow.index) })
                }
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            iconName: "plus"
            text: qsTr("Add service")
            onClicked: root.editService(-1)
        }
    }
    BotHint { text: qsTr("Clients try facades in the listed order") }

    BotSectionTitle { text: qsTr("Socket") }
    EndpointField { id: listen; Layout.fillWidth: true; label: qsTr("Listens on") }
    ServerPaneFooter {
        id: footer
        Layout.fillWidth: true
        session: root.session
        client: root.client
        note: qsTr("Applies now. Sockets change after a restart.")
        canSave: root.config !== null
        onSave: root.save()
    }

    BotSectionTitle { text: qsTr("About") }
    BotFact { label: qsTr("Fingerprint"); value: root.config ? root.config.fingerprint : ""; copyable: true }
    BotFact { label: qsTr("Config file"); value: root.config ? root.config.configPath : "" }
    BotFact { label: qsTr("Version"); value: root.config ? root.config.version : "" }
}
