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
    property var members: []
    property bool known: false
    property string changing: ""
    property string filter: "all"
    property string errorText: ""
    readonly property int kShortFingerprint: 12
    readonly property int kMsPerMinute: 60000
    readonly property int kMsPerHour: 3600000
    readonly property int kMsPerDay: 86400000
    readonly property var filters: [
        {key: "all", label: qsTr("Everyone")},
        {key: "member", label: qsTr("In the group")},
        {key: "admin", label: qsTr("Administrators")},
        {key: "pending", label: qsTr("Waiting")},
        {key: "offline", label: qsTr("Offline")},
        {key: "banned", label: qsTr("Blocked")}
    ]
    readonly property var shown: root.members.filter(function(member) {
        const asked = search.displayText.trim().toLowerCase()
        return root.inFilter(member, root.filter)
            && (asked.length === 0 || member.name.toLowerCase().includes(asked) || member.fingerprint.includes(asked))
    })

    inset: Theme.contentInset
    spacing: 8
    ready: root.known
    listed: true

    function failed(problem) {
        root.errorText = problem
    }
    function inFilter(member, key) {
        if (key === "all") {
            return true
        }
        if (key === "admin") {
            return member.admin
        }
        if (key === "offline") {
            return member.offlineSince > 0
        }
        return member.state === key
    }
    function show(data) {
        const listed = data.filter(function(member) { return member.state !== "left" })
        listed.sort(function(a, b) { return (b.admin - a.admin) || a.name.localeCompare(b.name) })
        root.members = listed
        root.known = true
    }
    function refresh() {
        root.client.open([root.base + "/group/members"], function(got) { root.show(got[0]) }, root.known)
    }
    function act(member, action) {
        root.errorText = ""
        root.changing = member.fingerprint
        root.client.call("POST", root.base + "/group/members", {fingerprint: member.fingerprint, action: action},
            root.show, root.failed)
    }
    function stateText(member) {
        const parts = []
        if (member.admin) {
            parts.push(qsTr("administrator"))
        }
        if (member.state === "naming") {
            parts.push(qsTr("choosing a name"))
        } else if (member.state === "pending") {
            parts.push(qsTr("waiting"))
        } else if (member.state === "banned") {
            parts.push(qsTr("blocked"))
        }
        if (member.offlineSince > 0) {
            const away = Date.now() - member.offlineSince
            parts.push(away >= root.kMsPerDay ? qsTr("offline %1 d").arg(Math.floor(away / root.kMsPerDay))
                : away >= root.kMsPerHour ? qsTr("offline %1 h").arg(Math.floor(away / root.kMsPerHour))
                : qsTr("offline %1 min").arg(Math.max(1, Math.floor(away / root.kMsPerMinute))))
        }
        if (member.joinedAt) {
            parts.push(new Date(member.joinedAt).toLocaleDateString(Qt.locale(Tr.language), Locale.ShortFormat))
        }
        return parts.join(" · ")
    }

    onClientChanged: if (root.client) { root.refresh() }

    BotConfirm { id: confirm }

    TextField {
        id: search
        Layout.fillWidth: true
        placeholderText: qsTr("Name or fingerprint")
    }
    Flow {
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: root.filters
            delegate: MenuButton {
                required property var modelData
                text: modelData.label + " " + root.members.filter(function(member) {
                    return root.inFilter(member, modelData.key)
                }).length
                green: root.filter === modelData.key
                onClicked: root.filter = modelData.key
            }
        }
    }

    BotHint {
        visible: root.shown.length === 0
        text: root.members.length === 0 ? qsTr("Nobody has joined yet") : qsTr("Nobody matches")
    }

    Repeater {
        model: root.shown
        delegate: ListBlock {
            id: memberRow
            required property var modelData
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Label {
                        Layout.fillWidth: true
                        text: memberRow.modelData.name.length > 0 ? memberRow.modelData.name : qsTr("no name yet")
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.fillWidth: true
                        text: memberRow.modelData.fingerprint.slice(0, root.kShortFingerprint) + "..."
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        text: root.stateText(memberRow.modelData)
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                    }
                }
                IconButton {
                    id: memberMore
                    iconName: "more"
                    working: root.changing === memberRow.modelData.fingerprint && root.client !== null
                        && root.client.doingAny("POST")
                    Accessible.name: qsTr("Actions")
                    onClicked: memberMenu.popup(memberMore, 0, memberMore.height)
                }
                ContextMenu {
                    id: memberMenu
                    ContextMenuItem {
                        text: qsTr("Copy the fingerprint")
                        onTriggered: App.copyText(memberRow.modelData.fingerprint)
                    }
                    ContextMenuItem {
                        visible: memberRow.modelData.state === "member"
                        height: visible ? implicitHeight : 0
                        text: memberRow.modelData.admin ? qsTr("Remove administrator") : qsTr("Make administrator")
                        onTriggered: root.act(memberRow.modelData, memberRow.modelData.admin ? "unadmin" : "admin")
                    }
                    ContextMenuItem {
                        visible: memberRow.modelData.state === "member"
                        height: visible ? implicitHeight : 0
                        text: memberRow.modelData.contactable ? qsTr("Refuse contact requests") : qsTr("Accept contact requests")
                        onTriggered: root.act(memberRow.modelData,
                            memberRow.modelData.contactable ? "uncontactable" : "contactable")
                    }
                    ContextMenuItem {
                        visible: memberRow.modelData.state === "member" && !memberRow.modelData.admin
                        height: visible ? implicitHeight : 0
                        danger: true
                        text: qsTr("Exclude")
                        onTriggered: confirm.ask(qsTr("Exclude %1?").arg(memberRow.modelData.name),
                            qsTr("They can join again"), qsTr("Exclude"), true,
                            function() { root.act(memberRow.modelData, "exclude") })
                    }
                    ContextMenuItem {
                        visible: memberRow.modelData.state === "banned"
                        height: visible ? implicitHeight : 0
                        text: qsTr("Unblock")
                        onTriggered: root.act(memberRow.modelData, "unblock")
                    }
                    ContextMenuItem {
                        visible: memberRow.modelData.state !== "member" && memberRow.modelData.state !== "banned"
                        height: visible ? implicitHeight : 0
                        danger: true
                        text: qsTr("Block")
                        onTriggered: confirm.ask(qsTr("Block %1?").arg(memberRow.modelData.name),
                            qsTr("Returning will not be possible"), qsTr("Block"), true,
                            function() { root.act(memberRow.modelData, "block") })
                    }
                }
            }
        }
    }
}
