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
    property var state: null
    property string posted: ""
    property string errorText: ""
    property double nowMs: Date.now()
    readonly property int kMsPerSecond: 1000
    readonly property int kClockMs: 30000
    readonly property var card: root.state && root.state.card ? root.state.card : null
    readonly property double refreshMs: root.card ? root.card.refreshAt * root.kMsPerSecond : 0
    readonly property double nextTryMs: root.card ? root.card.nextTryAt * root.kMsPerSecond : 0
    readonly property bool cardLive: root.card !== null && root.card.issuedAt > 0 && !root.card.removed
        && !root.card.leaving

    inset: Theme.contentInset
    spacing: 8
    ready: root.state !== null

    function failed(problem) {
        root.errorText = problem
    }
    function show(data) {
        root.state = data
    }
    function refresh() {
        root.client.load([root.base + "/catalog"], function(got) { root.show(got[0]) })
    }
    function post(body) {
        root.errorText = ""
        root.posted = Object.keys(body)[0] + (body.alias || "")
        root.client.call("POST", root.base + "/catalog", body, root.show, function(problem) {
            root.failed(problem)
            root.refresh()
        })
    }
    function posting(what) {
        return root.posted === what && root.client !== null && root.client.doing("POST " + root.base + "/catalog")
    }
    function moment(seconds) {
        return new Date(seconds * root.kMsPerSecond).toLocaleString(Qt.locale(Tr.language), Locale.ShortFormat)
    }
    function stateText() {
        if (!root.card) {
            return root.state && root.state.listed ? qsTr("Not published yet") : ""
        }
        if (root.card.leaving) {
            return qsTr("Being removed from search")
        }
        if (root.card.removed && !root.state.listed) {
            return qsTr("Removed from search")
        }
        if (!root.state.listed) {
            return ""
        }
        if (root.cardLive) {
            if (root.card.expired) {
                return qsTr("Not shown in search now")
            }
            if (!root.card.changed) {
                return qsTr("Published on %1 catalog nodes").arg(root.card.takenBy)
            }
            return root.card.note.length > 0 || root.nowMs < root.nextTryMs || root.nowMs >= root.refreshMs
                ? qsTr("The changes are not in search yet")
                : qsTr("The changes go to search after %1").arg(root.moment(root.card.refreshAt))
        }
        if (root.card.note.length > 0 || root.card.miningBytes > 0) {
            return qsTr("Not published yet")
        }
        const dueAt = Math.max(root.card.nextTryAt, root.card.refreshAt)
        return root.nowMs < dueAt * root.kMsPerSecond ? qsTr("Will be published after %1").arg(root.moment(dueAt))
            : qsTr("Being published...")
    }
    function workText() {
        if (!root.card) {
            return ""
        }
        if (root.card.miningBytes > 0) {
            return qsTr("Proof-Of-Work: %1, mining since %2").arg(root.card.miningBytes)
                .arg(root.moment(root.card.miningSince))
        }
        return root.card.powBytes > 0 ? qsTr("Proof-Of-Work: %1").arg(root.card.powBytes)
            : ""
    }

    onClientChanged: if (root.client) {
        root.client.open([root.base + "/catalog"], function(got) { root.show(got[0]) })
    }

    Timer {
        interval: root.kClockMs
        repeat: true
        running: root.visible
        onTriggered: {
            root.nowMs = Date.now()
            root.refresh()
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.state !== null
        Label {
            Layout.fillWidth: true
            text: qsTr("Show in search")
            color: Theme.text
            wrapMode: Text.Wrap
        }
        Toggle {
            id: listedToggle
            working: root.posting("listed")
            checked: root.state !== null && root.state.listed
            onToggled: root.post({listed: listedToggle.checked})
        }
    }
    BotHint {
        visible: root.state !== null
        text: qsTr("Anyone can find the name, the description, the invite link and the aliases")
    }

    BotSectionTitle {
        visible: root.state !== null && (root.cardLive || root.stateText().length > 0)
        text: qsTr("Card in the catalog")
    }
    BotHint {
        visible: text.length > 0
        text: root.stateText()
    }
    BotFact {
        visible: root.cardLive
        label: qsTr("Last published")
        value: root.cardLive ? root.moment(root.card.issuedAt) : ""
    }
    BotFact {
        visible: root.cardLive
        label: qsTr("Name")
        value: root.cardLive ? root.state.name : ""
    }
    BotFact {
        visible: root.cardLive && root.state.about.length > 0
        label: qsTr("Description")
        value: root.cardLive ? root.state.about : ""
    }
    BotFact {
        visible: root.cardLive
        label: qsTr("Aliases")
        readonly property var shown: root.state ? root.state.aliases.filter(alias => alias.shown) : []
        value: shown.length === 0 ? qsTr("No alias")
            : shown.map(function(alias) { return App.aliasSigil + alias.alias }).join(" ")
    }
    BotHint {
        visible: text.length > 0
        text: root.workText()
    }
    BotHint {
        visible: text.length > 0
        text: !root.card || root.card.note.length === 0 ? ""
            : root.card.noNodeAnswered ? qsTr("No catalog node answered") : qsTr("The catalog did not take the card")
    }
    BotHint {
        visible: root.card !== null && root.card.note.length > 0 && root.nowMs < root.nextTryMs
        text: visible ? qsTr("Next attempt after %1").arg(root.moment(root.card.nextTryAt)) : ""
    }
    RowLayout {
        Layout.fillWidth: true
        visible: root.state !== null && root.state.listed && root.cardLive
        Label {
            id: nextUpdate
            Layout.fillWidth: true
            visible: root.nowMs < root.refreshMs && root.card !== null && !root.card.changed
            text: qsTr("Next update after %1").arg(root.cardLive ? root.moment(root.card.refreshAt) : "")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.Wrap
        }
        Item {
            Layout.fillWidth: true
            visible: !nextUpdate.visible
        }
        MenuButton {
            text: qsTr("Update")
            working: root.posting("refresh")
            enabled: root.nowMs >= root.refreshMs
            onClicked: root.post({refresh: true})
        }
    }

    BotSectionTitle {
        visible: root.state !== null
        text: qsTr("Aliases in the card")
    }
    BotHint {
        visible: root.state !== null
        text: root.state ? qsTr("Aliases that point to this account. At most %1 go into the card.")
            .arg(root.state.aliasLimit) : ""
    }
    BotHint {
        visible: root.state !== null && root.state.aliases.length === 0
        text: qsTr("No alias points to this account")
    }
    Repeater {
        model: root.state ? root.state.aliases : []
        delegate: ListBlock {
            id: aliasRow
            required property var modelData
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    Layout.fillWidth: true
                    text: App.aliasSigil + aliasRow.modelData.alias
                    color: Theme.text
                    elide: Text.ElideRight
                }
                Toggle {
                    id: aliasShown
                    working: root.posting("alias" + aliasRow.modelData.alias)
                    checked: aliasRow.modelData.shown
                    Accessible.name: App.aliasSigil + aliasRow.modelData.alias
                    onToggled: root.post({alias: aliasRow.modelData.alias, shown: aliasShown.checked})
                }
            }
        }
    }
}
