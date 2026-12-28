// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    property string host: ""
    property string name: ""
    property var status: null
    property var settings: null
    property bool fresh: false
    readonly property var kTargets: ["/ui/status", "/ui/settings"]
    property string errorText: ""
    property string savedText: ""
    readonly property bool reached: root.status !== null && root.settings !== null
    readonly property int kRefreshMs: 30000
    readonly property var privacies: ["minimal", "middle", "max"]
    readonly property var pools: [
        {key: "streamPool", label: qsTr("Streams")},
        {key: "callPool", label: qsTr("Calls")},
        {key: "watchPool", label: qsTr("Watching")},
        {key: "torrentPool", label: qsTr("Torrents")}
    ]

    function failed(problem) {
        root.errorText = problem
    }
    function refresh() {
        if (!root.opened) {
            return
        }
        client.load(root.kTargets, root.show)
    }
    function show(got, fresh) {
        root.status = got[0]
        if (!root.fresh) {
            root.settings = got[1]
        }
        root.fresh = root.fresh || fresh
    }
    function saveSettings() {
        const body = {i2pPrivacy: root.privacies[privacyChoice.currentIndex]}
        for (let i = 0; i < poolFields.count; ++i) {
            const field = poolFields.itemAt(i)
            body[field.key] = parseInt(field.text || "0")
        }
        root.savedText = ""
        client.call("PUT", "/ui/settings", body, function(data) {
            root.settings = data
            root.savedText = qsTr("Saved, applied after a restart")
        }, root.failed)
    }
    function restart() {
        confirm.ask(qsTr("Restart the gateway?"), qsTr("Devices using it reconnect"), qsTr("Restart"), false,
            function() {
                client.call("POST", "/ui/restart", {}, function() {
                    root.savedText = qsTr("Restarting...")
                }, root.failed)
            })
    }

    onAboutToShow: {
        if (root.returning) {
            return
        }
        root.status = null
        root.settings = null
        root.fresh = false
        root.errorText = ""
        root.savedText = ""
        client.forget()
        client.open(root.kTargets, root.show)
    }
    onOpened: if (root.returning) { root.refresh() }

    Timer {
        interval: root.kRefreshMs
        repeat: true
        running: root.opened
        onTriggered: if (!client.busy) { root.refresh() }
    }

    ServerClient {
        id: client
        session: root.session
        host: root.host
    }

    ServerNotice {
        id: notice
        window: root
        session: root.session
        client: client
        owner: root
    }

    BotConfirm { id: confirm }
    BotAskText { id: askText }

    ShareLinkSheet {
        id: shareSheet
        title: qsTr("Share gateway")
        note: qsTr("The link connects another device to this gateway")
    }

    ContextMenu {
        id: hostMenu
        ContextMenuItem {
            text: qsTr("Rename")
            iconName: "edit"
            onTriggered: askText.ask(qsTr("Rename the server"), qsTr("Server name"), root.name, qsTr("Save"),
                function(name) {
                    root.session.saveServer(root.host, name, "gateway")
                    root.name = name
                })
        }
        ContextMenuItem {
            text: qsTr("Restart")
            iconName: "refresh"
            enabled: root.reached
            onTriggered: root.restart()
        }
        ContextMenuItem {
            text: qsTr("Remove from the list")
            iconName: "trash"
            danger: true
            onTriggered: confirm.ask(qsTr("Remove the server from the list?"),
                qsTr("The server keeps running, and this account's rights on it do not change"), qsTr("Remove"), true,
                function() {
                    root.session.forgetServer(root.host)
                    root.close()
                })
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.name
            busy: client.busy
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
            IconButton {
                id: moreButton
                iconName: "more"
                Accessible.name: qsTr("Actions")
                onClicked: hostMenu.popup(moreButton, 0, moreButton.height)
            }
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            inset: Theme.contentInset
            spacing: 8
            coveredBelow: notice.covered

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                BotSectionTitle { text: qsTr("Addresses") }
                ServerAddresses {
                    id: addresses
                    objectName: "addresses"
                    Layout.fillWidth: true
                    session: root.session
                    client: client
                    target: "/ui/addresses"
                    active: root.opened
                    onErrorTextChanged: root.errorText = addresses.errorText
                    onShareRequested: function(link) {
                        shareSheet.link = link
                        root.close()
                        shareSheet.openFrom(root)
                    }
                }

                BotSectionTitle { text: qsTr("Gateway") }
                BotFact {
                    ready: root.reached
                    label: qsTr("Listens on")
                    value: root.status ? root.status.listen : ""
                }
                BotFact {
                    ready: root.reached
                    label: qsTr("Sessions / destinations / streams")
                    value: root.status ? root.status.sessions + " / " + root.status.destinations + " / "
                        + root.status.streams : ""
                }
                BotFact {
                    ready: root.reached
                    label: qsTr("I2P network")
                    value: root.status ? root.status.router.v4.status : ""
                }
                BotFact {
                    ready: root.reached
                    label: qsTr("Tunnels in / out")
                    value: root.status ? root.status.router.tunnels.inbound + " / " + root.status.router.tunnels.outbound : ""
                }
                BotSectionTitle { text: qsTr("Tunnels") }
                Label { text: qsTr("Privacy"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Dropdown {
                    id: privacyChoice
                    Layout.fillWidth: true
                    model: root.privacies
                    enabled: root.fresh
                    currentIndex: root.settings ? Math.max(0, root.privacies.indexOf(root.settings.i2pPrivacy)) : -1
                }
                Label { text: qsTr("Warm pools"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 8
                    rowSpacing: 6
                    Repeater {
                        id: poolFields
                        model: root.pools
                        delegate: FormField {
                            required property var modelData
                            readonly property string key: modelData.key
                            Layout.fillWidth: true
                            enabled: root.fresh
                            label: modelData.label
                            text: root.settings ? String(root.settings[modelData.key]) : ""
                            inputField.inputMethodHints: Qt.ImhDigitsOnly
                            inputField.validator: IntValidator {
                                bottom: 0
                                top: root.settings ? root.settings.poolMax : 0
                            }
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    MenuButton {
                        text: qsTr("Restart")
                        enabled: root.reached && (!client.acting || working)
                        working: client.doing("POST /ui/restart")
                        onClicked: root.restart()
                    }
                    MenuButton {
                        primary: true
                        text: qsTr("Save")
                        enabled: root.fresh && (!client.acting || working)
                        working: client.doing("PUT /ui/settings")
                        onClicked: root.saveSettings()
                    }
                }
            }
        }
    }
}
