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
    implicitWidth: root.waiting ? note.implicitWidth : balance.implicitWidth
    implicitHeight: root.waiting ? note.implicitHeight : balance.implicitHeight
    Label {
        id: balance
        visible: !root.waiting
        text: visible ? qsTr("%1 USD").arg(root.wallet.balanceUsd) : ""
        color: Theme.text
        font.pixelSize: Theme.fontLarge
    }
    AliasBusyNote {
        id: note
        busy: root.waiting
        width: parent.width
        anchors.verticalCenter: parent.verticalCenter
    }
}
