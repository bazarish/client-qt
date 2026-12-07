// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var components: []
    property int openedRow: -1

    onAboutToShow: {
        if (root.components.length === 0) {
            root.components = App.licenses()
        }
        root.openedRow = -1
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Licenses")
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
        }

        Hairline { }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.bottomMargin: Theme.radius
            clip: true
            model: root.components
            ScrollBar.vertical: ScrollBar {}

            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                readonly property bool opened: root.openedRow === row.index
                width: list.width
                height: rowColumn.implicitHeight + 2 * Theme.contentInset
                color: rowTap.pressed ? Theme.pressed : (rowHover.hovered ? Theme.rowHover : "transparent")

                TapHandler { id: rowTap; onTapped: root.openedRow = row.opened ? -1 : row.index }
                HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }

                ColumnLayout {
                    id: rowColumn
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: Theme.contentInset
                    spacing: 4
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        color: Theme.text
                        wrapMode: Text.Wrap
                    }
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.license
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                    }
                    Label {
                        Layout.fillWidth: true
                        Layout.topMargin: 6
                        visible: row.opened
                        text: row.opened ? row.modelData.text : ""
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }
}
