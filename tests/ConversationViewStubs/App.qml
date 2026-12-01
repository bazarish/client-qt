// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property bool mobile: false; property int unreadElsewhere: 0; property bool uiLocked: false; property bool inFront: true
    function humanBytes(bytes) { return bytes + " B" }
}
