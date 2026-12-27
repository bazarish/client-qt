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
    property string savedText: ""
    property real coveredBelow: 0
    readonly property var speaker: page.item !== null ? page.item : root
    property int asked: 0
    property bool known: false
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
        root.exhausted = false
        root.loading = false
        root.asked += 1
        root.loadPage(0)
    }
    function loadPage(from) {
        if (root.exhausted || root.loading) {
            return
        }
        root.loading = true
        const asked = root.asked
        const query = "/api/users?q=" + encodeURIComponent(search.displayText.trim())
            + "&state=" + root.states[stateChoice.currentIndex].value
            + "&limit=" + root.kPageSize + "&offset=" + from
        root.client.load([query], function(got) {
            const data = got[0]
            if (asked !== root.asked) {
                return
            }
            root.loading = false
            root.known = true
            root.total = data.total
            root.users = root.users.slice(0, from).concat(data.users)
            root.exhausted = data.users.length === 0 || root.users.length >= root.total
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
        root.client.disown()
        if (root.loading) {
            root.reload()
        }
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
        ready: root.known
        listed: true
        coveredBelow: root.coveredBelow

        FormField {
            id: search
            Layout.fillWidth: true
            label: qsTr("Search by fingerprint or address")
            onDisplayTextChanged: debounce.restart()
        }
        Dropdown {
            id: stateChoice
            Layout.fillWidth: true
            model: root.states.map(function(entry) { return entry.label })
            onActivated: root.reload()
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
                padding: 12
                focusPolicy: Theme.pressFocus
                background: BlockFrame { pressed: userRow.down; hovered: userRow.hovered }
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
                    root.savedText = ""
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
                working: root.loading
                onClicked: root.loadPage(root.users.length)
            }
        }
    }
    Loader {
        id: page
        visible: root.selected !== null
        Layout.fillWidth: true
        Layout.fillHeight: true
        active: root.selected !== null
        sourceComponent: ServerUserPage {
            session: root.session
            client: root.client
            user: root.selected
            coveredBelow: root.coveredBelow
            onDone: function(note) {
                root.selected = null
                root.client.disown()
                root.savedText = note
                root.reload()
            }
        }
    }
}
