// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var pictures: []
    property real room: 0
    signal pictureRequested(var item)

    readonly property int kWideRow: 3
    readonly property int kGap: 2
    readonly property real kSingleAspect: 0.75

    readonly property var rows: {
        const n = root.pictures.length
        if (n <= 2) {
            return n === 0 ? [] : [n]
        }
        if (n === 3) {
            return [1, 2]
        }
        if (n === 4) {
            return [2, 2]
        }
        const shape = []
        const rest = n % root.kWideRow
        if (rest > 0) {
            shape.push(rest)
        }
        for (let i = 0; i < Math.floor(n / root.kWideRow); ++i) {
            shape.push(root.kWideRow)
        }
        return shape
    }

    spacing: root.kGap

    Repeater {
        model: root.rows.length
        delegate: RowLayout {
            id: band
            required property int index
            readonly property int count: root.rows[band.index]
            readonly property int first: {
                let start = 0
                for (let i = 0; i < band.index; ++i) {
                    start += root.rows[i]
                }
                return start
            }
            readonly property real side: (root.room - (band.count - 1) * root.kGap) / band.count
            spacing: root.kGap
            Repeater {
                model: band.count
                delegate: Rectangle {
                    id: tile
                    required property int index
                    readonly property var item: root.pictures[band.first + tile.index]
                    Layout.preferredWidth: band.side
                    Layout.preferredHeight: root.pictures.length === 1
                        ? Math.round(band.side * root.kSingleAspect) : band.side
                    radius: Theme.radiusSmall
                    color: Theme.deep
                    clip: true
                    Image {
                        anchors.fill: parent
                        visible: tile.item.hasPicture && status === Image.Ready
                        source: tile.item.hasPicture
                            ? "image://picture/" + tile.item.e2eId + "?v=" + tile.item.pictureVersion : ""
                        asynchronous: true
                        fillMode: Image.PreserveAspectCrop
                        sourceSize.width: band.side * 2
                        onStatusChanged: {
                            if (status === Image.Error && root.session) {
                                root.session.refillPicture(tile.item.e2eId)
                            }
                        }
                    }
                    TapHandler { onTapped: root.pictureRequested(tile.item) }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
            }
        }
    }
}
