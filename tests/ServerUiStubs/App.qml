// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property bool lightTheme: true
    property bool mobile: false
    property int keyboardInset: 0
    property bool windowFocused: true
    property bool inFront: true
    property bool cameraSupported: false
    property var camera: null
    property bool clipboardOffersPaste: false
    property string aliasSigil: "!"
    property int maxGreetingBytes: 100
    signal accountClosed(string id)
    signal avatarPicked(string uri)
    signal avatarPickFailed(string reason)
    function holdFeedback() {}
    function holdSelection() {}
    function copyText(text) {}
    function markupHtml(text) { return text.replace(/\n/g, "<br>") }
    function isAppLink(link) { return false }
    function openLink(link) {}
    function humanBytes(bytes) { return bytes + " B" }
    function humanUptime(seconds) { return seconds + " s" }
}
