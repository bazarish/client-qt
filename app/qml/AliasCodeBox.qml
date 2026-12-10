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
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: codeText.implicitHeight + 2 * Theme.contentInset
        radius: 10
        color: Theme.surface
        border.color: Theme.controlEdge
        MiddleElided {
            id: codeText
            anchors.fill: parent
            anchors.margins: Theme.contentInset
            verticalAlignment: Text.AlignVCenter
            full: root.code
            color: Theme.text
        }
    }
    MenuButton {
        Layout.fillWidth: true
        primary: true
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
