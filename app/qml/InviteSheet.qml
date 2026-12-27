// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property var aliasesPage: null
    readonly property string uri: session ? session.ownInvite : ""
    property string publishing: ""
    readonly property string unavailable: root.publishing.length > 0 ? root.publishing
        : (session && root.uri.length === 0 ? session.ownInviteProblem : "")
    readonly property bool hasInvite: uri.length > 0
    readonly property var aliasRows: session ? session.aliasHoldings : []
    readonly property string aliasNote: session ? session.aliasNote : ""
    readonly property bool hasAliases: aliasRows.length > 0
    property bool showQr: false
    readonly property int kLinkLines: 4
    hugsContent: true
    margins: Theme.spacing
    function checkAliases() {
        if (root.hasAliases && root.session.connected && root.session.primaryDevice) {
            root.session.refreshAliasWallet()
        }
    }
    onOpened: {
        publishing = ""
        showQr = false
        root.checkAliases()
    }
    Connections {
        target: root.session
        enabled: root.opened
        function onConnectedChanged() { root.checkAliases() }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("My invite")
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
            IconButton {
                Accessible.name: qsTr("QR code")
                iconName: "qr"
                visible: root.hasAliases && root.hasInvite
                tint: root.showQr ? Theme.accent : Theme.textDim
                onClicked: root.showQr = !root.showQr
            }
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 12

            Label {
                text: root.hasAliases
                    ? qsTr("You can be added as a contact by alias or by the full descriptor")
                    : qsTr("Anyone with the link can reach you")
                color: Theme.textDim
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            ColumnLayout {
                visible: root.unavailable.length > 0
                Layout.fillWidth: true
                spacing: 8
                Label {
                    text: qsTr("No invite yet: %1").arg(root.unavailable)
                    color: Theme.warn
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Label {
                    text: qsTr("An invite cannot be formed before your destination is up. Publishing takes a few minutes.")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Button {
                    focusPolicy: Theme.pressFocus
                    text: qsTr("Publish my destination")
                    Layout.fillWidth: true
                    onClicked: if (root.session) { root.session.publishPersonalDest(); root.publishing = qsTr("Publishing. This takes a few minutes") }
                    background: Rectangle { radius: 8; color: Theme.surface; border.color: Theme.green }
                    contentItem: IconLabel { name: "broadcast"; color: Theme.green }
                }
            }

            ColumnLayout {
                visible: root.hasAliases && !root.showQr
                Layout.fillWidth: true
                spacing: 10
                Repeater {
                    model: root.aliasRows
                    delegate: RowLayout {
                        id: aliasRow
                        required property var modelData
                        property bool copied: false
                        readonly property string shared: "!" + modelData.alias
                            + (modelData.word.length > 0 ? "-" + modelData.word : "")
                        Layout.fillWidth: true
                        spacing: 8
                        Timer { id: aliasCopied; interval: 1500; onTriggered: aliasRow.copied = false }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            TapHandler {
                                onTapped: {
                                    if (!root.session) {
                                        return
                                    }
                                    App.copyText(aliasRow.shared)
                                    aliasRow.copied = true
                                    aliasCopied.restart()
                                }
                            }
                            RowLayout {
                                Layout.alignment: Qt.AlignLeft
                                LayoutMirroring.enabled: false
                                LayoutMirroring.childrenInherit: true
                                spacing: 0
                                Label {
                                    text: "!"
                                    color: Theme.textFaint
                                    font.pixelSize: Theme.fontLarge
                                }
                                Label {
                                    text: aliasRow.modelData.alias
                                    color: aliasRow.copied
                                        ? Theme.green
                                        : (aliasRow.modelData.resolving ? Theme.text : Theme.textDim)
                                    font.pixelSize: Theme.fontLarge
                                }
                                Label {
                                    visible: aliasRow.modelData.word.length > 0
                                    text: "-" + aliasRow.modelData.word
                                    color: aliasRow.copied ? Theme.green : Theme.textFaint
                                    font.pixelSize: Theme.fontLarge
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                    Layout.maximumWidth: Math.ceil(implicitWidth)
                                }
                            }
                            Label {
                                text: aliasRow.copied
                                    ? qsTr("Copied to clipboard")
                                    : (aliasRow.modelData.resolving
                                        ? (aliasRow.modelData.live
                                            ? aliasRow.modelData.term
                                            : qsTr("pointing it here..."))
                                        : qsTr("answers nobody"))
                                color: aliasRow.copied ? Theme.green : Theme.textDim
                                font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                        }
                        Toggle {
                            checked: aliasRow.modelData.resolving
                            enabled: root.session !== null && root.session.connected
                                && !root.session.aliasBusy && root.session.primaryDevice
                            onToggled: root.session.setAliasBinding(
                                aliasRow.modelData.alias, checked)
                        }
                    }
                }
            }
            Label {
                visible: root.hasAliases && !root.showQr && root.aliasNote.length > 0
                Layout.fillWidth: true
                text: root.aliasNote
                color: Theme.warn
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
            }

            QrView {
                Layout.alignment: Qt.AlignHCenter
                visible: root.hasInvite && (!root.hasAliases || root.showQr)
                text: root.uri
            }
            FontMetrics { id: linkMetrics; font: linkArea.font }
            ScrollView {
                visible: !root.hasAliases
                Layout.fillWidth: true
                Layout.preferredHeight: root.hasInvite
                    ? linkArea.topPadding + linkArea.bottomPadding
                        + root.kLinkLines * Math.ceil(linkMetrics.lineSpacing)
                    : 56
                TextArea {
                    id: linkArea
                    readOnly: true
                    wrapMode: TextArea.WrapAnywhere
                    text: root.uri
                    color: Theme.text
                    selectByMouse: true
                    background: Rectangle { radius: 8; color: Theme.control; border.color: Theme.controlEdge }
                    Label {
                        anchors.fill: parent
                        anchors.leftMargin: linkArea.leftPadding
                        anchors.rightMargin: linkArea.rightPadding
                        anchors.topMargin: linkArea.topPadding
                        visible: linkArea.length === 0 && root.unavailable.length === 0
                        text: qsTr("Waiting for the server...")
                        color: Theme.textDim
                        wrapMode: Text.Wrap
                    }
                }
            }
            ButtonRow {
                id: inviteActions
                Layout.fillWidth: true
                Button {
                    id: copyBtn
                    focusPolicy: Theme.pressFocus
                    hoverEnabled: true
                    property bool copied: false
                    Layout.fillWidth: true
                    text: copied ? qsTr("Copied") : qsTr("Copy link")
                    enabled: root.hasInvite
                    onClicked: {
                        App.copyText(root.uri)
                        copied = true; copiedTimer.restart()
                    }
                    background: Rectangle {
                        radius: 10
                        color: copyBtn.copied ? Theme.greenFill : (copyBtn.enabled ? Theme.accent : Theme.surfaceAlt)
                        Behavior on color { ColorAnimation { duration: 200 } }
                    }
                    contentItem: IconLabel {
                        name: "copy"
                        color: copyBtn.copied ? Theme.greenInk : (copyBtn.enabled ? Theme.accentText : Theme.textDim)
                    }
                    Timer { id: copiedTimer; interval: 1500; onTriggered: copyBtn.copied = false }
                }
                MenuButton {
                    Layout.fillWidth: inviteActions.columns === 1
                    visible: root.session !== null && root.session.primaryDevice
                    iconName: "bang"
                    text: qsTr("Aliases")
                    onClicked: {
                        root.close()
                        root.aliasesPage.openFrom(root)
                    }
                }
            }
        }
    }
}
