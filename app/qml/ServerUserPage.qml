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
    signal back()
    signal done(string note)
    inset: Theme.contentInset
    spacing: 8

    function dateOf(seconds) {
        return new Date(seconds * root.kMsPerSecond).toLocaleString(Qt.locale(), Locale.ShortFormat)
    }
    function act(path, body, note) {
        root.errorText = ""
        root.client.call("POST", path, body, function() { root.done(note) }, function(problem) {
            root.errorText = problem
        })
    }
    function saveQuota() {
        const megabytes = parseInt(quota.text || "0")
        if (megabytes < root.kMinQuotaMiB || megabytes > root.kMaxQuotaMiB) {
            root.errorText = qsTr("A quota is a whole number of MiB")
            return
        }
        root.client.call("PUT", "/api/quota", {user: root.user.user, quotaBytes: megabytes * root.kBytesPerMiB},
            function() { root.done(qsTr("Quota set to %1 MiB").arg(megabytes)) },
            function(problem) { root.errorText = problem })
    }

    Component.onCompleted: {
        root.client.call("GET", "/api/account?user=" + encodeURIComponent(root.user.user), undefined, function(data) {
            root.account = data
        }, function(problem) { root.account = {problem: problem} })
    }

    BotConfirm { id: confirm }

    MenuButton {
        iconName: "back"
        text: qsTr("All users")
        onClicked: root.back()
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
        value: root.account === null ? "..." : root.account.problem ? qsTr("unknown (%1)").arg(root.account.problem)
            : qsTr("%1 of %2").arg(App.humanBytes(root.account.usedBytes)).arg(App.humanBytes(root.account.quotaBytes))
    }
    BotFact {
        label: qsTr("Devices")
        value: root.account === null ? "..." : root.account.problem ? qsTr("unknown") : String(root.account.devices)
    }
    BotFact {
        visible: Boolean(root.user.sweepAt)
        label: qsTr("Deletion date")
        value: root.user.sweepAt ? root.dateOf(root.user.sweepAt) : ""
    }
    CopyableError {
        visible: root.errorText.length > 0
        Layout.fillWidth: true
        session: root.session
        reason: root.errorText
    }

    ColumnLayout {
        visible: root.user.banned
        Layout.fillWidth: true
        spacing: 8
        BotHint { text: qsTr("The key may register again") }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                text: qsTr("Lift the ban")
                enabled: !root.client.busy
                onClicked: root.act("/api/unban", {user: root.user.user}, qsTr("Ban lifted"))
            }
        }
    }

    ColumnLayout {
        visible: !root.user.banned
        Layout.fillWidth: true
        spacing: 8

        BotSectionTitle { text: qsTr("Storage quota") }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            FormField {
                id: quota
                Layout.fillWidth: true
                label: qsTr("MiB")
                text: String(Math.max(root.kMinQuotaMiB, Math.round(root.user.quotaBytes / root.kBytesPerMiB)))
                inputField.validator: IntValidator { bottom: root.kMinQuotaMiB; top: root.kMaxQuotaMiB }
            }
            MenuButton {
                Layout.alignment: Qt.AlignBottom
                text: qsTr("Save")
                enabled: !root.client.busy
                onClicked: root.saveQuota()
            }
        }

        BotSectionTitle {
            visible: root.user.approval === "pending"
            text: root.onHold ? qsTr("Back into service") : qsTr("Approval")
        }
        BotHint {
            visible: root.user.approval === "pending"
            text: root.onHold ? qsTr("The app publishes the address again within a minute")
                : qsTr("The account is served from now on")
        }
        RowLayout {
            visible: root.user.approval === "pending"
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                primary: true
                text: root.onHold ? qsTr("Return to service") : qsTr("Approve")
                enabled: !root.client.busy
                onClicked: root.act("/api/approve", {user: root.user.user},
                    root.onHold ? qsTr("Back in service") : qsTr("Approved"))
            }
        }
        BotHint {
            visible: root.user.approval === "none"
            text: qsTr("Registered on the portal but not opened in the app yet. Nothing to approve.")
        }

        BotSectionTitle {
            visible: root.user.approval === "approved" || root.onHold
            text: root.onHold ? qsTr("Message to the owner") : qsTr("Take out of service")
        }
        BotHint {
            visible: root.user.approval === "approved" || root.onHold
            text: root.onHold ? qsTr("Changes the message the owner sees. The account stays stopped.")
                : qsTr("Revokes the address. The account waits for approval again, and its owner sees this message.")
        }
        FormField {
            id: holdNote
            visible: root.user.approval === "approved" || root.onHold
            Layout.fillWidth: true
            label: qsTr("Message")
            text: root.onHold ? root.user.holdMessage : qsTr("Service for this account has been stopped")
        }
        RowLayout {
            visible: root.user.approval === "approved" || root.onHold
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                text: root.onHold ? qsTr("Update message") : qsTr("Undelegate")
                enabled: !root.client.busy && holdNote.text.trim().length > 0
                onClicked: root.act("/api/undelegate", {user: root.user.user, message: holdNote.text.trim()},
                    root.onHold ? qsTr("Message updated") : qsTr("Undelegated, the account is on hold"))
            }
        }

        BotSectionTitle { text: qsTr("Delete") }
        BotHint { text: qsTr("Deletes the account. The key can register again.") }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                danger: true
                text: qsTr("Delete account")
                enabled: !root.client.busy
                onClicked: confirm.ask(qsTr("Delete this account?"), qsTr("The key may register again"),
                    qsTr("Delete"), true, function() {
                        root.act("/api/delete", {user: root.user.user}, qsTr("Account deleted"))
                    })
            }
        }

        BotSectionTitle { text: qsTr("Ban") }
        BotHint { text: qsTr("Deletes the account. The key cannot register again.") }
        FormField {
            id: banReason
            Layout.fillWidth: true
            label: qsTr("Reason shown to the key")
            placeholder: qsTr("Banned")
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                danger: true
                text: qsTr("Ban key")
                enabled: !root.client.busy
                onClicked: confirm.ask(qsTr("Ban this key?"), qsTr("It will not register here again"), qsTr("Ban"), true,
                    function() {
                        root.act("/api/ban", {user: root.user.user, reason: banReason.text.trim()}, qsTr("Key banned"))
                    })
            }
        }
    }
}
