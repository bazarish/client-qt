// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var client: null
    property var panel: null
    property var users: []
    property int total: 0
    property bool exhausted: false
    property bool loading: false
    property var selected: null
    property string errorText: ""
    property string noteText: ""
    readonly property int kPageSize: 25
    readonly property int kSearchDebounceMs: 250
    readonly property int kBytesPerMiB: 1048576
    readonly property var states: [
        {value: "all", label: qsTr("All")},
        {value: "pending", label: qsTr("Pending")},
        {value: "approved", label: qsTr("Approved")},
        {value: "banned", label: qsTr("Banned")}
    ]
    signal changed()
    signal openLogs(string query)
    spacing: 0

    function reload() {
        root.users = []
        root.exhausted = false
        root.loadPage()
    }
    function loadPage() {
        if (root.exhausted || root.loading) {
            return
        }
        root.loading = true
        const query = "/api/users?q=" + encodeURIComponent(search.text.trim())
            + "&state=" + root.states[stateChoice.currentIndex].value
            + "&limit=" + root.kPageSize + "&offset=" + root.users.length
        root.client.call("GET", query, undefined, function(data) {
            root.loading = false
            root.total = data.total
            root.users = root.users.concat(data.users)
            root.exhausted = data.users.length === 0 || root.users.length >= root.total
            root.errorText = ""
        }, function(problem) {
            root.loading = false
            root.errorText = problem
            root.exhausted = true
        })
    }
    function tagsOf(user) {
        if (user.banned) {
            return qsTr("banned")
        }
        const now = Date.now() / 1000
        const approval = user.approval === "pending" ? qsTr("pending")
            : user.approval === "approved" ? qsTr("approved") : qsTr("no account")
        const served = user.transientExpires && user.transientExpires > now ? qsTr("delegated")
            : user.heldUntil && user.heldUntil > now ? qsTr("out of service")
            : user.dest ? qsTr("lapsed") : qsTr("no address")
        return approval + ", " + served + ", " + qsTr("%1 MiB").arg(Math.round(user.quotaBytes / root.kBytesPerMiB))
    }

    function leaveItem() {
        if (root.selected === null) {
            return false
        }
        root.selected = null
        return true
    }

    Component.onCompleted: root.reload()

    Timer {
        id: debounce
        interval: root.kSearchDebounceMs
        onTriggered: root.reload()
    }

    ScrollColumn {
        visible: root.selected === null
        Layout.fillWidth: true
        Layout.fillHeight: true
        inset: Theme.contentInset
        spacing: 8

        FormField {
            id: search
            Layout.fillWidth: true
            label: qsTr("Search by fingerprint or address")
            inputField.onTextEdited: debounce.restart()
        }
        Dropdown {
            id: stateChoice
            Layout.fillWidth: true
            model: root.states.map(function(entry) { return entry.label })
            onActivated: root.reload()
        }
        BotHint {
            visible: root.noteText.length > 0
            text: root.noteText
            color: Theme.success
        }
        CopyableError {
            visible: root.errorText.length > 0
            Layout.fillWidth: true
            session: root.session
            reason: root.errorText
        }
        Label {
            Layout.fillWidth: true
            text: root.users.length >= root.total ? qsTr("Accounts: %1").arg(root.total)
                : qsTr("Accounts: %1 of %2").arg(root.users.length).arg(root.total)
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
        Repeater {
            model: root.users
            delegate: ItemDelegate {
                id: userRow
                required property var modelData
                Layout.fillWidth: true
                padding: 8
                focusPolicy: Theme.pressFocus
                background: Rectangle {
                    radius: Theme.radius
                    color: userRow.down ? Theme.pressed : (userRow.hovered ? Theme.rowHover : "transparent")
                }
                contentItem: ColumnLayout {
                    spacing: 2
                    MiddleElided {
                        Layout.fillWidth: true
                        full: userRow.modelData.user
                        color: Theme.text
                    }
                    Label {
                        Layout.fillWidth: true
                        text: root.tagsOf(userRow.modelData)
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                    }
                }
                onClicked: {
                    root.noteText = ""
                    root.selected = userRow.modelData
                }
            }
        }
        RowLayout {
            visible: !root.exhausted
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                text: qsTr("Show more")
                enabled: !root.loading
                onClicked: root.loadPage()
            }
        }
    }
    Loader {
        visible: root.selected !== null
        Layout.fillWidth: true
        Layout.fillHeight: true
        active: root.selected !== null
        sourceComponent: ServerUserPage {
            session: root.session
            client: root.client
            user: root.selected
            onDone: function(note) {
                root.selected = null
                root.noteText = note
                root.reload()
            }
        }
    }
}
