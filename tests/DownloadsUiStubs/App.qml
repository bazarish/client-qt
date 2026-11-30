// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property bool mobile: false
    property int keyboardInset: 0
    function humanBytes(bytes) { return bytes + " B" }
}
