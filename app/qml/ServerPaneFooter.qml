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
            working: root.client.doing("POST /api/restart?" + root.restartQuery)
            enabled: working || !root.client.acting
            onClicked: root.restart()
        }
        MenuButton {
            primary: true
            text: qsTr("Save")
            working: root.client.doingAny("PUT")
            enabled: root.canSave && (working || !root.client.acting)
            onClicked: {
                root.errorText = ""
                root.savedText = ""
                root.save()
            }
        }
    }
}
