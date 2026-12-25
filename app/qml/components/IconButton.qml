// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

Button {
    id: control
    focusPolicy: Theme.pressFocus
    flat: true
    hoverEnabled: true
    property color tint: Theme.text
    property string iconName: ""
    property real shrink: 1
    property real iconSize: 18 * control.shrink
    property real iconWeight: 2
    property bool working: false
    implicitWidth: 40 * control.shrink
    implicitHeight: 40 * control.shrink
    contentItem: Item {
        BeamSpinner {
            anchors.centerIn: parent
            width: Theme.iconInline
            height: Theme.iconInline
            visible: control.working
            beam: 2
            color: control.tint
        }
        Icon {
            visible: !control.working
            anchors.centerIn: parent
            name: control.iconName
            color: control.tint
            size: control.iconSize
            weight: control.iconWeight
        }
    }
    background: Rectangle {
        radius: 8
        color: control.down ? Theme.pressed : (control.hovered ? Theme.surfaceAlt : "transparent")
    }
    MouseArea {
        anchors.fill: parent
        visible: control.working
    }
}
