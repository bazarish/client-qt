// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Dialog {
    id: root
    property string fingerprint: ""
    property bool sameServer: false
    property var addresses: []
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
        title: root.sameServer ? qsTr("Change the server's addresses?") : qsTr("Use this server?")
        showClose: false
    }
    footer: DialogButtons {
        acceptText: root.sameServer ? qsTr("Change") : qsTr("Use")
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
        text: root.sameServer
            ? qsTr("The link names other addresses for the account's server:\n%1").arg(root.addresses.join("\n"))
            : qsTr("You can start using the new server %1. The former server then automatically stops serving your public I2P address and receiving incoming mail. The account's other devices are also told to connect to the new server.")
                .arg((root.fingerprint.match(/.{1,4}/g) || []).join(" "))
    }
}
