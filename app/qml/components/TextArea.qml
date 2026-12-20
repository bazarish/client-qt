// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls as Controls
import Bazarish

Controls.TextArea {
    id: field
    inputMethodHints: App.hardwareKeyboard ? Qt.ImhNoPredictiveText : Qt.ImhNone
    color: Theme.text
    placeholderTextColor: Theme.textDim
    PhoneSelection { field: field }
}
