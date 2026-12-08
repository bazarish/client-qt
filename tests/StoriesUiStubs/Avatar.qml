// Bazarish project (c) 2026
import QtQuick
Rectangle {
    property string fingerprint
    property real size
    property string kind
    implicitWidth: size
    implicitHeight: size
    width: size
    height: size
    radius: size / 2
    color: fingerprint === "fp-bob" ? "#e9a23b" : fingerprint === "fp-carol" ? "#5b8def"
        : fingerprint === "fp-dan" ? "#8bc34a" : "#9c7bd1"
    Text {
        anchors.centerIn: parent
        text: fingerprint.length > 3 ? fingerprint.charAt(3).toUpperCase() : "M"
        color: "white"
        font.pixelSize: parent.size / 2
    }
}
