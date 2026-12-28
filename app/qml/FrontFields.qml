// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property bool portal: false
    readonly property int kDefaultPort: 443
    readonly property int kPlainPort: 80
    readonly property int kMinPort: 1
    readonly property int kMaxPort: 65535
    readonly property int kPortWidth: 120
    readonly property string kind: root.tlsKinds[frontTls.currentIndex].value
    readonly property bool byHand: root.kind === "own"
    readonly property bool complete: frontName.displayText.trim().length > 0
        && (root.byHand || parseInt(frontPort.displayText || "0") > 0)
    readonly property var tlsKinds: {
        const all = [
            {value: "selfsigned", label: qsTr("Self-signed"), hint: qsTr("Works with an IP address")},
            {value: "letsencrypt", label: qsTr("Let's Encrypt"),
                hint: qsTr("Needs a domain pointing to the server and port 80 open")}
        ]
        return root.portal ? all : all.concat([
            {value: "none", label: qsTr("No TLS"), hint: qsTr("For private networks and overlays such as Yggdrasil")},
            {value: "own", label: qsTr("Own web server"),
                hint: qsTr("For an address that a web server you set up yourself passes to the gateway")}
        ])
    }
    readonly property var covers: [
        {value: "stub", label: qsTr("Placeholder page")},
        {value: "proxy", label: qsTr("Another site")},
        {value: "notfound", label: qsTr("Not found")}
    ]
    spacing: 10

    function indexOf(list, value) {
        for (let i = 0; i < list.length; ++i) {
            if (list[i].value === value) {
                return i
            }
        }
        return 0
    }
    function labelOf(list, value) {
        return list[root.indexOf(list, value)].label
    }
    function fill(spec) {
        const shown = spec || {name: "", port: root.kDefaultPort, tls: "selfsigned"}
        frontTls.currentIndex = root.indexOf(root.tlsKinds, shown.tls)
        frontName.text = shown.name
        frontPort.text = String(shown.port)
        frontCover.currentIndex = root.indexOf(root.covers, shown.cover || "stub")
        frontProxy.text = shown.proxyTo || ""
    }
    function asked() {
        if (root.byHand) {
            return {address: frontName.text.trim()}
        }
        const spec = {name: frontName.text.trim(), port: parseInt(frontPort.text || "0"), tls: root.kind}
        if (!root.portal) {
            spec.cover = root.covers[frontCover.currentIndex].value
            if (spec.cover === "proxy") {
                spec.proxyTo = frontProxy.text.trim()
            }
        }
        return spec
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
    FormField {
        id: frontName
        Layout.fillWidth: true
        label: root.byHand ? qsTr("Address") : qsTr("Domain or IP address")
        placeholder: root.byHand ? "https://gateway.example" : ""
        inputField.inputMethodHints: Qt.ImhUrlCharactersOnly
    }
    FormField {
        id: frontPort
        visible: !root.byHand
        Layout.preferredWidth: root.kPortWidth
        label: qsTr("Port")
        inputField.inputMethodHints: Qt.ImhDigitsOnly
        inputField.validator: IntValidator { bottom: root.kMinPort; top: root.kMaxPort }
    }
    Label {
        visible: frontCover.visible
        text: qsTr("For other visitors")
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }
    Dropdown {
        id: frontCover
        visible: !root.portal && !root.byHand
        Layout.fillWidth: true
        model: root.covers.map(function(entry) { return entry.label })
    }
    FormField {
        id: frontProxy
        visible: frontCover.visible && frontCover.currentIndex === 1
        Layout.fillWidth: true
        label: qsTr("Site to show")
        placeholder: "https://example.com/"
    }
}
