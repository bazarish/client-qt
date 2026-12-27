// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property bool lightTheme: true
    property var session: null
    property bool mobile: false
    property int keyboardInset: 0
    property bool uiLockEnabled: false
    property bool windowFocused: true
    property bool clipboardOffersPaste: false
    property string copied: ""
    property string aliasSigil: "!"
    function holdFeedback() {}
    function copyText(text) { copied = text }
    function lockUi() {}
}
