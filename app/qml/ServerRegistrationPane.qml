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
    signal changed()
    signal openLogs(string query)
    inset: Theme.contentInset
    spacing: 8
    ready: root.settings !== null
    settled: root.fresh

    function load() {
        root.client.open(["/api/settings"], function(got, fresh) {
            const data = got[0]
            root.settings = data
            root.fresh = fresh
            moderated.checked = Boolean(data.requireApproval)
            waiting.text = data.registrationMessage || ""
        }, root.fresh)
    }
    function save() {
        root.client.call("PUT", "/api/settings",
            {requireApproval: moderated.checked, registrationMessage: waiting.text.trim()}, function() {
                footer.savedText = qsTr("Saved")
            }, function(problem) { footer.errorText = problem })
    }

    Component.onCompleted: root.load()

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Label {
            Layout.fillWidth: true
            text: qsTr("Moderated registration")
            color: Theme.text
            wrapMode: Text.Wrap
        }
        Toggle { id: moderated }
    }
    BotHint {
        text: moderated.checked ? qsTr("You approve each new account")
            : qsTr("Accounts are served right after registration")
    }
    Label {
        visible: moderated.checked
        text: qsTr("While waiting")
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }
    TextArea {
        id: waiting
        color: Theme.text
        placeholderTextColor: Theme.textDim
        background: Rectangle { radius: Theme.radius; color: Theme.control; border.color: Theme.controlEdge }
        visible: moderated.checked
        Layout.fillWidth: true
        placeholderText: qsTr("Contacts for approval")
        wrapMode: TextEdit.Wrap
    }
    BotHint {
        visible: moderated.checked
        text: qsTr("Shown to accounts waiting for approval")
    }
    ServerPaneFooter {
        id: footer
        Layout.fillWidth: true
        session: root.session
        client: root.client
        note: qsTr("Applies at once")
        canSave: root.settings !== null
        onSave: root.save()
    }
}
