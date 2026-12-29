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
    property bool hardwareKeyboard: false
    property bool clipboardOffersPaste: false
    property bool uiLocked: false
    property bool uiLockEnabled: false
    property bool inFront: true
    property bool windowFocused: true
    property bool cameraSupported: false
    property string aliasSigil: "!"
    property int maxGreetingBytes: 100
    property string appVersion: "1"
    property string i2pdVersion: "2.59"
    property bool portable: false
    property string dataLocation: "/data"
    property bool storiesInBackground: false
    property bool storiesWifiOnly: false
    property bool updateCheck: true
    property string updateVersion: ""
    property var updateChangelog: ({})
    property var updatePackages: []
    function dismissUpdate() { updateVersion = "" }
    property bool notificationsEnabled: true
    property bool notificationText: true
    property bool systemNotifications: true
    property bool backgroundTasksVisible: true
    property bool screenCapture: false
    property bool canPickPictures: false
    property bool linksHandled: true
    property int activeOperations: 1
    property bool speakerOn: false
    property real ringLevel: 0
    property string ringingPeer: ""
    property string ringingPeerFingerprint: "fp"
    property string ringingAccount: "me"
    property string ringingAccountName: "Account"
    property var session: null
    property ListModel operations: ListModel { }
    signal accountClosed(string id)
    signal unlocked()
    signal microphoneRefused()
    signal cameraAnswered(bool granted)
    function holdFeedback() {}
    function holdSelection() {}
    function requestUnlocked() {}
    function setCallScreenShown(shown) {}
    function copyText(text) {}
    function isAppLink(link) { return false }
    function linksHtml(text) { return text }
    function humanBytes(bytes) {
        const units = ["B", "KB", "MB", "GB", "TB"]
        let unit = 0
        while (bytes >= 1024 && unit < units.length - 1) {
            bytes /= 1024
            ++unit
        }
        return (unit === 0 ? bytes : bytes.toFixed(bytes < 10 ? 1 : 0)) + " " + units[unit]
    }
    function cameraAllowed() { return true }
}
