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
    readonly property int kNameGap: 4
    readonly property int kNameFont: Theme.fontTiny
    readonly property int cellWidth: Math.max(root.kCellWidth, Math.ceil(publishMetrics.advanceWidth) + 2 * root.kNameGap)
    readonly property int kPadding: 8
    readonly property int kNameLines: 1
    readonly property int kWheelNotch: 120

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
        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: event => {
                if (Math.abs(event.angleDelta.y) <= Math.abs(event.angleDelta.x)) {
                    event.accepted = false
                    return
                }
                const least = row.originX - row.leftMargin
                const most = Math.max(least, row.originX + row.contentWidth + row.rightMargin - row.width)
                row.contentX = Math.max(least, Math.min(most,
                    row.contentX - event.angleDelta.y / root.kWheelNotch * root.cellWidth))
            }
        }
        model: [{add: true, author: "", mine: false, stories: [], unseen: false}].concat(root.groups)
        delegate: Item {
            id: cell
            required property var modelData
            required property int index
            readonly property bool add: cell.modelData.add === true
            width: root.cellWidth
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
                    StoryRing {
                        anchors.fill: parent
                        visible: !cell.add
                        thickness: root.kRing
                        stories: cell.modelData.stories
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
                    Layout.maximumWidth: root.cellWidth - 2 * root.kNameGap
                    text: cell.add ? qsTr("Publish") : root.authorName(cell.modelData)
                    color: cell.add ? Theme.green : Theme.textDim
                    font.pixelSize: root.kNameFont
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
    FontMetrics { id: nameMetrics; font.pixelSize: root.kNameFont }
    TextMetrics { id: publishMetrics; font.pixelSize: root.kNameFont; text: qsTr("Publish") }
}
