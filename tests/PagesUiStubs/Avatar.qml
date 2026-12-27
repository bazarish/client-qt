// Bazarish project (c) 2026
import QtQuick
import Bazarish
Rectangle {
    property string fingerprint: ""
    property string account: ""
    property string kind: ""
    property bool enlargeable: false
    property int size: 40
    implicitWidth: size
    implicitHeight: size
    radius: size / 2
    color: Theme.green
}
