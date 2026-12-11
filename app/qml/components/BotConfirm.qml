// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Dialog {
    id: root
    property string heading: ""
    property string text: ""
    property string acceptText: qsTr("OK")
    property bool danger: false
    property var action: null

    function ask(title, text, acceptText, danger, action) {
        root.heading = title
        root.text = text
        root.acceptText = acceptText
        root.danger = danger
        root.action = action
        root.open()
    }

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
    background: DialogFrame { destructive: root.danger }
    header: WindowHeader {
        title: root.heading
        showClose: false
    }
    footer: DialogButtons {
        acceptText: root.acceptText
        danger: root.danger
        onAccepted: root.accept()
        onRejected: root.reject()
    }
    onAccepted: if (root.action) { root.action() }
    contentItem: Label {
        visible: root.text.length > 0
        padding: 14
        wrapMode: Text.Wrap
        color: Theme.text
        text: root.text
    }
}
