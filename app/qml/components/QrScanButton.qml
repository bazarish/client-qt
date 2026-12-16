// Bazarish project (c) 2026
import QtQuick
import Bazarish

IconButton {
    id: button
    Accessible.name: qsTr("Scan a QR code")
    signal decoded(string text)
    iconName: "qr"
    onClicked: scan.open()
    QrScanSheet {
        id: scan
        onDecoded: function(text) { button.decoded(text) }
    }
}
