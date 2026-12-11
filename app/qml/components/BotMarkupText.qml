// Bazarish project (c) 2026
import QtQuick
import Bazarish

TextEdit {
    id: root
    property string source: ""
    readonly property string kSendScheme: "bz-send:"
    readonly property string kAliasScheme: "bz-alias:"
    readonly property string kCopyScheme: "bz-copy:"
    signal sendRequested(string text)
    signal aliasRequested(string alias)

    text: App.markupHtml(root.source, Theme.accent, Theme.surfaceAlt, Theme.bg, Theme.text)
    color: Theme.text
    readOnly: true
    selectByMouse: !App.mobile
    wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
    textFormat: TextEdit.RichText
    selectionColor: Theme.accent
    selectedTextColor: Theme.bg
    onLinkActivated: function(link) {
        if (link.startsWith(root.kSendScheme)) {
            root.sendRequested(decodeURIComponent(link.substring(root.kSendScheme.length)))
        } else if (link.startsWith(root.kAliasScheme)) {
            root.aliasRequested(decodeURIComponent(link.substring(root.kAliasScheme.length)))
        } else if (link.startsWith(root.kCopyScheme)) {
            App.copyText(decodeURIComponent(link.substring(root.kCopyScheme.length)))
            window.showToast(qsTr("Copied to clipboard"))
        } else if (App.isAppLink(link)) {
            App.openLink(link)
        } else {
            warning.ask(link)
        }
    }
    HoverHandler {
        cursorShape: root.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.IBeamCursor
    }
    LinkWarningDialog { id: warning }
}
