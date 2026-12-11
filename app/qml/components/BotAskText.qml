// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Dialog {
    id: root
    property string heading: ""
    property string label: ""
    property string acceptText: qsTr("Save")
    property var action: null
    property bool allowEmpty: false
    property bool secret: false

    function ask(title, label, value, acceptText, action) {
        root.heading = title
        root.label = label
        field.text = value
        root.acceptText = acceptText
        root.action = action
        root.open()
    }

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
    background: DialogFrame { }
    header: WindowHeader {
        title: root.heading
        showClose: false
    }
    footer: DialogButtons {
        acceptText: root.acceptText
        acceptEnabled: root.allowEmpty || field.text.trim().length > 0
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
            inputField.onAccepted: if (root.allowEmpty || field.text.trim().length > 0) { root.accept() }
        }
    }
}
