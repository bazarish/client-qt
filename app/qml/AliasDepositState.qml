// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var deposit: null
    property bool pending: false
    readonly property bool failed: deposit !== null && deposit.failure !== undefined
    visible: pending || failed
    Layout.fillWidth: true
    spacing: 0
    AliasBusyNote { busy: root.pending }
    Label {
        visible: root.failed && !root.pending
        text: visible ? root.deposit.failure : ""
        color: Theme.danger
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }
}
