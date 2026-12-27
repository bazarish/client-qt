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
    property var facades: null
    property string selected: ""
    property string errorText: ""
    property string savedText: ""
    property real coveredBelow: 0
    readonly property var speaker: page.item !== null ? page.item : root
    signal changed()
    signal openLogs(string query)
    spacing: 0

    function load() {
        root.client.open(["/api/facades"], function(got) { root.facades = got[0] },
            root.facades !== null)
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
        ready: root.facades !== null
        listed: true
        coveredBelow: root.coveredBelow
        CopyableError {
            visible: root.facades !== null && Boolean(root.facades.descriptorError)
            Layout.fillWidth: true
            session: root.session
            reason: root.facades && root.facades.descriptorError ? root.facades.descriptorError : ""
        }
        Label {
            visible: root.facades !== null && root.facades.facades.length === 0
            Layout.fillWidth: true
            text: qsTr("No facades yet. Add them in the panel section")
            color: Theme.textDim
            wrapMode: Text.Wrap
        }
        Repeater {
            model: root.facades ? root.facades.facades : []
            delegate: OpenBlock {
                required property var modelData
                text: modelData.name
                detail: modelData.error ? qsTr("down")
                    : modelData.inDescriptor ? qsTr("up") : qsTr("not in the descriptor")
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
        sourceComponent: ServerFacadePage {
            session: root.session
            client: root.client
            name: root.selected
            coveredBelow: root.coveredBelow
            onOpenLogs: function(query) { root.openLogs(query) }
        }
    }
}
