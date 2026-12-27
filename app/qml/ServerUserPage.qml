// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ScrollColumn {
    id: root
    property var session: null
    property var client: null
    property var user: null
    property var account: null
    property string errorText: ""
    readonly property int kBytesPerMiB: 1048576
    readonly property int kMinQuotaMiB: 1
    readonly property int kMaxQuotaMiB: 1048576
    readonly property int kMsPerSecond: 1000
    readonly property bool onHold: root.user.approval === "pending" && Boolean(root.user.holdMessage)
    readonly property bool delegated: Boolean(root.user.transientExpires)
        && root.user.transientExpires * root.kMsPerSecond > Date.now()
    readonly property bool held: Boolean(root.user.heldUntil) && root.user.heldUntil * root.kMsPerSecond > Date.now()
    signal done(string note)
    inset: Theme.contentInset
    spacing: 8

    function dateOf(seconds) {
        return new Date(seconds * root.kMsPerSecond).toLocaleString(Qt.locale(Tr.language), Locale.ShortFormat)
    }
    function act(path, body, note) {
        root.errorText = ""
        root.client.call("POST", path, body, function() { root.done(note) }, function(problem) {
            root.errorText = problem
        })
    }
    function saveQuota(text) {
        const megabytes = parseInt(text || "0")
        if (megabytes < root.kMinQuotaMiB || megabytes > root.kMaxQuotaMiB) {
            root.errorText = qsTr("A quota is a whole number of MiB")
            return
        }
        root.errorText = ""
        root.client.call("PUT", "/api/quota", {user: root.user.user, quotaBytes: megabytes * root.kBytesPerMiB},
            function() { root.done(qsTr("Quota set to %1 MiB").arg(megabytes)) },
            function(problem) { root.errorText = problem })
    }

    Component.onCompleted: {
        root.client.call("GET", "/api/account?user=" + encodeURIComponent(root.user.user), undefined, function(data) {
            root.account = data
        }, function(problem) { root.account = {problem: problem} })
    }

    BotFact { label: qsTr("Fingerprint"); value: root.user.user; copyable: true }
    BotFact {
        label: qsTr("Approval")
        value: root.user.banned ? qsTr("banned") : root.user.approval === "pending" ? qsTr("pending")
            : root.user.approval === "approved" ? qsTr("approved") : qsTr("none")
    }
    BotFact {
        visible: root.user.banned
        label: qsTr("Reason")
        value: root.user.banReason || "-"
    }
    BotFact {
        visible: Boolean(root.user.holdMessage)
        label: qsTr("Message")
        value: root.user.holdMessage || ""
    }
    BotFact { label: qsTr("Registered"); value: root.dateOf(root.user.registeredAt) }
    BotFact {
        label: qsTr("Address")
        value: root.user.dest || qsTr("none published")
        copyable: Boolean(root.user.dest)
    }
    BotFact {
        label: qsTr("Delegation")
        value: root.delegated ? qsTr("until %1").arg(root.dateOf(root.user.transientExpires))
            : root.held ? qsTr("out of service, until %1").arg(root.dateOf(root.user.heldUntil))
            : root.user.delegatedAt ? qsTr("lapsed, last %1").arg(root.dateOf(root.user.delegatedAt)) : qsTr("none")
    }
    BotFact {
        label: qsTr("Mailbox")
        ready: root.account !== null
        value: root.account === null ? "" : root.account.problem ? qsTr("unknown (%1)").arg(root.account.problem)
            : qsTr("%1 of %2").arg(App.humanBytes(root.account.usedBytes)).arg(App.humanBytes(root.account.quotaBytes))
    }
    BotFact {
        label: qsTr("Devices")
        ready: root.account !== null
        value: root.account === null ? "" : root.account.problem ? qsTr("unknown") : String(root.account.devices)
    }
    BotFact {
        visible: Boolean(root.user.sweepAt)
        label: qsTr("Deletion date")
        value: root.user.sweepAt ? root.dateOf(root.user.sweepAt) : ""
    }
    Dialog {
        id: actionDialog
        property string heading: ""
        property string text: ""
        property string fieldLabel: ""
        property string acceptText: ""
        property bool danger: false
        property bool needsText: false
        property var action: null

        function ask(heading, text, fieldLabel, fieldText, acceptText, danger, action) {
            actionDialog.heading = heading
            actionDialog.text = text
            actionDialog.fieldLabel = fieldLabel
            actionDialog.needsText = false
            actionField.text = fieldText
            actionDialog.acceptText = acceptText
            actionDialog.danger = danger
            actionDialog.action = action
            actionDialog.open()
        }

        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
        leftPadding: 0
        rightPadding: 0
        background: DialogFrame { destructive: actionDialog.danger }
        header: WindowHeader {
            title: actionDialog.heading
            showClose: false
        }
        footer: DialogButtons {
            acceptText: actionDialog.acceptText
            danger: actionDialog.danger
            acceptEnabled: !actionDialog.needsText || actionField.displayText.trim().length > 0
            onAccepted: actionDialog.accept()
            onRejected: actionDialog.reject()
        }
        onAccepted: actionDialog.action(actionField.text.trim())
        contentItem: ColumnLayout {
            spacing: 8
            Label {
                visible: actionDialog.text.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: Theme.headerInset
                Layout.rightMargin: Theme.headerInset
                wrapMode: Text.Wrap
                color: Theme.text
                text: actionDialog.text
            }
            FormField {
                id: actionField
                visible: actionDialog.fieldLabel.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: Theme.headerInset
                Layout.rightMargin: Theme.headerInset
                label: actionDialog.fieldLabel
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: 8
        spacing: 8

        MenuButton {
            visible: root.user.banned
            Layout.fillWidth: true
            text: qsTr("Lift the ban")
            working: root.client.doing("POST /api/unban")
            enabled: working || !root.client.acting
            onClicked: actionDialog.ask(qsTr("Lift the ban"), qsTr("The key may register again"), "", "",
                qsTr("Lift the ban"), false, function() {
                    root.act("/api/unban", {user: root.user.user}, qsTr("Ban lifted"))
                })
        }
        BotHint {
            visible: !root.user.banned && root.user.approval === "none"
            text: qsTr("Registered on the portal but not opened in the app yet. Nothing to approve.")
        }
        MenuButton {
            visible: !root.user.banned && root.user.approval === "pending"
            Layout.fillWidth: true
            primary: true
            text: root.onHold ? qsTr("Return to service") : qsTr("Approve")
            working: root.client.doing("POST /api/approve")
            enabled: working || !root.client.acting
            onClicked: actionDialog.ask(root.onHold ? qsTr("Back into service") : qsTr("Approval"),
                root.onHold ? qsTr("The app publishes the address again within a minute")
                    : qsTr("The account is served from now on"), "", "",
                root.onHold ? qsTr("Return to service") : qsTr("Approve"), false, function() {
                    root.act("/api/approve", {user: root.user.user},
                        root.onHold ? qsTr("Back in service") : qsTr("Approved"))
                })
        }
        MenuButton {
            visible: !root.user.banned
            Layout.fillWidth: true
            text: qsTr("Storage quota")
            working: root.client.doing("PUT /api/quota")
            enabled: working || !root.client.acting
            onClicked: actionDialog.ask(qsTr("Storage quota"), "", qsTr("MiB"),
                String(Math.max(root.kMinQuotaMiB, Math.round(root.user.quotaBytes / root.kBytesPerMiB))),
                qsTr("Save"), false, root.saveQuota)
        }
        MenuButton {
            visible: !root.user.banned && (root.user.approval === "approved" || root.onHold)
            Layout.fillWidth: true
            text: root.onHold ? qsTr("Message to the owner") : qsTr("Take out of service")
            working: root.client.doing("POST /api/undelegate")
            enabled: working || !root.client.acting
            onClicked: {
                actionDialog.ask(root.onHold ? qsTr("Message to the owner") : qsTr("Take out of service"),
                    root.onHold ? qsTr("Changes the message the owner sees. The account stays stopped.")
                        : qsTr("Revokes the address. The account waits for approval again, and its owner sees this message."),
                    qsTr("Message"), root.onHold ? root.user.holdMessage : qsTr("Service for this account has been stopped"),
                    root.onHold ? qsTr("Update message") : qsTr("Undelegate"), false, function(message) {
                        root.act("/api/undelegate", {user: root.user.user, message: message},
                            root.onHold ? qsTr("Message updated") : qsTr("Undelegated, the account is on hold"))
                    })
                actionDialog.needsText = true
            }
        }
        MenuButton {
            visible: !root.user.banned
            Layout.fillWidth: true
            danger: true
            text: qsTr("Delete account")
            working: root.client.doing("POST /api/delete")
            enabled: working || !root.client.acting
            onClicked: actionDialog.ask(qsTr("Delete this account?"), qsTr("Deletes the account. The key can register again."),
                "", "", qsTr("Delete"), true, function() {
                    root.act("/api/delete", {user: root.user.user}, qsTr("Account deleted"))
                })
        }
        MenuButton {
            visible: !root.user.banned
            Layout.fillWidth: true
            danger: true
            text: qsTr("Ban key")
            working: root.client.doing("POST /api/ban")
            enabled: working || !root.client.acting
            onClicked: actionDialog.ask(qsTr("Ban this key?"), qsTr("Deletes the account. The key cannot register again."),
                qsTr("Reason shown to the key"), "", qsTr("Ban"), true, function(reason) {
                    root.act("/api/ban", {user: root.user.user, reason: reason}, qsTr("Key banned"))
                })
        }
    }
}
