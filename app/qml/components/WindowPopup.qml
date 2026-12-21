// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

Popup {
    id: root
    property int preferredWidth: Theme.windowWidth
    // The window this one replaced; back reopens it.
    property var returnTo: null
    property var returnToWhenClosed: null
    property bool backStaysInside: false
    property bool returning: false
    // Not activeFocus: a closing dialog hands the focus back while its keyboard is still up.
    readonly property bool typing: {
        const field = root.contentItem ? root.contentItem.Window.activeFocusItem : null
        if (!field || field.readOnly || !(field instanceof TextInput || field instanceof TextEdit)) {
            return false
        }
        for (let at = field; at; at = at.parent) {
            if (at === root.contentItem) {
                return true
            }
        }
        return false
    }

    // Every window opens at its top, wherever it was left the last time.
    function scrollToTop(item) {
        if (item instanceof Flickable) {
            item.contentY = item.originY
        }
        for (const child of item.children) {
            root.scrollToTop(child)
        }
    }
    onAboutToShow: root.scrollToTop(root.contentItem)

    function openFrom(parentWindow) {
        root.returnTo = parentWindow
        root.open()
    }
    function goBack() {
        const back = root.returnTo
        root.close()
        if (back) {
            back.returning = true
            back.returnTo = back.returnToWhenClosed
            back.open()
        }
    }

    closePolicy: root.returnTo ? Popup.CloseOnPressOutside : Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onClosed: {
        root.returnToWhenClosed = root.returnTo
        root.returnTo = null
        root.returning = false
    }

    parent: Overlay.overlay
    bottomMargin: Math.max(0, root.margins) + (root.typing ? App.keyboardInset : 0)
    readonly property real room: parent ? parent.height - root.bottomMargin : 0
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: Math.max(0, Math.round((root.room - height) / 2))
    modal: true
    focus: true
    width: Math.min(root.preferredWidth, parent ? parent.width - Theme.windowSideRoom : root.preferredWidth)
    property bool hugsContent: false
    height: !parent ? implicitHeight
        : root.hugsContent ? Math.min(root.room - Theme.windowTopRoom, implicitHeight)
        : root.room - Theme.windowTopRoom
    padding: 0
    background: DialogFrame { }

    Shortcut {
        sequences: [StandardKey.Cancel, "Back"]
        enabled: root.opened && root.returnTo !== null && !root.backStaysInside
        onActivated: root.goBack()
    }
}
