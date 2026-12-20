// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Item {
    id: root
    property var session: null
    readonly property var wallet: session ? session.aliasWallet : ({})
    readonly property bool waiting: wallet.balanceUsd === undefined || (session !== null && session.aliasWalletChecking)
    implicitWidth: balance.implicitWidth
    implicitHeight: balance.implicitHeight
    Label {
        id: balance
        visible: !root.waiting
        text: visible ? qsTr("%1 USD").arg(root.wallet.balanceUsd) : ""
        color: Theme.text
        font.pixelSize: Theme.fontLarge
    }
    BeamSpinner {
        visible: root.waiting
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.iconInline
        height: Theme.iconInline
        beam: 2
        color: Theme.textDim
        running: root.waiting
    }
}
