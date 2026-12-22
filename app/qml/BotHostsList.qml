// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var window: null
    property bool active: false
    readonly property var hosts: root.session
        ? root.session.servers.filter(function(entry) { return entry.kind === "bot" }) : []
    spacing: 0

    function openHost(entry) {
        hostWindow.host = entry.host
        hostWindow.name = entry.name
        root.window.close()
        hostWindow.openFrom(root.window)
    }

    BotHostWindow {
        id: hostWindow
        session: root.session
    }

    ScrollColumn {
        Layout.fillWidth: true
        Layout.fillHeight: true
        inset: Theme.contentInset
        spacing: 8

        Label {
            visible: root.hosts.length === 0
            Layout.fillWidth: true
            Layout.topMargin: 8
            text: qsTr("No servers yet")
            color: Theme.textDim
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
        }

        Repeater {
            model: root.hosts
            delegate: BotHostRow {
                required property var modelData
                Layout.fillWidth: true
                session: root.session
                host: modelData.host
                name: modelData.name
                active: root.active
                onClicked: root.openHost(modelData)
            }
        }
    }
}
