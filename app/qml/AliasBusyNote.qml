// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

RowLayout {
    id: root
    property bool busy: false
    visible: busy
    Layout.fillWidth: true
    spacing: 8
    BeamSpinner {
        Layout.preferredWidth: Theme.iconInline
        Layout.preferredHeight: Theme.iconInline
        beam: 2
        color: Theme.textDim
        running: root.busy
    }
    Label {
        text: qsTr("Waiting for the registry")
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        Layout.fillWidth: true
    }
}
