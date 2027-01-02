// Bazarish project (c) 2027
import QtQuick
import QtQuick.Layouts
import Bazarish

Image {
    id: root
    property real room: 0
    signal opened()
    readonly property int kMaxEdge: 320
    readonly property real fit: implicitWidth > 0 && implicitHeight > 0
        ? Math.min(1, root.kMaxEdge / implicitWidth, root.kMaxEdge / implicitHeight, root.room / implicitWidth) : 0
    visible: status === Image.Ready
    asynchronous: true
    fillMode: Image.PreserveAspectFit
    Layout.preferredWidth: implicitWidth * root.fit
    Layout.preferredHeight: implicitHeight * root.fit
    sourceSize.width: root.kMaxEdge * 2
    TapHandler { onTapped: root.opened() }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
