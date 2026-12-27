// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

KeyboardDialog {
    id: root
    property string acceptText: qsTr("Save")
    readonly property bool matched: first.text === again.text
    readonly property bool ready: root.matched && first.text.length > 0
    signal chosen(string password)

    header: WindowHeader {
        title: qsTr("Backup password")
        showClose: false
    }
    footer: DialogButtons {
        acceptText: root.acceptText
        acceptEnabled: root.ready
        onAccepted: root.accept()
        onRejected: root.reject()
    }
    onOpened: first.forceActiveFocus()
    onAccepted: root.chosen(first.text)
    onClosed: {
        first.text = ""
        again.text = ""
    }
    contentItem: ColumnLayout {
        spacing: 8
        TextField {
            id: first
            objectName: "password"
            Layout.fillWidth: true
            echoMode: TextInput.Password
            placeholderText: qsTr("password")
            onAccepted: again.forceActiveFocus()
        }
        TextField {
            id: again
            objectName: "passwordAgain"
            Layout.fillWidth: true
            echoMode: TextInput.Password
            placeholderText: qsTr("repeat it")
            onAccepted: if (root.ready) { root.accept() }
        }
        Label {
            visible: !root.matched && again.text.length > 0
            Layout.fillWidth: true
            text: qsTr("The two do not match")
            color: Theme.warn
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.Wrap
        }
    }
}
