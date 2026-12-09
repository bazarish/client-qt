// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property string alias: ""
    readonly property var holding: {
        const held = session ? session.aliasHoldings : []
        for (const row of held) {
            if (row.alias === root.alias) {
                return row
            }
        }
        return null
    }
    readonly property bool busy: session !== null && session.aliasBusy
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice && !busy
    readonly property int kRenewYears: 1
    property string offerCode: ""
    property string offerFor: ""
    hugsContent: true
    margins: Theme.spacing
    onOpened: {
        if (root.offerFor !== root.alias) {
            root.offerCode = ""
            root.offerFor = ""
            offerReceiving.text = ""
        }
    }
    onHoldingChanged: {
        if (root.opened && root.holding === null) {
            root.close()
        }
    }

    Connections {
        target: root.session
        ignoreUnknownSignals: true
        function onAliasCodeReady(kind, code) {
            if (kind !== "receive") {
                root.offerCode = code
                root.offerFor = root.alias
            }
        }
    }

    component Hint: Label {
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.holding ? "!" + root.holding.alias
                + (root.holding.word.length > 0 ? "-" + root.holding.word : "") : ""
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            Label {
                text: root.holding ? root.holding.term : ""
                color: Theme.text
                Layout.fillWidth: true
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    text: qsTr("Leads to this account")
                    color: Theme.text
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Toggle {
                    checked: root.holding !== null && root.holding.resolving
                    enabled: root.canAct
                    onToggled: root.session.setAliasBinding(root.alias, checked)
                }
            }
            MenuButton {
                Layout.fillWidth: true
                text: qsTr("Renew for a year")
                enabled: root.canAct
                onClicked: root.session.renewAlias(root.alias)
            }

            Hairline { Layout.topMargin: 8 }
            Label {
                text: qsTr("Give away")
                color: Theme.text
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Hint {
                text: qsTr("The receiver sends a receiving code, the offer code made from it hands the alias over")
            }
            FormField {
                id: offerReceiving
                Layout.fillWidth: true
                label: qsTr("Receiving code")
            }
            MenuButton {
                Layout.fillWidth: true
                danger: true
                text: qsTr("Make an offer code")
                enabled: root.canAct && offerReceiving.displayText.trim().length > 0
                onClicked: root.session.offerAlias(root.alias, offerReceiving.displayText)
            }
            AliasCodeBox { code: root.offerCode }
            AliasBusyNote { busy: root.busy }
            AliasSyncNote { }
        }
    }
}
