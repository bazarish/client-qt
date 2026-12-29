// Bazarish project (c) 2026
import QtQuick
import Bazarish

IconButton {
    id: control
    property bool onPhoto: true
    tint: "white"
    background: Rectangle {
        radius: width / 2
        color: !control.onPhoto
            ? (control.down ? Theme.pressed : control.hovered ? Theme.surfaceAlt : "transparent")
            : (control.down ? Theme.photoPlateHeld : control.hovered ? Theme.photoPlateHover : Theme.photoPlate)
    }
}
