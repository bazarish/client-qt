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
    readonly property int kNameMax: 96
    readonly property int kRoleMax: 48
    signal changed()
    signal openLogs(string query)
    inset: Theme.contentInset
    spacing: 8
    ready: root.settings !== null
    settled: root.fresh

    function sameUrl(one, other) {
        return one.replace(/\/+$/, "") === other.replace(/\/+$/, "")
    }
    function load() {
        root.client.open(["/api/settings"], function(got, fresh) {
            const data = got[0]
            root.settings = data
            root.fresh = fresh
            const consumer = data.loginConsumer || {}
            consumerName.text = consumer.name || ""
            consumerRole.text = consumer.role || ""
            const reseeds = data.reseeds || []
            const addresses = (consumer.place || []).slice()
            ;(data.portalLinks || []).forEach(function(link) {
                if (!addresses.some(function(held) { return root.sameUrl(held, link) })) {
                    addresses.push(link)
                }
            })
            links.clear()
            addresses.forEach(function(address) {
                links.append({url: address, reseed: reseeds.some(function(held) { return root.sameUrl(held, address) })})
            })
            listen.endpoint = data.portalListen
        }, root.fresh)
    }
    function kept() {
        const out = []
        for (let i = 0; i < links.count; ++i) {
            const entry = links.get(i)
            if (entry.url.trim().length > 0) {
                out.push({url: entry.url.trim(), reseed: entry.reseed && entry.url.trim().indexOf("https://") === 0})
            }
        }
        return out
    }
    function save() {
        const rows = root.kept()
        const addresses = rows.map(function(entry) { return entry.url })
        const signer = {name: consumerName.text.trim(), place: addresses, role: consumerRole.text.trim()}
        if (signer.name.length === 0 || signer.place.length === 0 || signer.role.length === 0) {
            footer.errorText = qsTr("Sign-in needs a name, an address and a role")
            return
        }
        if (!listen.empty && !listen.valid) {
            footer.errorText = qsTr("The portal needs a port from 1 to 65535")
            return
        }
        const mine = (root.settings.portalLinks || []).concat(addresses)
        const others = (root.settings.reseeds || []).filter(function(held) {
            return !mine.some(function(link) { return root.sameUrl(link, held) })
        })
        const reseeds = rows.filter(function(entry) { return entry.reseed })
            .map(function(entry) { return entry.url }).concat(others)
        const body = {loginConsumer: signer, portalLinks: addresses, reseeds: reseeds}
        if (!listen.empty) {
            body.portalListen = listen.value()
        }
        root.client.call("PUT", "/api/settings", body, function() {
            footer.savedText = qsTr("Saved")
            root.load()
        }, function(problem) { footer.errorText = problem })
    }

    Component.onCompleted: root.load()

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
            BotHint { text: qsTr("The server sets up the web server and the certificate. The address also serves the reseed.") }
            FrontForm {
                id: front
                Layout.fillWidth: true
                session: root.session
                client: root.client
                portal: true
                query: "kind=server-service"
                active: true
                onFrontChanged: {
                    if (front.front !== null && front.front.applied !== null && !front.pending) {
                        root.load()
                    }
                }
            }
        }
    }

    BotSectionTitle { text: qsTr("Sign-in") }
    FormField {
        id: consumerName
        Layout.fillWidth: true
        label: qsTr("Name")
        maximumLength: root.kNameMax
    }
    BotHint { text: qsTr("Shown in the app before signing in to the portal") }
    Label { text: qsTr("Addresses"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    ListModel { id: links }
    Repeater {
        model: links
        delegate: ListBlock {
            id: linkRow
            required property int index
            required property string url
            required property bool reseed
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                TextField {
                    Layout.fillWidth: true
                    text: linkRow.url
                    placeholderText: "https://host:port"
                    onTextEdited: links.setProperty(linkRow.index, "url", text)
                }
                IconButton {
                    iconName: "trash"
                    Accessible.name: qsTr("Remove")
                    onClicked: links.remove(linkRow.index)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Add to reseeds")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                Toggle {
                    enabled: linkRow.url.trim().indexOf("https://") === 0
                    checked: linkRow.reseed && enabled
                    onToggled: links.setProperty(linkRow.index, "reseed", checked)
                }
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            iconName: "plus"
            text: qsTr("Add address")
            onClicked: links.append({url: "", reseed: false})
        }
    }
    BotHint { text: qsTr("Public portal addresses. Each also serves the reseed.") }
    FormField {
        id: consumerRole
        Layout.fillWidth: true
        label: qsTr("Role")
        placeholder: qsTr("Account owner")
        maximumLength: root.kRoleMax
    }

    BotSectionTitle { text: qsTr("Socket") }
    EndpointField {
        id: listen
        Layout.fillWidth: true
        label: qsTr("Listens on")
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
