// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property string title
    property color titleColor: Theme.green
    property bool showBack: false
    property bool showClose: true
    property bool busy: false
    property string crumbs: ""
    default property alias tools: tools.data
    signal backClicked()
    signal closeClicked()

    spacing: 0
    Layout.fillWidth: true

    RowLayout {
        Layout.fillWidth: true
        Layout.margins: Theme.headerInset
        Layout.minimumHeight: Theme.headerRowHeight
        spacing: 8
        IconButton {
            Accessible.name: qsTr("Back")
            visible: root.showBack
            iconName: "back"
            onClicked: root.backClicked()
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label {
                visible: root.crumbs.length > 0
                Layout.fillWidth: true
                text: root.crumbs
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideMiddle
            }
            Label {
                Layout.fillWidth: true
                text: root.title
                color: root.titleColor
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
            }
        }
        RowLayout {
            id: tools
            spacing: 8
        }
        IconButton {
            Accessible.name: qsTr("Close")
            visible: root.showClose
            iconName: "close"
            onClicked: root.closeClicked()
        }
    }
    Hairline {
        BusyLine {
            y: parent.height - height
            z: 1
            width: parent.width
            height: implicitHeight
            busy: root.busy
        }
    }
}
