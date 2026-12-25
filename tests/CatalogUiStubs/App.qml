// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property bool lightTheme: true
    property bool mobile: false
    property int keyboardInset: 0
    property bool windowFocused: true
    property string aliasSigil: "!"
    property int maxGreetingBytes: 500
    function holdFeedback() {}
}
