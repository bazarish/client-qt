// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

RowLayout {
    id: root
    property string seedState: ""
    readonly property bool seeding: root.seedState.startsWith("seeding:")
    readonly property var told: root.seeding ? root.seedState.split(":") : []
    readonly property int kSpacing: 4
    spacing: root.kSpacing

    function rateText(peers, bytesPerSecond) {
        return peers + " (" + qsTr("%1/s").arg(App.humanBytes(bytesPerSecond)) + ")"
    }
    Icon {
        name: "up"
        color: Theme.green
        size: Theme.iconInline
        weight: 2.5
    }
    Label {
        Layout.fillWidth: true
        text: root.told.length > 2 ? root.rateText(root.told[1], Number(root.told[2])) : ""
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        elide: Text.ElideRight
    }
}
