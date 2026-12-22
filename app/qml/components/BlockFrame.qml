// Bazarish project (c) 2026
import QtQuick
import Bazarish

Rectangle {
    property bool pressed: false
    property bool hovered: false
    radius: Theme.radius
    color: pressed ? Theme.pressed : (hovered ? Theme.rowHover : Theme.surface)
    border.color: Theme.controlEdge
}
