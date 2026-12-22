// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    readonly property bool busy: session !== null && session.aliasBusy
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice && !busy
    property bool asked: false
    property int takenUsd: 0
    property int storageUsd: 0
    readonly property var wallet: session ? session.aliasWallet : ({})
    hugsContent: true
    margins: Theme.spacing

    onAboutToShow: {
        root.asked = false
        root.takenUsd = 0
        root.storageUsd = 0
        takeCode.text = ""
    }

    Connections {
        target: root.session
        ignoreUnknownSignals: true
        function onAliasCodeReady(kind, code) {
            if (kind === "storage" && root.asked) {
                root.storageUsd = parseInt(code) || 0
            }
            if (kind === "taken" && root.asked) {
                root.asked = false
                root.takenUsd = parseInt(code) || 0
                takeCode.text = ""
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Receive into the wallet")
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            FormField {
                id: takeCode
                Layout.fillWidth: true
                label: qsTr("Transfer code")
                inputField.inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }
            BotHint {
                visible: root.wallet.ready === false && root.takenUsd === 0
                text: visible ? qsTr("A transfer above %1 USD pays %1 USD once for the wallet storage, which syncs the wallet between devices").arg(root.wallet.storageFeeUsd) : ""
            }
            MenuButton {
                Layout.fillWidth: true
                positive: true
                text: qsTr("Receive")
                enabled: root.canAct && takeCode.displayText.trim().length > 0
                onClicked: {
                    root.asked = true
                    root.takenUsd = 0
                    root.storageUsd = 0
                    root.session.takeAliasTokens(takeCode.displayText)
                }
            }
            Label {
                visible: root.takenUsd > 0
                text: qsTr("%1 USD received").arg(root.takenUsd)
                color: Theme.success
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            BotHint {
                visible: root.storageUsd > 0
                text: qsTr("%1 USD paid for the wallet storage").arg(root.storageUsd)
            }
            AliasBusyNote { busy: root.busy }
        }
    }
}
