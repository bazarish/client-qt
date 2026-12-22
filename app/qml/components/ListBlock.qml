// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

BlockFrame {
    id: root
    default property alias content: body.data
    property alias spacing: body.spacing
    readonly property int kPadding: 12

    Layout.fillWidth: true
    implicitHeight: body.implicitHeight + 2 * root.kPadding

    ColumnLayout {
        id: body
        anchors.fill: parent
        anchors.margins: root.kPadding
        spacing: 4
    }
}
