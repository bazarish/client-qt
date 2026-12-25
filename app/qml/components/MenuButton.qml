// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

Button {
    id: control
    focusPolicy: Theme.pressFocus
    hoverEnabled: true
    property bool danger: false
    property bool positive: false
    property bool primary: false
    property bool green: false
    readonly property bool filled: (primary || green) && enabled
    readonly property real kDisabledOpacity: 0.4
    opacity: enabled ? 1 : kDisabledOpacity
    property string iconName: ""
    property real iconSize: Theme.iconInline
    property bool working: false
    leftPadding: 14
    rightPadding: 14
    background: Rectangle {
        radius: Theme.radiusSmall
        color: control.filled && control.green
            ? (control.down ? Theme.greenFillDown : (control.hovered ? Theme.greenFillHover : Theme.greenFill))
            : control.filled
            ? (control.down ? Theme.accentDown : (control.hovered ? Theme.accentHover : Theme.accent))
            : control.positive ? Theme.bubbleOut
            : (control.down ? Theme.pressed : (control.hovered ? Theme.controlHover : Theme.control))
        border.width: 1
        border.color: control.filled ? (control.green ? Theme.greenFill : Theme.accent)
            : control.positive ? Theme.green
            : (control.hovered ? (control.danger ? Theme.danger : Theme.green)
                               : (control.danger ? Theme.danger : Theme.controlEdge))
        Behavior on color { ColorAnimation { duration: 120 } }
        Behavior on border.color { ColorAnimation { duration: 120 } }
    }
    contentItem: IconLabel {
        name: control.iconName
        color: !control.enabled ? Theme.textDim
            : control.filled ? (control.green ? Theme.greenInk : Theme.accentText)
            : (control.positive ? Theme.green : (control.danger ? Theme.danger : Theme.text))
        available: control.availableWidth
        iconSize: control.iconSize
        working: control.working
        opacity: control.working && control.iconName.length === 0 ? 0 : 1
    }
    BeamSpinner {
        anchors.centerIn: parent
        width: Theme.iconInline
        height: Theme.iconInline
        visible: control.working && control.iconName.length === 0
        beam: 2
        color: control.contentItem.color
    }
    MouseArea {
        anchors.fill: parent
        visible: control.working
    }
}
