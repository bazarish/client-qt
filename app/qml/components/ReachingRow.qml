// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

RowLayout {
    id: row
    property string text: qsTr("Reaching the server...")
    Layout.fillWidth: true
    spacing: 8
    BeamSpinner {
        Layout.preferredWidth: Theme.iconInline
        Layout.preferredHeight: Theme.iconInline
        beam: 2
        color: Theme.textDim
        running: parent.visible
    }
    Label {
        Layout.fillWidth: true
        text: row.text
        color: Theme.textDim
        wrapMode: Text.Wrap
    }
}
