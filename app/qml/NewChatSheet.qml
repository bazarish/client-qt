// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property bool showingBots: false
    property bool showingSearch: false
    hugsContent: !root.showingBots && !root.showingSearch

    margins: Theme.spacing
    bottomMargin: Theme.spacing + (typing ? App.keyboardInset : 0)
    property string errorText: ""
    property string prefillTarget: ""
    readonly property string kGreeting: qsTr("Hi, add me?")
    readonly property int kInputLine: 38
    readonly property int kInputLimit: 120
    readonly property int kInputPadding: 18
    readonly property int inputHeight: Math.min(kInputLimit,
        Math.max(kInputLine, Math.ceil(Math.max(targetText.contentHeight,
            targetHint.visible ? targetHint.contentHeight : 0)) + kInputPadding))

    readonly property string typed: (targetText.text + targetText.preeditText).trim()
    readonly property bool byAlias: root.session ? root.session.typedAlias(root.typed)
                                                 : root.typed.startsWith(App.aliasSigil)
    readonly property string problem: {
        if (!root.session || root.typed.length === 0) {
            return ""
        }
        return root.byAlias ? root.session.aliasProblem(root.typed)
                            : root.session.inviteProblem(root.typed)
    }

    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onAboutToShow: intro.text = root.kGreeting
    onOpened: {
        targetText.text = root.prefillTarget
        errorText = ""
        if (!App.mobile) {
            targetText.forceActiveFocus()
        }
    }
    onClosed: {
        errorText = ""
        targetText.text = ""
        root.showingBots = false
        root.showingSearch = false
    }

    function openAlias(alias) {
        root.prefillTarget = App.aliasSigil + alias
        root.open()
        root.prefillTarget = ""
    }

    function openInvite(uri) {
        const known = root.session ? root.session.contactFor(uri) : ""
        if (known.length > 0) {
            root.session.openConversation(known)
            return
        }
        root.prefillTarget = uri
        root.open()
        root.prefillTarget = ""
    }

    function openBotHost(link) {
        root.showingBots = true
        root.open()
        hostsList.connectServer(link)
    }

    function startRequest(fn) { errorText = ""; fn(); close() }

    function submit() {
        if (root.typed.length === 0 || root.problem.length > 0) {
            return
        }
        root.startRequest(function() {
            if (root.byAlias) {
                root.session.addByAlias(root.typed, intro.text)
            } else {
                root.session.addByInvite(root.typed, intro.text)
            }
        })
    }

    component ActionButton: Button {
        id: ctl
        focusPolicy: Theme.pressFocus
        hoverEnabled: true
        background: Rectangle {
            radius: 10
            color: !ctl.enabled ? Theme.surfaceAlt
                : (ctl.down ? Theme.accentDown
                : (ctl.hovered ? Theme.accentHover : Theme.accent))
        }
        contentItem: Label {
            text: ctl.text
            color: ctl.enabled ? Theme.accentText : Theme.textDim
            horizontalAlignment: Text.AlignHCenter
            leftPadding: 14; rightPadding: 14
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.showingSearch ? qsTr("Search bots and groups")
                : (root.showingBots ? qsTr("Bots and groups") : qsTr("New chat"))
            showBack: root.showingBots || root.showingSearch
            onBackClicked: {
                if (root.showingSearch) {
                    root.showingSearch = false
                } else {
                    root.showingBots = false
                }
            }
            onCloseClicked: root.close()
            IconButton {
                visible: !root.showingBots
                iconName: "robot"
                Accessible.name: qsTr("Bots and groups")
                onClicked: root.showingBots = true
            }
            IconButton {
                visible: root.showingBots && !root.showingSearch
                iconName: "search"
                Accessible.name: qsTr("Search bots and groups")
                onClicked: {
                    root.showingSearch = true
                    searchPane.focusField()
                }
            }
            IconButton {
                visible: root.showingBots && !root.showingSearch
                iconName: "plus"
                Accessible.name: qsTr("Connect a server")
                onClicked: hostsList.connectServer()
            }
        }

        CatalogSearchPane {
            id: searchPane
            visible: root.showingSearch
            Layout.fillWidth: true
            Layout.fillHeight: true
            session: root.session
            onChosen: function(invite) {
                root.showingSearch = false
                root.showingBots = false
                const known = root.session ? root.session.contactFor(invite) : ""
                if (known.length > 0) {
                    root.close()
                    root.session.openConversation(known)
                    return
                }
                targetText.text = invite
            }
        }

        BotHostsList {
            id: hostsList
            visible: root.showingBots && !root.showingSearch
            Layout.fillWidth: true
            Layout.fillHeight: true
            session: root.session
            active: root.opened && root.showingBots
        }

        ScrollColumn {
            visible: !root.showingBots
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 12

            Label {
                visible: root.errorText.length > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.danger
                text: root.errorText
            }

            Label {
                text: qsTr("Paste an invite link or a short alias")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: root.inputHeight
                    TextArea {
                        id: targetText
                        wrapMode: TextArea.WrapAnywhere
                        verticalAlignment: TextEdit.AlignVCenter
                        color: Theme.text
                        background: Rectangle { radius: 8; color: Theme.control; border.color: Theme.controlEdge }
                        Label {
                            id: targetHint
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.leftMargin: targetText.leftPadding
                            anchors.rightMargin: targetText.rightPadding
                            visible: targetText.length === 0 && targetText.preeditText.length === 0
                            // U+2060 keeps the sigil on the line of the word it marks.
                            text: qsTr("Invite link or %1alias").arg(App.aliasSigil + "\u2060")
                            color: Theme.textDim
                            font: targetText.font
                            wrapMode: Text.Wrap
                        }
                        Keys.onReturnPressed: function(event) { root.submit(); event.accepted = true }
                        Keys.onEnterPressed: function(event) { root.submit(); event.accepted = true }
                    }
                }
                QrScanButton {
                    Layout.alignment: Qt.AlignTop
                    onDecoded: function(text) { targetText.text = text }
                }
            }

            Label {
                visible: root.problem.length > 0
                text: root.problem
                color: Theme.warn
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            FormField {
                id: intro
                label: qsTr("Introduction")
                text: root.kGreeting
                validator: Utf8Limit { maxBytes: App.maxGreetingBytes }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                ActionButton {
                    text: qsTr("Send request")
                    enabled: root.typed.length > 0 && root.problem.length === 0
                    onClicked: root.submit()
                }
            }

            Label {
                id: botsLink
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 4
                text: qsTr("Bots and groups")
                color: Theme.green
                font.underline: botsHover.hovered
                Accessible.role: Accessible.Link
                Accessible.name: botsLink.text
                HoverHandler { id: botsHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.showingBots = true }
            }
        }
    }
}
