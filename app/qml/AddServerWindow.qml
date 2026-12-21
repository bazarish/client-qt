// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property string joinedHost: ""
    property string joinedKind: ""
    property string errorText: ""
    property string prefill: ""
    readonly property var parsed: root.session ? root.session.readServerLink(linkField.displayText) : ({})
    readonly property bool linkReady: root.parsed.host !== undefined
    readonly property int kUnauthorized: 401
    readonly property var kSetupParts: ["curl -fsSL", "https://bazarish.org/setup.sh", "| sudo sh -s"]
    readonly property var scenarios: [
        {
            title: qsTr("Full server"),
            hint: qsTr("Accounts, mail, the portal with the reseed and a gateway for devices"),
            packages: "bazarish-server-core bazarish-server-service bazarish-facade bazarish-gateway bazarish-admin-panel"
        },
        {
            title: qsTr("Gateway only"),
            hint: qsTr("Lets devices reach I2P where it is blocked"),
            packages: "bazarish-gateway"
        },
        {
            title: qsTr("Bots"),
            hint: qsTr("Bots, groups and seeders"),
            packages: "bazarish-bot"
        }
    ]
    readonly property var joins: ({
        bot: {path: "/ui/admins/join", check: ""},
        gateway: {path: "/ui/admin/join", check: "/ui/status"},
        server: {path: "/api/admin/join", check: "/api/me"}
    })
    hugsContent: true
    margins: Theme.spacing
    signal connected(string host, string name, string kind)

    function openLink(link, from) {
        if (root.opened) {
            if (!client.busy && root.joinedHost.length === 0) {
                linkField.text = link
            }
            return
        }
        root.prefill = link
        root.openFrom(from)
    }
    function failed(problem, status) {
        root.errorText = status === root.kUnauthorized ? qsTr("This account does not manage this server") : problem
    }
    function joined() {
        root.joinedHost = client.host
        nameField.text = root.joinedKind === "bot" ? qsTr("My bots")
            : root.joinedKind === "gateway" ? qsTr("My gateway") : qsTr("My server")
        nameField.inputField.forceActiveFocus()
        nameField.inputField.selectAll()
    }
    function join() {
        if (!root.linkReady || client.busy) {
            return
        }
        root.errorText = ""
        client.host = root.parsed.host
        const invite = root.parsed.invite
        client.call("GET", "/hello", undefined, function(hello) {
            const way = root.joins[hello.kind]
            if (way === undefined) {
                root.errorText = qsTr("This server is of a kind the app does not know")
                return
            }
            root.joinedKind = hello.kind
            if (invite.length > 0) {
                client.call("POST", way.path, {invite: invite}, root.joined, root.failed)
            } else if (way.check.length > 0) {
                client.call("GET", way.check, undefined, root.joined, root.failed)
            } else {
                root.errorText = qsTr("The link has no invite")
            }
        }, root.failed)
    }
    function save() {
        Qt.inputMethod.commit()
        const name = nameField.text.trim()
        if (name.length === 0) {
            return
        }
        root.session.saveServer(root.joinedHost, name, root.joinedKind)
        const host = root.joinedHost
        const kind = root.joinedKind
        root.close()
        root.connected(host, name, kind)
    }

    onAboutToShow: {
        root.joinedHost = ""
        root.joinedKind = ""
        root.errorText = ""
        linkField.text = root.prefill
        root.prefill = ""
        client.forget()
    }

    ServerClient {
        id: client
        session: root.session
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Add your own server")
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 12

            ColumnLayout {
                visible: root.joinedHost.length === 0
                Layout.fillWidth: true
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    FormField {
                        id: linkField
                        Layout.fillWidth: true
                        label: qsTr("Link the server printed")
                        enabled: !client.busy
                        inputField.onAccepted: root.join()
                        inputField.onTextChanged: root.errorText = ""
                    }
                    QrScanButton {
                        Layout.alignment: Qt.AlignBottom
                        enabled: !client.busy
                        onDecoded: function(text) { linkField.text = text }
                    }
                }
                Label {
                    visible: linkField.displayText.trim().length > 0 && !root.linkReady
                    Layout.fillWidth: true
                    text: qsTr("This is not a link to a server")
                    color: Theme.warn
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    visible: client.busy
                    Layout.fillWidth: true
                    spacing: 8
                    BeamSpinner {
                        Layout.preferredWidth: Theme.iconInline
                        Layout.preferredHeight: Theme.iconInline
                        beam: 2
                        color: Theme.textDim
                        running: client.busy
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Connecting...")
                        color: Theme.textDim
                        wrapMode: Text.Wrap
                    }
                }
                CopyableError {
                    visible: root.errorText.length > 0
                    Layout.fillWidth: true
                    session: root.session
                    reason: root.errorText
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        primary: true
                        text: qsTr("Connect")
                        enabled: root.linkReady && !client.busy
                        onClicked: root.join()
                    }
                }

                Hairline { }

                BotSectionTitle { text: qsTr("Installing on your Linux server") }
                TabBar {
                    id: scenarioTabs
                    Layout.fillWidth: true
                    background: Rectangle {
                        radius: Theme.radius
                        color: Theme.surface
                        border.color: Theme.border
                    }
                    Repeater {
                        model: root.scenarios
                        delegate: ModeTab {
                            required property var modelData
                            text: modelData.title
                        }
                    }
                }
                BotHint { text: root.scenarios[scenarioTabs.currentIndex].hint }
                BotFact {
                    label: qsTr("Command")
                    value: root.kSetupParts.concat([root.scenarios[scenarioTabs.currentIndex].packages]).join(" ")
                    shown: root.kSetupParts.concat(root.scenarios[scenarioTabs.currentIndex].packages.split(" ")).join("\n")
                    copyable: true
                }
                BotHint {
                    text: qsTr("At the end the server prints a link. Paste it above or scan its QR code.")
                }
            }

            ColumnLayout {
                visible: root.joinedHost.length > 0
                Layout.fillWidth: true
                spacing: 12

                Label {
                    Layout.fillWidth: true
                    text: qsTr("This account manages the server now")
                    color: Theme.success
                    wrapMode: Text.Wrap
                }
                FormField {
                    id: nameField
                    Layout.fillWidth: true
                    label: qsTr("Server name")
                    inputField.onAccepted: root.save()
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        primary: true
                        text: qsTr("Save")
                        enabled: nameField.displayText.trim().length > 0
                        onClicked: root.save()
                    }
                }
            }
        }
    }
}
