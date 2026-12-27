// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var client: null
    property var panel: null
    property var gateways: null
    property string selected: ""
    property string errorText: ""
    property string savedText: ""
    property real coveredBelow: 0
    readonly property var speaker: page.item !== null ? page.item : root
    signal changed()
    signal openLogs(string query)
    spacing: 0

    function load() {
        root.client.open(["/api/services"], function(got) {
            root.gateways = got[0].services.filter(function(service) { return service.kind === "gateway" })
        }, root.gateways !== null)
    }

    function leaveItem() {
        if (root.selected.length === 0) {
            return false
        }
        root.selected = ""
        root.client.disown()
        root.load()
        return true
    }

    Component.onCompleted: root.load()

    ScrollColumn {
        visible: root.selected.length === 0
        Layout.fillWidth: true
        Layout.fillHeight: true
        inset: Theme.contentInset
        spacing: 8
        ready: root.gateways !== null
        listed: true
        coveredBelow: root.coveredBelow
        Label {
            visible: root.gateways !== null && root.gateways.length === 0
            Layout.fillWidth: true
            text: qsTr("No gateways yet. Add them in the panel section")
            color: Theme.textDim
            wrapMode: Text.Wrap
        }
        Repeater {
            model: root.gateways || []
            delegate: OpenBlock {
                required property var modelData
                text: modelData.name
                detail: modelData.up ? qsTr("up") : qsTr("down")
                onClicked: root.selected = modelData.name
            }
        }
    }
    Loader {
        id: page
        visible: root.selected.length > 0
        Layout.fillWidth: true
        Layout.fillHeight: true
        active: root.selected.length > 0
        sourceComponent: ServerGatewayPage {
            session: root.session
            client: root.client
            name: root.selected
            coveredBelow: root.coveredBelow
            onOpenLogs: function(query) { root.openLogs(query) }
        }
    }
}
