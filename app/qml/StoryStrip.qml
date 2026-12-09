// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish
import "Stories.js" as Stories

Item {
    id: root
    property var session: null
    signal publishRequested()
    signal opened(var groups, int index)

    readonly property int kCircle: 52
    readonly property int kRing: 2
    readonly property int kRingGap: 2
    readonly property int kPlusIcon: 22
    readonly property int kCellWidth: 68
    readonly property int kPadding: 8
    readonly property int kNameLines: 1

    readonly property var groups: Stories.groups(root.session ? root.session.stories : [],
        App.storiesInBackground)

    implicitHeight: row.implicitHeight + 2 * root.kPadding

    function authorName(group) {
        return group.mine ? qsTr("Me") : (root.session ? root.session.contactName(group.author) : "")
    }

    ListView {
        id: row
        anchors.fill: parent
        anchors.topMargin: root.kPadding
        anchors.bottomMargin: root.kPadding
        orientation: ListView.Horizontal
        implicitHeight: root.kCircle + 2 * (root.kRing + root.kRingGap) + nameMetrics.height + root.kPadding
        clip: true
        leftMargin: root.kPadding
        rightMargin: root.kPadding
        boundsBehavior: Flickable.StopAtBounds
        model: [{add: true, author: "", mine: false, stories: [], unseen: false}].concat(root.groups)
        delegate: Item {
            id: cell
            required property var modelData
            required property int index
            readonly property bool add: cell.modelData.add === true
            width: root.kCellWidth
            height: row.height
            Accessible.role: Accessible.Button
            Accessible.name: cell.add ? qsTr("New story") : root.authorName(cell.modelData)
            ColumnLayout {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 4
                Item {
                    Layout.alignment: Qt.AlignHCenter
                    implicitWidth: root.kCircle + 2 * (root.kRing + root.kRingGap)
                    implicitHeight: implicitWidth
                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: "transparent"
                        visible: !cell.add
                        border.width: root.kRing
                        border.color: cell.modelData.unseen ? Theme.green : Theme.border2
                    }
                    Avatar {
                        visible: !cell.add
                        anchors.centerIn: parent
                        size: root.kCircle
                        fingerprint: cell.modelData.mine ? (root.session ? root.session.fingerprint : "")
                            : cell.modelData.author
                    }
                    Rectangle {
                        visible: cell.add
                        anchors.centerIn: parent
                        width: root.kCircle
                        height: width
                        radius: width / 2
                        color: Theme.surfaceAlt
                        border.width: root.kRing
                        border.color: Theme.green
                        Icon {
                            anchors.centerIn: parent
                            name: "plus"
                            color: Theme.green
                            size: root.kPlusIcon
                        }
                    }
                }
                Label {
                    id: nameLabel
                    Layout.alignment: Qt.AlignHCenter
                    Layout.maximumWidth: root.kCellWidth - 4
                    text: cell.add ? "" : root.authorName(cell.modelData)
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                    maximumLineCount: root.kNameLines
                }
            }
            TapHandler {
                onTapped: {
                    if (cell.add) {
                        root.publishRequested()
                        return
                    }
                    const at = root.groups.findIndex(group => group.author === cell.modelData.author
                        && group.mine === cell.modelData.mine)
                    root.opened(root.groups, at)
                }
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
    }
    FontMetrics { id: nameMetrics; font.pixelSize: Theme.fontSmall }
}
