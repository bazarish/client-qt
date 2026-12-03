// Bazarish project (c) 2026
import QtQuick
import Bazarish

// A chat's file seeds for an hour at a time or for as long as its data is there.
IconButton {
    id: root
    required property var sheet
    required property var row
    visible: root.sheet.hasTerm(root.row)
    implicitWidth: root.sheet.kTermButton
    implicitHeight: root.sheet.kTermButton
    iconSize: Theme.iconInline
    iconName: root.row.forever ? "clock" : "infinity"
    Accessible.name: root.row.forever ? qsTr("Seed for an hour") : qsTr("Seed while the file is there")
    onClicked: root.sheet.session.seedForever(root.row.id, !root.row.forever)
}
