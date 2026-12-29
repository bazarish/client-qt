// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Rectangle {
    id: root
    signal tapped()

    readonly property int kSideMargin: 12

    visible: App.updateVersion.length > 0
    implicitHeight: line.implicitHeight
    color: Theme.greenFill

    RowLayout {
        id: line
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 0
        Label {
            Layout.fillWidth: true
            Layout.fillHeight: true
            leftPadding: root.kSideMargin
            rightPadding: root.kSideMargin
            horizontalAlignment: Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
            text: qsTr("Update available")
            color: Theme.greenInk
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            Accessible.role: Accessible.Button
            Accessible.name: text
            TapHandler { onTapped: root.tapped() }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
        IconButton {
            id: dismiss
            objectName: "dismissUpdate"
            iconName: "close"
            tint: Theme.greenInk
            Accessible.name: qsTr("Close")
            background: Rectangle {
                color: dismiss.down ? Theme.greenFillDown : dismiss.hovered ? Theme.greenFillHover : "transparent"
            }
            onClicked: App.dismissUpdate()
        }
    }
}
