// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

KeyboardDialog {
    id: root
    property string heading: ""
    property string label: ""
    property string acceptText: qsTr("Save")
    property var action: null
    property bool allowEmpty: false
    property bool secret: false
    readonly property bool filled: root.allowEmpty || (field.text + field.inputField.preeditText).trim().length > 0

    function ask(title, label, value, acceptText, action) {
        root.heading = title
        root.label = label
        field.text = value
        root.acceptText = acceptText
        root.action = action
        root.open()
    }

    header: WindowHeader {
        title: root.heading
        showClose: false
    }
    footer: DialogButtons {
        acceptText: root.acceptText
        acceptEnabled: root.filled
        onAccepted: root.accept()
        onRejected: root.reject()
    }
    onOpened: {
        field.inputField.forceActiveFocus()
        field.inputField.selectAll()
    }
    onAccepted: if (root.action) { root.action(root.secret ? field.text : field.text.trim()) }
    onClosed: {
        root.allowEmpty = false
        root.secret = false
        field.text = ""
    }
    contentItem: ColumnLayout {
        FormField {
            id: field
            Layout.fillWidth: true
            Layout.margins: 14
            label: root.label
            echoMode: root.secret ? TextInput.Password : TextInput.Normal
            inputField.onAccepted: if (root.filled) { root.accept() }
        }
    }
}
