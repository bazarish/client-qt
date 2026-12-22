// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var wallet: ({})
    property bool canAct: false
    readonly property int feeUsd: wallet.storageFeeUsd !== undefined ? wallet.storageFeeUsd : 0
    signal asked()

    visible: root.wallet.ready === false && root.wallet.balanceUsd > 0
    Layout.fillWidth: true
    spacing: 8

    BotHint { text: qsTr("The wallet storage syncs the wallet between devices. Without it the wallet is kept only here.") }
    MenuButton {
        Layout.fillWidth: true
        text: qsTr("Create the wallet storage for %1 USD").arg(root.feeUsd)
        enabled: root.canAct && root.wallet.balanceUsd >= root.feeUsd
        onClicked: root.asked()
    }
}
