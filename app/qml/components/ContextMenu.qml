// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

Menu {
    id: root
    margins: Theme.spacing
    property bool overDark: !Theme.light
    readonly property color fill:      overDark ? "#ffffff" : "#1b2026"
    readonly property color fillHover: overDark ? "#dfe5e0" : "#333a40"
    readonly property color edge:      overDark ? "#a3ada5" : "#5f6c77"
    readonly property color ink:       overDark ? "#16191c" : "#d7dbd8"
    readonly property color inkDim:    overDark ? "#5d665f" : "#9ea59e"
    readonly property color inkDanger: overDark ? "#c0261f" : "#ff7a74"
    // On a phone the menu leaves the focus where it was, so an open keyboard stays open.
    focus: !App.mobile
    // A tap outside only closes the menu; passed through, it opened the menu or a picker again.
    modal: true
    dim: false

    implicitWidth: {
        let widest = 0
        for (let i = 0; i < count; ++i) {
            const entry = itemAt(i)
            if (entry && entry.visible) {
                widest = Math.max(widest, entry.implicitWidth)
            }
        }
        return Math.max(kMinimumWidth, widest)
    }
    readonly property int kMinimumWidth: 132

    background: Rectangle {
        color: root.fill
        radius: Theme.radiusSmall
        border.color: root.edge
        border.width: 1
    }

}
