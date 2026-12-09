// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property string code: ""
    property bool copied: false
    readonly property int kCopiedMs: 1500
    visible: code.length > 0
    Layout.fillWidth: true
    spacing: 4
    TextArea {
        Layout.fillWidth: true
        readOnly: true
        wrapMode: TextArea.WrapAnywhere
        text: root.code
        selectByMouse: true
    }
    MenuButton {
        Layout.fillWidth: true
        iconName: root.copied ? "check" : "copy"
        text: root.copied ? qsTr("Copied") : qsTr("Copy")
        onClicked: {
            App.copyText(root.code)
            root.copied = true
            codeCopied.restart()
        }
        Timer { id: codeCopied; interval: root.kCopiedMs; onTriggered: root.copied = false }
    }
}
