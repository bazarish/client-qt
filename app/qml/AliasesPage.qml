// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    readonly property var wallet: session ? session.aliasWallet : ({})
    readonly property var held: session ? session.aliasHoldings : []
    readonly property string note: session ? session.aliasNote : ""
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice
    readonly property bool busy: session !== null && session.aliasBusy
    readonly property string query: filter.text.trim().toLowerCase()
    readonly property var shown: held.filter(row => root.query.length === 0
        || root.fullName(row).toLowerCase().indexOf(root.query) >= 0)

    x: 0
    y: 0
    width: parent ? parent.width : implicitWidth
    height: parent ? parent.height : implicitHeight
    margins: 0
    background: Rectangle { color: Theme.bg }

    function fullName(row) {
        return row.alias + (row.word.length > 0 ? "-" + row.word : "")
    }
    function refresh() {
        if (root.canAct) {
            root.session.refreshAliasWallet()
        }
    }

    onOpened: {
        filter.text = ""
        root.refresh()
    }

    AliasWalletWindow { id: walletWindow; session: root.session }
    AliasBuyWindow { id: buyWindow; session: root.session }
    AliasReceiveWindow { id: receiveWindow; session: root.session }
    AliasWindow { id: aliasWindow; session: root.session }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Aliases")
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
            Item {
                implicitWidth: refreshButton.implicitWidth
                implicitHeight: refreshButton.implicitHeight
                IconButton {
                    id: refreshButton
                    anchors.fill: parent
                    visible: !root.busy
                    iconName: "refresh"
                    tint: Theme.textDim
                    enabled: root.canAct
                    Accessible.name: qsTr("Check")
                    onClicked: root.refresh()
                }
                BeamSpinner {
                    anchors.centerIn: parent
                    width: refreshButton.implicitHeight / 2
                    height: width
                    beam: 2
                    color: Theme.textDim
                    visible: root.busy
                    running: root.busy
                }
            }
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: walletColumn.implicitHeight + 2 * Theme.contentInset
                radius: 10
                color: Theme.surface
                border.color: Theme.controlEdge
                ColumnLayout {
                    id: walletColumn
                    anchors.fill: parent
                    anchors.margins: Theme.contentInset
                    spacing: 8
                    Label {
                        text: qsTr("Wallet")
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Label {
                            text: qsTr("%1 USD").arg(root.wallet.balanceUsd !== undefined ? root.wallet.balanceUsd : "...")
                            color: Theme.text
                            font.pixelSize: Theme.fontLarge
                            Layout.fillWidth: true
                        }
                        MenuButton {
                            iconName: "plus"
                            text: qsTr("Top up")
                            enabled: root.canAct
                            onClicked: walletWindow.open()
                        }
                    }
                    Label {
                        visible: root.note.length > 0
                        text: root.note
                        color: Theme.warn
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                }
            }

            Label {
                text: qsTr("My aliases")
                color: Theme.text
                font.weight: Font.DemiBold
                Layout.fillWidth: true
                Layout.topMargin: 8
            }
            TextField {
                id: filter
                visible: root.held.length > 0
                Layout.fillWidth: true
                placeholderText: qsTr("Search")
                color: Theme.text
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }
            Repeater {
                model: root.shown
                delegate: Rectangle {
                    id: aliasRow
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: aliasColumn.implicitHeight + 2 * Theme.contentInset
                    radius: 10
                    color: rowHover.hovered ? Theme.surfaceAlt : Theme.surface
                    HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: {
                            aliasWindow.alias = aliasRow.modelData.alias
                            aliasWindow.open()
                        }
                    }
                    ColumnLayout {
                        id: aliasColumn
                        anchors.fill: parent
                        anchors.margins: Theme.contentInset
                        spacing: 2
                        Label {
                            text: "!" + root.fullName(aliasRow.modelData)
                            color: Theme.text
                            font.pixelSize: Theme.fontLarge
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: aliasRow.modelData.term + ", "
                                + (aliasRow.modelData.resolving ? qsTr("leads here") : qsTr("answers nobody"))
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }
            Label {
                visible: root.held.length === 0 || root.shown.length === 0
                text: root.held.length === 0 ? qsTr("No aliases yet") : qsTr("Nothing found")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                Layout.fillWidth: true
            }
            ButtonRow {
                Layout.fillWidth: true
                Layout.topMargin: 8
                MenuButton {
                    Layout.fillWidth: true
                    primary: true
                    iconName: "plus"
                    text: qsTr("Buy an alias")
                    enabled: root.canAct
                    onClicked: buyWindow.open()
                }
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Receive an alias")
                    enabled: root.canAct
                    onClicked: receiveWindow.open()
                }
            }
            AliasSyncNote { }
        }
    }
}
