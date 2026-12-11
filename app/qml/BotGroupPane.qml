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
    property var groupState: null
    property string errorText: ""
    property string savedText: ""
    readonly property int kSecondsPerHour: 3600
    readonly property int kSecondsPerDay: 86400
    readonly property int kWeekDays: 7
    readonly property int kMonthDays: 30
    readonly property var timers: [
        {seconds: 0, label: qsTr("Off")},
        {seconds: root.kSecondsPerHour, label: qsTr("1 hour")},
        {seconds: root.kSecondsPerDay, label: qsTr("1 day")},
        {seconds: root.kWeekDays * root.kSecondsPerDay, label: qsTr("7 days")},
        {seconds: root.kMonthDays * root.kSecondsPerDay, label: qsTr("30 days")}
    ]
    readonly property var languages: [
        {code: "en", name: "English"}, {code: "ru", name: "Русский"}, {code: "es", name: "Español"},
        {code: "zh", name: "中文"}, {code: "ar", name: "العربية"}
    ]

    inset: Theme.contentInset
    spacing: 8

    function failed(problem) {
        root.errorText = problem
    }
    function refresh() {
        root.client.call("GET", root.base + "/group", undefined, function(data) {
            root.groupState = data
            const config = data.config
            kind.currentIndex = config.kind === "channel" ? 1 : 0
            joining.currentIndex = config.joinMode === "approval" ? 1 : 0
            history.text = String(config.historySize)
            contacts.checked = config.contactRequests
            timer.currentIndex = Math.max(0, root.timers.findIndex(function(entry) {
                return entry.seconds === config.timer
            }))
            language.currentIndex = Math.max(0, root.languages.findIndex(function(entry) {
                return entry.code === config.language
            }))
        }, root.failed)
    }
    function save() {
        root.errorText = ""
        root.savedText = ""
        root.client.call("POST", root.base + "/group", {
            kind: kind.currentIndex === 1 ? "channel" : "group",
            joinMode: joining.currentIndex === 1 ? "approval" : "open",
            historySize: Number(history.text),
            contactRequests: contacts.checked,
            language: root.languages[language.currentIndex].code,
            timer: root.timers[timer.currentIndex].seconds
        }, function() { root.savedText = qsTr("Saved") }, root.failed)
    }

    onClientChanged: if (root.client) { root.refresh() }

    CopyableError {
        visible: root.errorText.length > 0
        Layout.fillWidth: true
        session: root.session
        reason: root.errorText
    }

    BotFact {
        label: qsTr("Members / waiting for approval / blocked")
        value: root.groupState ? (root.groupState.states.member || 0) + " / " + root.groupState.requests + " / "
            + (root.groupState.states.banned || 0) : ""
    }

    BotSectionTitle { text: qsTr("Who writes") }
    TabBar {
        id: kind
        Layout.fillWidth: true
        background: Rectangle { radius: Theme.radius; color: Theme.surface; border.color: Theme.border }
        ModeTab { text: qsTr("Group") }
        ModeTab { text: qsTr("Channel") }
    }
    BotHint {
        text: kind.currentIndex === 1 ? qsTr("Administrators post, members read") : qsTr("Every member posts")
    }

    BotSectionTitle { text: qsTr("Joining") }
    TabBar {
        id: joining
        Layout.fillWidth: true
        background: Rectangle { radius: Theme.radius; color: Theme.surface; border.color: Theme.border }
        ModeTab { text: qsTr("Open to everyone") }
        ModeTab { text: qsTr("With approval") }
    }
    BotHint {
        text: joining.currentIndex === 1 ? qsTr("An administrator approves each member")
            : qsTr("Anyone with the invite")
    }

    FormField {
        id: history
        Layout.fillWidth: true
        label: qsTr("History for new members")
        inputField.inputMethodHints: Qt.ImhDigitsOnly
        validator: IntValidator { bottom: 0 }
    }
    BotHint { text: qsTr("Posts a member receives on joining") }

    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: qsTr("Members may ask an author for contact")
            color: Theme.text
            wrapMode: Text.Wrap
        }
        Toggle { id: contacts }
    }

    BotSectionTitle { text: qsTr("Auto-delete") }
    Dropdown {
        id: timer
        Layout.fillWidth: true
        model: root.timers.map(function(entry) { return entry.label })
    }
    BotHint { text: qsTr("Members' devices delete each message this long after it is sent or read") }

    BotSectionTitle { text: qsTr("Language of the bot's messages") }
    Dropdown {
        id: language
        Layout.fillWidth: true
        model: root.languages.map(function(entry) { return entry.name })
    }

    BotHint {
        visible: root.savedText.length > 0
        text: root.savedText
        color: Theme.success
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            primary: true
            text: qsTr("Save")
            enabled: root.groupState !== null
            onClicked: root.save()
        }
    }
}
