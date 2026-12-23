// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property string currentId: ""
    readonly property int kCurrentEdge: 2
    readonly property int kSpinnerBox: 40
    readonly property var wallet: session ? session.aliasWallet : ({})
    readonly property var deposits: wallet.deposits ? wallet.deposits : []
    readonly property bool canAct: session !== null && session.connected && session.primaryDevice
        && !session.aliasBusy
    readonly property int kCopiedMs: 1500
    property var askedState: ({})
    property string removing: ""
    margins: Theme.spacing

    function askState(deposit) {
        if (root.askedState[deposit.id] !== undefined) {
            return
        }
        const asked = Object.assign({}, root.askedState)
        asked[deposit.id] = deposit.checks !== undefined ? deposit.checks : 0
        root.askedState = asked
        root.session.checkAliasDeposit(deposit.id)
    }
    function recheck(deposit) {
        if (root.pending(deposit)) {
            return
        }
        const asked = Object.assign({}, root.askedState)
        delete asked[deposit.id]
        root.askedState = asked
        root.askState(deposit)
    }
    function pending(deposit) {
        const asked = root.askedState[deposit.id]
        return asked !== undefined && (deposit.checks !== undefined ? deposit.checks : 0) === asked
    }

    onAboutToShow: root.askedState = ({})

    function choose(deposit) {
        if (deposit.id !== root.currentId) {
            root.session.chooseAliasDeposit(deposit.id)
        }
        root.close()
    }

    component CopyButton: IconButton {
        id: copyButton
        property string value: ""
        property bool copied: false
        iconName: copied ? "check" : "copy"
        tint: copied ? Theme.success : Theme.textDim
        Accessible.name: qsTr("Copy")
        onClicked: {
            App.copyText(copyButton.value)
            copyButton.copied = true
            copiedTimer.restart()
        }
        Timer { id: copiedTimer; interval: root.kCopiedMs; onTriggered: copyButton.copied = false }
    }

    Dialog {
        id: sure
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        focus: true
        width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
        background: DialogFrame { destructive: true }
        header: WindowHeader {
            title: qsTr("Delete the deposit?")
            showClose: false
        }
        contentItem: Label {
            text: qsTr("Payments to this address will no longer show in the wallet.")
            color: Theme.text
            wrapMode: Text.Wrap
        }
        footer: DialogButtons {
            acceptText: qsTr("Delete")
            danger: true
            onAccepted: sure.accept()
            onRejected: sure.reject()
        }
        onAccepted: root.session.removeAliasDeposit(root.removing)
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Deposits")
            onCloseClicked: root.close()
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            topMargin: Theme.contentInset
            bottomMargin: Theme.contentInset
            spacing: 8
            model: root.deposits
            ScrollBar.vertical: ScrollBar { }

            delegate: Item {
                id: depositRow
                required property var modelData
                width: ListView.view.width
                implicitHeight: depositCard.implicitHeight
                readonly property bool wanted: root.opened && !depositRow.modelData.known
                readonly property bool pending: root.pending(depositRow.modelData)
                readonly property bool empty: depositRow.modelData.known
                    && depositRow.modelData.leftoverMicroUsd === 0
                onWantedChanged: {
                    if (depositRow.wanted) {
                        root.askState(depositRow.modelData)
                    }
                }
                Component.onCompleted: {
                    if (depositRow.wanted) {
                        root.askState(depositRow.modelData)
                    }
                }
                Rectangle {
                    id: depositCard
                    x: Theme.contentInset
                    width: parent.width - 2 * Theme.contentInset
                    implicitHeight: rowColumn.implicitHeight + 2 * Theme.contentInset
                    radius: 10
                    color: Theme.surface
                    border.color: depositRow.modelData.id === root.currentId ? Theme.accent : Theme.controlEdge
                    border.width: depositRow.modelData.id === root.currentId ? root.kCurrentEdge : 1
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.choose(depositRow.modelData)
                    }
                    ColumnLayout {
                        id: rowColumn
                        anchors.fill: parent
                        anchors.margins: Theme.contentInset
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            MiddleElided {
                                full: depositRow.modelData.address
                                color: Theme.text
                                Layout.fillWidth: true
                            }
                            CopyButton { value: depositRow.modelData.address }
                            IconButton {
                                visible: !depositRow.pending
                                iconName: "refresh"
                                tint: Theme.textDim
                                enabled: root.session !== null && root.session.connected
                                Accessible.name: qsTr("Check")
                                onClicked: root.recheck(depositRow.modelData)
                            }
                            Item {
                                visible: depositRow.pending
                                implicitWidth: root.kSpinnerBox
                                implicitHeight: root.kSpinnerBox
                                BeamSpinner {
                                    anchors.centerIn: parent
                                    width: Theme.iconInline
                                    height: Theme.iconInline
                                    beam: 2
                                    color: Theme.textDim
                                    running: depositRow.pending
                                }
                            }
                            IconButton {
                                visible: depositRow.empty
                                iconName: "trash"
                                enabled: root.canAct
                                Accessible.name: qsTr("Delete")
                                onClicked: {
                                    root.removing = depositRow.modelData.id
                                    sure.open()
                                }
                            }
                        }
                        Label {
                            visible: depositRow.modelData.known
                            text: visible ? qsTr("Received: %1 USD").arg(depositRow.modelData.credited) : ""
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            Layout.fillWidth: true
                        }
                        Label {
                            visible: depositRow.modelData.known && parseFloat(depositRow.modelData.taken) > 0
                            text: visible ? qsTr("Credited to the wallet: %1 USD").arg(depositRow.modelData.taken) : ""
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            Layout.fillWidth: true
                        }
                        Label {
                            visible: depositRow.modelData.known && depositRow.modelData.storageUsd > 0
                            text: visible ? qsTr("%1 USD paid for the wallet storage").arg(depositRow.modelData.storageUsd) : ""
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        AliasDepositState {
                            deposit: depositRow.modelData
                            pending: false
                        }
                        MenuButton {
                            visible: depositRow.modelData.known && depositRow.modelData.takeable > 0
                            Layout.fillWidth: true
                            positive: true
                            text: qsTr("Take %1 USD into the wallet").arg(depositRow.modelData.takeable)
                            enabled: root.canAct
                            onClicked: root.session.redeemAliasDeposit(depositRow.modelData.id)
                        }
                    }
                }
            }
        }
    }
}
