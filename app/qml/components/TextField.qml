// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls as Controls
import Bazarish

Controls.TextField {
    id: field
    inputMethodHints: App.hardwareKeyboard ? Qt.ImhNoPredictiveText : Qt.ImhNone
    color: Theme.text
    placeholderTextColor: Theme.textDim
    background: Rectangle {
        radius: 8
        color: Theme.control
        border.color: field.activeFocus ? Theme.accent : Theme.controlEdge
    }
    PhoneSelection { field: field }
}
