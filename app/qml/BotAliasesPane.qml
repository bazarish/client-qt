// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ScrollColumn {
    id: root
    property var session: null
    property var client: null
    property string base: ""
    property var account: null
    property var aliasState: ({aliases: [], checking: false})
    property string errorText: ""
    readonly property int kPollMs: 1000
    readonly property int kMsPerSecond: 1000

    inset: Theme.contentInset
    spacing: 8

    function failed(problem) {
        root.errorText = problem
    }
    function show(data) {
        root.aliasState = data
    }
    function refresh() {
        root.client.call("GET", root.base + "/aliases", undefined, root.show, root.failed)
    }
    function check() {
        root.errorText = ""
        root.client.call("POST", root.base + "/aliases", {check: true}, root.show, root.failed)
    }
    function point(alias) {
        root.client.call("POST", root.base + "/aliases", {alias: alias.alias, resolving: !alias.resolving}, root.show,
            root.failed)
    }
    function stateText(alias) {
        if (!alias.resolving) {
            return qsTr("answers nobody")
        }
        return alias.live ? qsTr("renews %1").arg(new Date(alias.renewAfter * root.kMsPerSecond)
            .toLocaleDateString(Qt.locale(Tr.language), Locale.ShortFormat)) : qsTr("pointing it here...")
    }

    onClientChanged: if (root.client) { root.refresh() }

    Timer {
        interval: root.kPollMs
        repeat: true
        running: root.aliasState.checking === true
        onTriggered: root.refresh()
    }

    CopyableError {
        visible: root.errorText.length > 0
        Layout.fillWidth: true
        session: root.session
        reason: root.errorText
    }

    BotHint {
        visible: root.aliasState.aliases.length === 0
        text: qsTr("No alias is registered to this account")
    }

    Repeater {
        model: root.aliasState.aliases
        delegate: RowLayout {
            required property var modelData
            Layout.fillWidth: true
            spacing: 8
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    Layout.fillWidth: true
                    text: App.aliasSigil + modelData.alias
                    color: Theme.text
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: root.stateText(modelData) + (modelData.live ? " · " + qsTr("points here") : "")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                }
            }
            MenuButton {
                text: modelData.resolving ? qsTr("Point nowhere") : qsTr("Point here")
                onClicked: root.point(modelData)
            }
        }
    }

    BotHint {
        visible: root.aliasState.checked !== undefined && root.aliasState.checked !== null
            && !(root.aliasState.checked.ok && root.aliasState.aliases.length === 0)
        text: visible ? root.aliasState.checked.note : ""
    }

    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            text: root.aliasState.checking ? qsTr("Asking...") : qsTr("Check aliases")
            enabled: !root.aliasState.checking
            onClicked: root.check()
        }
    }
}
