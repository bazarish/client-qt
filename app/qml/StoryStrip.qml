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
    readonly property int kPlusBadge: 18
    readonly property int kCellWidth: 68
    readonly property int kPadding: 8
    readonly property int kNameLines: 1

    readonly property var groups: Stories.groups(root.session ? root.session.stories : [],
        App.storiesInBackground)
    readonly property var ownGroup: root.groups.length > 0 && root.groups[0].mine ? root.groups[0] : null

    implicitHeight: row.implicitHeight + 2 * root.kPadding

    function authorName(group) {
        return group.mine ? qsTr("My story") : (root.session ? root.session.contactName(group.author) : "")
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
        model: root.ownGroup ? root.groups : [{author: "", mine: true, stories: [], unseen: false}].concat(root.groups)
        delegate: Item {
            id: cell
            required property var modelData
            required property int index
            readonly property bool empty: cell.modelData.stories.length === 0
            width: root.kCellWidth
            height: row.height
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
                        visible: !cell.empty
                        border.width: root.kRing
                        border.color: cell.modelData.unseen ? Theme.accent : Theme.border2
                    }
                    Avatar {
                        anchors.centerIn: parent
                        size: root.kCircle
                        fingerprint: cell.modelData.mine ? (root.session ? root.session.fingerprint : "")
                            : cell.modelData.author
                    }
                    Rectangle {
                        visible: cell.modelData.mine
                        width: root.kPlusBadge
                        height: width
                        radius: width / 2
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        color: Theme.accent
                        border.width: root.kRing
                        border.color: Theme.bg
                        Icon {
                            anchors.centerIn: parent
                            name: "plus"
                            color: Theme.accentText
                            size: parent.width - 2 * root.kRing - 2
                        }
                        TapHandler { onTapped: root.publishRequested() }
                    }
                }
                Label {
                    id: nameLabel
                    Layout.alignment: Qt.AlignHCenter
                    Layout.maximumWidth: root.kCellWidth - 4
                    text: root.authorName(cell.modelData)
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                    maximumLineCount: root.kNameLines
                }
            }
            TapHandler {
                onTapped: {
                    if (cell.empty) {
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
