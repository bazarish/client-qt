// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    readonly property var wallet: session ? session.aliasWallet : ({})
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice
    readonly property int kBuyYears: 1
    readonly property string typed: buyName.displayText.trim()
    readonly property string problem: session && typed.length > 0 ? session.aliasProblem(typed) : ""
    readonly property int price: session && typed.length > 0 && problem.length === 0
        ? session.aliasPriceUsd(typed) : 0
    hugsContent: true
    margins: Theme.spacing
    onOpened: buyName.text = ""

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Buy an alias")
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            FormField {
                id: buyName
                Layout.fillWidth: true
                label: qsTr("Alias, with a word after a dash if wanted")
                placeholder: qsTr("name or name-word")
                inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }
            Label {
                visible: text.length > 0
                color: root.problem.length > 0 ? Theme.warn : Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
                text: root.problem.length > 0 ? root.problem
                    : (root.price > 0 ? qsTr("%1 USD a year").arg(root.price) : "")
            }
            Label {
                text: qsTr("Wallet: %1 USD").arg(root.wallet.balanceUsd !== undefined ? root.wallet.balanceUsd : "...")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                Layout.fillWidth: true
            }
            MenuButton {
                Layout.fillWidth: true
                primary: true
                text: qsTr("Buy for one year")
                enabled: root.canAct && root.price > 0 && root.wallet.balanceUsd !== undefined
                    && root.wallet.balanceUsd >= root.price
                onClicked: {
                    root.session.buyAlias(buyName.displayText, root.kBuyYears)
                    root.close()
                }
            }
            AliasSyncNote { }
        }
    }
}
