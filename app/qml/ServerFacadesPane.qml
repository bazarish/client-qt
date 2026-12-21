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
    signal changed()
    signal openLogs(string query)
    spacing: 0

    function load() {
        root.client.call("GET", "/api/facades", undefined, function(data) {
            root.facades = data
        }, function(problem) { root.errorText = problem })
    }

    function leaveItem() {
        if (root.selected.length === 0) {
            return false
        }
        root.selected = ""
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
        ReachingRow {
            visible: root.facades === null && root.errorText.length === 0
        }
        CopyableError {
            visible: root.errorText.length > 0
            Layout.fillWidth: true
            session: root.session
            reason: root.errorText
        }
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
            delegate: MenuButton {
                required property var modelData
                Layout.fillWidth: true
                text: modelData.name + " - " + (modelData.error ? qsTr("down")
                    : modelData.inDescriptor ? qsTr("up") : qsTr("not in the descriptor"))
                onClicked: root.selected = modelData.name
            }
        }
    }
    Loader {
        visible: root.selected.length > 0
        Layout.fillWidth: true
        Layout.fillHeight: true
        active: root.selected.length > 0
        sourceComponent: ServerFacadePage {
            session: root.session
            client: root.client
            name: root.selected
            onOpenLogs: function(query) { root.openLogs(query) }
        }
    }
}
