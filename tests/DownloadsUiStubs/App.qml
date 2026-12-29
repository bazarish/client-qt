// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property var updateFile: ({})
    property var updateDownload: ({})
    property int updateStops: 0
    function stopUpdate() { updateStops += 1; updateDownload = ({}) }
    property var updateFetched: []
    function fetchUpdate(place) { updateFetched = updateFetched.concat([String(place)]) }
    property int updateUses: 0
    function useUpdate() { updateUses += 1 }
    property bool lightTheme: true
    property bool mobile: false
    property int keyboardInset: 0
    function humanBytes(bytes) {
        const units = ["B", "KB", "MB", "GB", "TB"]
        let unit = 0
        while (bytes >= 1024 && unit < units.length - 1) {
            bytes /= 1024
            ++unit
        }
        return (unit === 0 ? bytes : bytes.toFixed(bytes < 10 ? 1 : 0)) + " " + units[unit]
    }
    function copyText(text) {}
}
