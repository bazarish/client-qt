// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice
    property string receivingCode: ""
    readonly property string typed: receiveName.displayText.trim()
    readonly property bool nameOk: session !== null && typed.length > 0 && session.aliasProblem(typed).length === 0
    hugsContent: true
    margins: Theme.spacing
    onOpened: {
        receivingCode = ""
        receiveName.text = ""
        acceptOffer.text = ""
    }

    Connections {
        target: root.session
        ignoreUnknownSignals: true
        function onAliasCodeReady(kind, code) {
            if (kind === "receive") {
                root.receivingCode = code
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Receive an alias")
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            Label {
                text: qsTr("Give the receiving code to the holder, take the alias with the offer code they return")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            FormField {
                id: receiveName
                Layout.fillWidth: true
                label: qsTr("Alias to receive")
                placeholder: qsTr("name or name-word")
                inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }
            MenuButton {
                Layout.fillWidth: true
                text: qsTr("Make a receiving code")
                enabled: root.canAct && root.nameOk
                onClicked: root.session.makeAliasReceivingCode(receiveName.displayText)
            }
            AliasCodeBox { code: root.receivingCode }
            FormField {
                id: acceptOffer
                Layout.fillWidth: true
                label: qsTr("Offer code")
            }
            MenuButton {
                Layout.fillWidth: true
                positive: true
                text: qsTr("Take the alias")
                enabled: root.canAct && root.nameOk && acceptOffer.displayText.trim().length > 0
                onClicked: {
                    root.session.acceptAlias(receiveName.displayText, acceptOffer.displayText)
                    root.close()
                }
            }
            AliasSyncNote { }
        }
    }
}
