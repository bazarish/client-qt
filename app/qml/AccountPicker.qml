// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Item {
    id: root
    objectName: "accountPicker"

    Component { id: wizardComponent; CreateAccountWizard {} }

    function openPairing(link) {
        root.StackView.view.push(wizardComponent).pairLink = link
    }

    function closeIfSwitching() {
        const view = root.StackView.view
        if (App.hasOpenAccounts && view && view.depth > 1) {
            view.pop()
        }
    }

    IconButton {
        id: gearButton
        Accessible.name: qsTr("Settings")
        iconName: "gear"
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 12
        onClicked: appSettings.open()
    }
    LockButton {
        anchors.top: parent.top
        anchors.right: gearButton.left
        anchors.topMargin: 12
    }
    RouterStatusPage { id: routerStatus }
    function offerGateway(link) { appSettings.offerGateway(link) }
    AppSettingsPage {
        id: appSettings
        onShowRouterStatus: routerStatus.openFrom(appSettings)
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Theme.spacing, 460)
        spacing: 18

        Image {
            source: Theme.light ? "qrc:/icon/logo-onlight.svg" : "qrc:/icon/logo.svg"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredHeight: 44
            Layout.preferredWidth: 230
            fillMode: Image.PreserveAspectFit
            sourceSize.height: 96
            smooth: true
        }
        Label {
            text: App.hasOpenAccounts ? qsTr("Add or switch account")
                : (App.hasAccounts ? qsTr("Choose an account")
                                   : qsTr("Create your first account to begin"))
            color: Theme.textDim
            Layout.alignment: Qt.AlignHCenter
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
        }

        Frame {
            Layout.fillWidth: true
            visible: App.hasAccounts
            background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }
            ListView {
                implicitHeight: Math.min(contentHeight, 320)
                width: parent.width
                clip: true
                model: App.accountList
                delegate: ItemDelegate {
                    width: ListView.view.width
                    height: 64
                    readonly property bool goingAway: App.deletingId === model.accountId
                    enabled: !goingAway && !model.rekeying
                    opacity: enabled ? 1 : 0.5
                    onClicked: {
                        if (model.encrypted && !model.open) {
                            passDialog.ask(model.accountId)
                        } else {
                            App.openAccount(model.accountId, "")
                            root.closeIfSwitching()
                        }
                    }
                    contentItem: RowLayout {
                        spacing: 12
                        Avatar {
                            account: model.accountId
                            fingerprint: model.fingerprint
                            size: 40
                            Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter
                            spacing: 2
                            Label {
                                text: model.name.length > 0 ? model.name : qsTr("Locked account")
                                color: Theme.text
                                font.pixelSize: Theme.fontBody
                                font.weight: Font.Medium
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            Fingerprint {
                                value: model.fingerprint
                                replacement: goingAway
                                    ? qsTr("Deleting...")
                                    : model.rekeying ? qsTr("Changing the password...")
                                    : (model.fingerprint.length > 0 ? "" : qsTr("locked"))
                                color: Theme.textDim
                                font.pixelSize: Theme.fontSmall
                                Layout.fillWidth: true
                            }
                        }
                        Label {
                            text: !model.encrypted ? " " : (model.open ? "🔓" : "🔒")
                            color: Theme.textDim
                            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                        }
                        MenuButton {
                            id: rowDelete
                            property bool shown: false
                            visible: rowMore.visible && shown
                            implicitHeight: rowMore.implicitHeight
                            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                            iconName: "trash"
                            danger: true
                            Accessible.name: qsTr("Delete account")
                            onClicked: {
                                shown = false
                                deleteDialog.localOnly = false
                                deleteDialog.serverless = model.serverless
                                deleteDialog.show(model.accountId, model.name, model.primary,
                                    model.otherPrimaries)
                            }
                        }
                        IconButton {
                            id: rowMore
                            Accessible.name: qsTr("More")
                            visible: (model.encrypted && !model.open) || model.serverless
                            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                            iconName: "more"
                            onClicked: rowDelete.shown = !rowDelete.shown
                        }
                    }
                }
            }
        }

        Button {
            focusPolicy: Theme.pressFocus
            Layout.fillWidth: true
            text: qsTr("Create account")
            hoverEnabled: true
            onClicked: root.StackView.view.push(wizardComponent)
            background: Rectangle { radius: 10; color: parent.down ? Theme.accentDown : (parent.hovered ? Theme.accentHover : Theme.accent) }
            contentItem: IconLabel { name: "plus"; color: Theme.accentText }
        }

    }

    UnlockDialog {
        id: passDialog
        title: qsTr("Unlock account")
    }

    Connections {
        target: App
        function onUnlockFailed(error) {
            passDialog.refused(error)
            if (!passDialog.visible) {
                passDialog.open()
            }
        }
        function onAccountUnlocked(id) {
            passDialog.unlocked()
            root.closeIfSwitching()
        }
    }

    AccountDeleteConfirmDialog {
        id: deleteDialog
        onLocalOnlyRequested: (id) => App.leaveAccount(id)
        onConfirmed: (id) => App.deleteAccount(id)
    }
}
