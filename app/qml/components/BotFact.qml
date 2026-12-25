// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property string label: ""
    property string value: ""
    property string shown: value
    property bool copyable: false
    property bool elided: false
    readonly property int kCopiedMs: 1500
    property bool copied: false
    property bool ready: true
    Layout.fillWidth: true
    spacing: 0

    Label {
        Layout.fillWidth: true
        text: root.label
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        Label {
            visible: !root.elided
            Layout.fillWidth: true
            text: root.ready ? root.shown : " "
            color: Theme.text
            wrapMode: Text.Wrap
            Bone {
                visible: !root.ready
                anchors.verticalCenter: parent.verticalCenter
            }
        }
        MiddleElided {
            visible: root.elided
            Layout.fillWidth: true
            full: root.value
            color: Theme.text
        }
        IconButton {
            visible: root.copyable
            iconName: root.copied ? "check" : "copy"
            tint: root.copied ? Theme.success : Theme.textDim
            Accessible.name: qsTr("Copy")
            onClicked: {
                App.copyText(root.value)
                root.copied = true
                copiedTimer.restart()
            }
        }
    }
    Timer { id: copiedTimer; interval: root.kCopiedMs; onTriggered: root.copied = false }
}
