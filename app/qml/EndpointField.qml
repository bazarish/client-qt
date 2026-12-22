// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

RowLayout {
    id: root
    property string label: ""
    property var endpoint: null
    readonly property int kMinPort: 1
    readonly property int kMaxPort: 65535
    readonly property int kPortWidth: 110
    readonly property bool empty: host.text.trim().length === 0 && port.text.length === 0
    readonly property bool valid: parseInt(port.text || "0") >= root.kMinPort
        && parseInt(port.text || "0") <= root.kMaxPort
    spacing: 8

    function value() {
        return {host: host.text.trim(), port: parseInt(port.text || "0")}
    }

    onEndpointChanged: {
        host.text = root.endpoint && root.endpoint.host ? root.endpoint.host : ""
        port.text = root.endpoint && root.endpoint.port ? String(root.endpoint.port) : ""
    }

    FormField {
        id: host
        Layout.fillWidth: true
        label: root.label
        placeholder: "127.0.0.1"
    }
    FormField {
        id: port
        Layout.preferredWidth: root.kPortWidth
        Layout.maximumWidth: root.kPortWidth
        Layout.fillWidth: false
        Layout.alignment: Qt.AlignBottom
        label: qsTr("Port")
        inputField.inputMethodHints: Qt.ImhDigitsOnly
        inputField.validator: IntValidator { bottom: root.kMinPort; top: root.kMaxPort }
    }
}
