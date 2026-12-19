// Bazarish project (c) 2026
import QtQuick

Item {
    objectName: "videoCard"
    implicitWidth: 160
    implicitHeight: 90
    property var session: null
    property string e2eId
    property real size
    property string name
    property bool stored
    property string path
    property string peer
    property bool outgoing
    property bool fetching
    property string poster
    property bool sending
    property real progress
    property string stage
    property real room
    signal saveRequested()
    signal saveAsRequested()
    signal refused()
}
