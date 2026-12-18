// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    readonly property var kindNames: ({bot: qsTr("bots & groups"), gateway: qsTr("gateway"), server: qsTr("full server")})
    readonly property var hosts: root.session ? root.session.servers.filter(function(entry) {
        return root.kindNames[entry.kind] !== undefined
    }) : []
    hugsContent: true
    margins: Theme.spacing
    signal chosen(var entry)
    signal addAsked()

    contentItem: ColumnLayout {
        spacing: 0
        WindowHeader {
            title: qsTr("My servers")
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.contentInset
            spacing: 6
            Label {
                visible: root.hosts.length === 0
                Layout.fillWidth: true
                text: qsTr("No servers yet")
                color: Theme.textDim
                wrapMode: Text.Wrap
            }
            Repeater {
                model: root.hosts
                delegate: MenuButton {
                    required property var modelData
                    Layout.fillWidth: true
                    iconName: "server"
                    text: modelData.name + " - " + root.kindNames[modelData.kind]
                    onClicked: root.chosen(modelData)
                }
            }
            MenuButton {
                Layout.fillWidth: true
                Layout.topMargin: root.hosts.length > 0 ? Theme.contentInset : 0
                iconName: "plus"
                text: qsTr("Add your own server")
                onClicked: root.addAsked()
            }
        }
    }
}
