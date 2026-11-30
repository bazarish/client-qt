// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property bool lightTheme: true
    property bool mobile: false
    property int keyboardInset: 0
    function humanBytes(bytes) { return bytes >= 1048576 ? (bytes / 1048576).toFixed(1) + " MB" : bytes + " B" }
    function copyText(text) {}
}
