// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Dialog {
    id: root
    property string fingerprint: ""
    signal confirmed()

    function ask(serverFingerprint) {
        root.fingerprint = serverFingerprint
        root.open()
    }

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
    background: DialogFrame { }
    header: WindowHeader {
        title: qsTr("Use this server?")
        showClose: false
    }
    footer: DialogButtons {
        acceptText: qsTr("Use")
        rejectText: qsTr("Cancel")
        onRejected: root.close()
        onAccepted: {
            root.close()
            root.confirmed()
        }
    }
    contentItem: Label {
        wrapMode: Text.Wrap
        color: Theme.text
        padding: 14
        text: qsTr("You can start using the new server %1. The former server then automatically stops serving your public I2P address and receiving incoming mail. The account's other devices are also told to connect to the new server.")
            .arg((root.fingerprint.match(/.{1,4}/g) || []).join(" "))
    }
}
