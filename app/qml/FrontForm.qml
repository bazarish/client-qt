// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var client: null
    property var session: null
    property string query: ""
    property bool portal: false
    property bool active: false
    property var front: null
    property bool editing: false
    property string errorText: ""
    property string savedText: ""
    readonly property bool pending: root.front !== null && root.front.pending !== null
    readonly property bool set: root.front !== null && root.front.applied !== null
    readonly property bool wizard: root.front !== null && (root.editing || (!root.set && !root.pending))
    readonly property int kFrontPollMs: 3000
    readonly property int kDefaultPort: 443
    readonly property int kPlainPort: 80
    readonly property int kMinPort: 1
    readonly property int kMaxPort: 65535
    readonly property int kPortWidth: 120
    readonly property var tlsKinds: {
        const all = [
            {value: "selfsigned", label: qsTr("Self-signed"), hint: qsTr("Works with an IP address")},
            {value: "letsencrypt", label: qsTr("Let's Encrypt"),
                hint: qsTr("Needs a domain pointing to the server and port 80 open")},
            {value: "none", label: qsTr("No TLS"), hint: qsTr("For private networks and overlays such as Yggdrasil")}
        ]
        return root.portal ? all.slice(0, 2) : all
    }
    readonly property var covers: [
        {value: "stub", label: qsTr("Placeholder page")},
        {value: "proxy", label: qsTr("Another site")},
        {value: "notfound", label: qsTr("Not found")}
    ]
    spacing: 8

    function indexOf(list, value) {
        for (let i = 0; i < list.length; ++i) {
            if (list[i].value === value) {
                return i
            }
        }
        return 0
    }
    function urlOf(spec) {
        const plain = spec.tls === "none"
        const host = spec.name.indexOf(":") >= 0 ? "[" + spec.name + "]" : spec.name
        const standard = plain ? root.kPlainPort : root.kDefaultPort
        return (plain ? "http://" : "https://") + host + (spec.port === standard ? "" : ":" + spec.port)
    }
    function refresh() {
        if (!root.active || root.query.length === 0 || root.client === null) {
            return
        }
        const asked = root.query
        root.client.load(["/api/service-front?" + asked], function(got) {
            if (asked === root.query) {
                root.front = got[0]
            }
        })
    }
    function fill() {
        const shown = root.front.pending || root.front.applied
            || {name: "", port: root.kDefaultPort, tls: "selfsigned", cover: "stub", proxyTo: ""}
        frontName.text = shown.name
        frontPort.text = String(shown.port)
        frontTls.currentIndex = root.indexOf(root.tlsKinds, shown.tls)
        frontCover.currentIndex = root.indexOf(root.covers, shown.cover || "stub")
        frontProxy.text = shown.proxyTo || ""
    }
    function apply() {
        const asked = {
            name: frontName.text.trim(),
            port: parseInt(frontPort.text || "0"),
            tls: root.tlsKinds[frontTls.currentIndex].value
        }
        if (!root.portal) {
            asked.cover = root.covers[frontCover.currentIndex].value
            if (asked.cover === "proxy") {
                asked.proxyTo = frontProxy.text.trim()
            }
        }
        root.errorText = ""
        root.client.call("PUT", "/api/service-front?" + root.query, asked, function(data) {
            root.front = data
            root.editing = false
        }, function(problem) { root.errorText = problem })
    }

    Component.onCompleted: root.refresh()
    onActiveChanged: {
        root.front = null
        root.editing = false
        root.errorText = ""
        root.refresh()
    }
    onQueryChanged: {
        root.front = null
        root.refresh()
    }
    onWizardChanged: {
        if (root.wizard) {
            root.fill()
        }
    }

    Timer {
        interval: root.kFrontPollMs
        repeat: true
        running: root.active && root.pending
        onTriggered: root.refresh()
    }

    Bones {
        visible: root.active && root.query.length > 0 && root.front === null
        Layout.fillWidth: true
    }
    CopyableError {
        visible: root.front !== null && root.front.error.length > 0 && !root.pending
        Layout.fillWidth: true
        session: root.session
        reason: root.front ? root.front.error : ""
    }
    RowLayout {
        visible: root.pending
        Layout.fillWidth: true
        spacing: 8
        BeamSpinner {
            Layout.preferredWidth: Theme.iconInline
            Layout.preferredHeight: Theme.iconInline
            beam: 2
            color: Theme.textDim
            running: root.pending
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("Applying...")
            color: Theme.textDim
            wrapMode: Text.Wrap
        }
    }

    ColumnLayout {
        visible: root.front !== null && !root.wizard
        Layout.fillWidth: true
        spacing: 8
        BotFact {
            label: qsTr("Public address")
            value: root.set ? root.urlOf(root.front.applied) : ""
            copyable: root.set
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                text: qsTr("Change address")
                enabled: !root.pending
                onClicked: root.editing = true
            }
        }
    }

    ColumnLayout {
        visible: root.wizard
        Layout.fillWidth: true
        spacing: 10
        FormField {
            id: frontName
            Layout.fillWidth: true
            label: qsTr("Domain or IP address")
        }
        FormField {
            id: frontPort
            Layout.preferredWidth: root.kPortWidth
            label: qsTr("Port")
            inputField.inputMethodHints: Qt.ImhDigitsOnly
            inputField.validator: IntValidator { bottom: root.kMinPort; top: root.kMaxPort }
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
        Label {
            visible: !root.portal
            text: qsTr("For other visitors")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
        Dropdown {
            id: frontCover
            visible: !root.portal
            Layout.fillWidth: true
            model: root.covers.map(function(entry) { return entry.label })
        }
        FormField {
            id: frontProxy
            visible: !root.portal && frontCover.currentIndex === 1
            Layout.fillWidth: true
            label: qsTr("Site to show")
            placeholder: "https://example.com/"
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                visible: root.editing
                text: qsTr("Cancel")
                onClicked: root.editing = false
            }
            MenuButton {
                primary: true
                text: qsTr("Apply")
                working: root.client.doing("PUT /api/service-front?" + root.query)
                enabled: frontName.displayText.trim().length > 0 && parseInt(frontPort.displayText || "0") > 0
                onClicked: root.apply()
            }
        }
    }
}
