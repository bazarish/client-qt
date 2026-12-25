// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ScrollView {
    id: root
    default property alias content: column.data
    property real inset: 0
    property real columnWidth: availableWidth - 2 * inset
    property bool centered: false
    property bool ready: true
    property bool settled: true
    property bool listed: false
    property real coveredBelow: 0
    contentWidth: availableWidth
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    contentHeight: root.ready ? column.height + 2 * inset + root.coveredBelow : 0
    clip: true

    readonly property Item focusedItem: Window.activeFocusItem
    onFocusedItemChanged: revealFocused()
    onAvailableHeightChanged: revealFocused()

    function revealFocused() {
        let inside = false
        for (let up = root.focusedItem; up; up = up.parent) {
            if (up === column) {
                inside = true
                break
            }
        }
        if (!inside) {
            return
        }
        const flick = root.contentItem
        const top = root.focusedItem.mapToItem(column, 0, 0).y
        const bottom = top + root.focusedItem.height
        if (top < flick.contentY) {
            flick.contentY = top
        } else if (bottom > flick.contentY + flick.height) {
            flick.contentY = bottom - flick.height
        }
    }

    Loader {
        active: !root.ready
        x: column.x
        y: root.inset
        width: column.width
        sourceComponent: Bones { listed: root.listed }
    }
    ColumnLayout {
        id: column
        opacity: root.ready ? 1 : 0
        enabled: root.ready && root.settled
        spacing: root.spacing
        width: root.columnWidth
        x: (root.availableWidth - width) / 2
        y: root.centered ? Math.max(root.inset, (root.availableHeight - height) / 2) : root.inset
    }
}
