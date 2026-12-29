// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

Rectangle {
    id: root
    signal tapped()

    readonly property int kPadding: 4
    readonly property int kSideMargin: 12
    readonly property int kCrossWidth: 40
    readonly property int kCrossSize: 12

    visible: App.updateVersion.length > 0
    implicitHeight: line.implicitHeight + 2 * root.kPadding
    color: Theme.greenFill

    TapHandler { onTapped: root.tapped() }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    Label {
        id: line
        anchors.left: parent.left
        anchors.right: dismiss.left
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: root.kSideMargin
        horizontalAlignment: Text.AlignLeft
        text: qsTr("Update to %1 is available").arg(App.updateVersion)
        color: Theme.greenInk
        font.pixelSize: Theme.fontSmall
        font.weight: Font.DemiBold
        elide: Text.ElideRight
        Accessible.role: Accessible.Button
        Accessible.name: text
    }
    IconButton {
        id: dismiss
        objectName: "dismissUpdate"
        anchors.right: parent.right
        width: root.kCrossWidth
        height: root.height
        padding: 0
        iconName: "close"
        iconSize: root.kCrossSize
        tint: Theme.greenInk
        Accessible.name: qsTr("Close")
        background: Rectangle {
            color: dismiss.down ? Theme.greenFillDown : dismiss.hovered ? Theme.greenFillHover : "transparent"
        }
        onClicked: App.dismissUpdate()
    }
}
