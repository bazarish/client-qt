// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

// A Menu styles only the entries it creates; hand-written ones need their own look.
MenuItem {
    id: root
    focusPolicy: Theme.pressFocus
    property bool danger: false
    property string iconName: ""
    property int iconSize: Theme.iconInline
    readonly property int kIconGap: 8

    implicitWidth: label.implicitWidth + 28
        + (root.iconName.length > 0 ? root.iconSize + root.kIconGap : 0)
    readonly property int kRowPadding: 14
    readonly property int rowHeight: label.implicitHeight + kRowPadding
    // On a touch screen a line of text's height of air parts two entries, so a finger does not take the neighbour.
    readonly property int gap: App.mobile ? label.implicitHeight : 0
    implicitHeight: rowHeight + gap
    topInset: gap / 2
    bottomInset: gap / 2

    contentItem: Item {
        implicitHeight: label.implicitHeight
        // Level with the middle of the capitals, not with the line and its descent.
        Icon {
            id: glyph
            visible: root.iconName.length > 0
            name: root.iconName
            size: root.iconSize
            color: label.color
            anchors.left: parent.left
            anchors.leftMargin: 12
            y: label.y + label.baselineOffset + parent.capital.y + parent.capital.height / 2
                - height / 2
        }
        FontMetrics {
            id: capitals
            font: label.font
        }
        readonly property rect capital: capitals.tightBoundingRect("H")
        Label {
            id: label
            text: root.text
            color: root.menu === null ? "transparent"
                : !root.enabled ? root.menu.inkDim : (root.danger ? root.menu.inkDanger : root.menu.ink)
            verticalAlignment: Text.AlignVCenter
            anchors.left: root.iconName.length > 0 ? glyph.right : parent.left
            anchors.leftMargin: root.iconName.length > 0 ? root.kIconGap : 12
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    background: Rectangle {
        color: root.highlighted && root.menu !== null ? root.menu.fillHover : "transparent"
        radius: Theme.radiusSmall
    }
}
