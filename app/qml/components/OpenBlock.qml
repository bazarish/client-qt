// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ItemDelegate {
    id: root
    property string detail: ""
    readonly property int kQuarterTurn: 90

    Layout.fillWidth: true
    padding: 12
    focusPolicy: Theme.pressFocus
    background: BlockFrame { pressed: root.down; hovered: root.hovered }
    contentItem: RowLayout {
        spacing: 8
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            Label {
                Layout.fillWidth: true
                text: root.text
                color: Theme.text
                elide: Text.ElideRight
            }
            Label {
                visible: root.detail.length > 0
                Layout.fillWidth: true
                text: root.detail
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
            }
        }
        Icon {
            name: "chevron"
            color: Theme.textDim
            rotation: root.mirrored ? root.kQuarterTurn : -root.kQuarterTurn
        }
    }
}
