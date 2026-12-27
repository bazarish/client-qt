// Bazarish project (c) 2026
import QtQuick
import Bazarish

Rectangle {
    id: root
    property real share: 0
    property color fill: Theme.greenFill
    property bool animated: false
    readonly property int kThickness: 4
    readonly property int kGrowMs: 120

    implicitHeight: root.kThickness
    radius: height / 2
    color: Theme.deep
    Rectangle {
        anchors.left: parent.left
        width: Math.max(0, Math.min(1, root.share)) * parent.width
        height: parent.height
        radius: height / 2
        color: root.fill
        Behavior on width {
            enabled: root.animated
            NumberAnimation { duration: root.kGrowMs }
        }
    }
}
