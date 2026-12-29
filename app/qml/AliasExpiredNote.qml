// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

RowLayout {
    id: root
    property var session: null
    readonly property var wallet: session ? session.aliasWallet : ({})
    readonly property int expiredUsd: wallet.expiredUsd !== undefined ? wallet.expiredUsd : 0

    visible: root.expiredUsd > 0
    Layout.fillWidth: true
    spacing: 8

    Label {
        Layout.fillWidth: true
        text: qsTr("%1 USD expired: the wallet was offline for too long").arg(root.expiredUsd)
        color: Theme.warn
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
    }
    IconButton {
        objectName: "forgetExpired"
        iconName: "close"
        Accessible.name: qsTr("Close")
        onClicked: root.session.forgetExpiredAliasTokens()
    }
}
