// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var client: null
    property string note: ""
    property string restartQuery: ""
    property string logsQuery: ""
    property string errorText: ""
    property string savedText: ""
    property bool canSave: true
    signal save()
    signal openLogs(string query)
    spacing: 8

    function restart() {
        confirm.ask(qsTr("Restart the service?"), qsTr("It is unreachable for a few seconds"), qsTr("Restart"), false,
            function() {
                root.client.call("POST", "/api/restart?" + root.restartQuery, {}, function() {
                    root.savedText = qsTr("Restarting...")
                }, function(problem) { root.errorText = problem })
            })
    }

    BotConfirm { id: confirm }

    BotHint {
        visible: root.note.length > 0
        text: root.note
    }
    CopyableError {
        visible: root.errorText.length > 0
        Layout.fillWidth: true
        session: root.session
        reason: root.errorText
    }
    BotHint {
        visible: root.savedText.length > 0
        text: root.savedText
        color: Theme.success
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Item { Layout.fillWidth: true }
        MenuButton {
            visible: root.logsQuery.length > 0
            text: qsTr("Logs")
            onClicked: root.openLogs(root.logsQuery)
        }
        MenuButton {
            visible: root.restartQuery.length > 0
            text: qsTr("Restart")
            enabled: !root.client.busy
            onClicked: root.restart()
        }
        MenuButton {
            primary: true
            text: qsTr("Save")
            enabled: root.canSave && !root.client.busy
            onClicked: {
                root.errorText = ""
                root.savedText = ""
                root.save()
            }
        }
    }
}
