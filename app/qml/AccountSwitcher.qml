// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    hugsContent: true
    signal createRequested()
    Connections {
        target: App
        function onAccountOpened() { root.close() }
    }

    readonly property int unreadSlotWidth: 34

    function statusText(m) {
        if (!m.open) {
            return m.encrypted ? qsTr("🔒 Locked") : qsTr("Disconnected")
        }
        if (m.serverless) {
            return qsTr("No server")
        }
        if (!m.online) {
            return qsTr("Disconnected")
        }
        return m.connected ? qsTr("Connected") : qsTr("Connecting...")
    }
    function statusColor(m) {
        if (m.serverless) {
            return Theme.textDim
        }
        if (m.open && m.online && m.connected) {
            return Theme.greenFill
        }
        if (m.open && m.online) {
            return Theme.warn
        }
        return Theme.textDim
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Accounts")
            onCloseClicked: root.close()
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: contentHeight
            clip: true
            model: App.accounts
            // A delegate's compiled handler cannot resolve the Popup's id, so it calls in through ListView.view.
            function activate(accountId, locked) {
                App.switchTo(accountId)
                if (!locked) {
                    root.close()
                }
            }
            topMargin: Theme.rowInset / 2
            bottomMargin: Theme.rowInset / 2
            delegate: ItemDelegate {
                width: ListView.view.width
                height: 68
                leftInset: Theme.spacing
                rightInset: Theme.spacing
                topInset: Theme.rowInset / 2
                bottomInset: Theme.rowInset / 2
                leftPadding: Theme.spacing * 2
                rightPadding: Theme.spacing * 2
                onClicked: ListView.view.activate(model.accountId, model.encrypted && !model.open)
                background: Rectangle {
                    color: "transparent"
                    radius: Theme.radiusSmall
                    border.color: model.active ? Theme.green : "transparent"
                    border.width: model.active ? 1 : 0
                }
                contentItem: Item {
                    Avatar {
                        id: rowAvatar
                        account: model.accountId
                        fingerprint: model.fingerprint
                        size: 42
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        Rectangle {
                            readonly property int kBadge: 18
                            readonly property int kGlyph: 10
                            visible: !!App.callSession && App.callSession.accountId === model.accountId
                            width: kBadge
                            height: kBadge
                            radius: kBadge / 2
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            color: Theme.greenFill
                            border.color: Theme.bg
                            border.width: 2
                            Icon {
                                anchors.centerIn: parent
                                name: "call"
                                color: Theme.greenInk
                                size: parent.kGlyph
                            }
                        }
                    }
                    Toggle {
                        id: rowToggle
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        enabled: !model.serverless
                        checked: model.online && !model.serverless
                        onToggled: {
                            App.setOnline(model.accountId, checked)
                            // Toggling breaks the binding: rebound so a refused unlock does not leave the switch on.
                            checked = Qt.binding(function() { return model.online && !model.serverless })
                        }
                    }
                    Row {
                        id: rowActions
                        readonly property bool locked: model.encrypted && !model.open
                        property bool deleteShown: false
                        anchors.right: rowToggle.left
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 4
                        MenuButton {
                            visible: rowActions.locked && rowActions.deleteShown
                            implicitHeight: rowMore.implicitHeight
                            iconName: "trash"
                            danger: true
                            Accessible.name: qsTr("Delete account")
                            onClicked: {
                                rowActions.deleteShown = false
                                deleteDialog.localOnly = false
                                deleteDialog.show(model.accountId, model.name, model.primary,
                                    model.otherPrimaries)
                            }
                        }
                        IconButton {
                            id: rowMore
                            Accessible.name: qsTr("More")
                            visible: rowActions.locked
                            iconName: "more"
                            onClicked: rowActions.deleteShown = !rowActions.deleteShown
                        }
                    }
                    Item {
                        id: rowUnread
                        width: root.unreadSlotWidth
                        height: parent.height
                        anchors.right: rowActions.left
                        anchors.rightMargin: 8
                        UnreadBadge {
                            anchors.centerIn: parent
                            count: model.unread
                        }
                    }
                    Column {
                        anchors.left: rowAvatar.right
                        anchors.leftMargin: 12
                        anchors.right: rowUnread.left
                        anchors.rightMargin: 12
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 2
                        clip: true
                        Label {
                            width: parent.width
                            text: model.name.length > 0 ? model.name : qsTr("Locked account")
                            color: model.active ? Theme.green : Theme.text
                            font.weight: Font.Medium
                            elide: Text.ElideRight
                        }
                        Row {
                            spacing: 6
                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                width: 7
                                height: 7
                                radius: 3.5
                                color: root.statusColor(model)
                            }
                            Label {
                                anchors.verticalCenter: parent.verticalCenter
                                text: root.statusText(model)
                                color: Theme.textDim
                                font.pixelSize: Theme.fontSmall
                            }
                        }
                    }
                }
            }
        }
        Hairline { }

        Button {
            focusPolicy: Theme.pressFocus
            Layout.fillWidth: true
            Layout.margins: 12
            text: qsTr("Create account")
            hoverEnabled: true
            onClicked: { root.close(); root.createRequested() }
            background: Rectangle { radius: 10; color: parent.down ? Theme.accentDown : (parent.hovered ? Theme.accentHover : Theme.accent) }
            contentItem: IconLabel { name: "plus"; color: Theme.accentText }
        }
    }

    AccountDeleteConfirmDialog {
        id: deleteDialog
        onLocalOnlyRequested: (id) => App.leaveAccount(id)
        onConfirmed: (id) => App.deleteAccount(id)
    }

}
