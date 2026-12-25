// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property bool listed: false
    readonly property int kRows: 4
    readonly property int kRowHeight: 48
    readonly property int kFieldHeight: 36
    readonly property var kShares: [0.55, 0.4, 0.65, 0.35]
    readonly property int kLabelWidth: 120
    spacing: 8

    Repeater {
        model: root.kRows
        delegate: ColumnLayout {
            id: entry
            required property int index
            Layout.fillWidth: true
            spacing: 8
            Bone {
                visible: !root.listed
                Layout.topMargin: 4
                Layout.preferredWidth: root.kLabelWidth
            }
            BlockFrame {
                Layout.fillWidth: true
                implicitHeight: root.listed ? root.kRowHeight : root.kFieldHeight
                Bone {
                    x: 12
                    anchors.verticalCenter: parent.verticalCenter
                    width: (parent.width - 2 * x) * root.kShares[entry.index]
                }
            }
        }
    }
}
