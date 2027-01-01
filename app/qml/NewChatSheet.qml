// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property bool showingSearch: false
    property bool startsInSearch: false
    hugsContent: !root.showingSearch

    margins: Theme.spacing
    property string errorText: ""
    property string prefillTarget: ""
    readonly property string kGreeting: qsTr("Hi, add me?")
    readonly property int kInputLimit: 120
    readonly property int kInputPadding: 18
    readonly property real lineHeight: intro.inputField.implicitHeight
    readonly property bool oneLine: targetText.lineCount < 2 && (!targetHint.visible || targetHint.lineCount < 2)
    readonly property real inputHeight: oneLine ? lineHeight : Math.min(kInputLimit,
        Math.ceil(Math.max(targetText.contentHeight, targetHint.visible ? targetHint.contentHeight : 0))
            + kInputPadding)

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
    onAboutToShow: {
        intro.text = root.kGreeting
        if (!root.returning) {
            root.showingSearch = root.startsInSearch
        }
    }
    onOpened: {
        targetText.text = root.prefillTarget
        errorText = ""
        if (root.showingSearch) {
            searchPane.focusField()
        } else if (!App.mobile) {
            targetText.forceActiveFocus()
        }
    }
    onClosed: {
        errorText = ""
        targetText.text = ""
        searchPane.reset()
        root.startsInSearch = false
    }

    function openSearch(query) {
        root.startsInSearch = true
        searchPane.prefill(query)
        root.open()
    }

    function openWith(target) {
        if (root.opened) {
            root.showingSearch = false
            targetText.text = target
            return
        }
        root.prefillTarget = target
        root.open()
        root.prefillTarget = ""
    }

    function openAlias(alias) {
        root.openWith(App.aliasSigil + alias)
    }

    function openInvite(uri) {
        const known = root.session ? root.session.contactFor(uri) : ""
        if (known.length > 0) {
            root.session.openConversation(known)
            return
        }
        root.openWith(uri)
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
            title: root.showingSearch ? qsTr("Search bots and groups") : qsTr("New chat")
            showBack: root.showingSearch && !root.startsInSearch
            onBackClicked: {
                root.showingSearch = false
                searchPane.reset()
            }
            onCloseClicked: root.close()
            IconButton {
                visible: !root.showingSearch
                iconName: "search"
                Accessible.name: qsTr("Search bots and groups")
                onClicked: {
                    root.showingSearch = true
                    searchPane.focusField()
                }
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
                root.startsInSearch = false
                const known = root.session ? root.session.contactFor(invite) : ""
                if (known.length > 0) {
                    root.close()
                    root.session.openConversation(known)
                    return
                }
                targetText.text = invite
                Qt.callLater(searchPane.reset)
            }
        }

        ScrollColumn {
            visible: !root.showingSearch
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
                    objectName: "targetField"
                    Layout.fillWidth: true
                    Layout.preferredHeight: root.inputHeight
                    TextArea {
                        id: targetText
                        wrapMode: TextArea.WrapAnywhere
                        verticalAlignment: TextEdit.AlignVCenter
                        leftPadding: intro.inputField.leftPadding
                        rightPadding: intro.inputField.rightPadding
                        topPadding: root.oneLine ? 0 : root.kInputPadding / 2
                        bottomPadding: topPadding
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
                    objectName: "scanTarget"
                    Layout.alignment: Qt.AlignTop
                    Layout.preferredHeight: root.lineHeight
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
                inputField.objectName: "introduction"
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
        }
    }
}
