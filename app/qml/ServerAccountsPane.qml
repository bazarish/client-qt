// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ScrollColumn {
    id: root
    property var session: null
    property var client: null
    property var panel: null
    property var settings: null
    property bool fresh: false
    property alias errorText: footer.errorText
    property alias savedText: footer.savedText
    readonly property int kBytesPerMiB: 1048576
    readonly property int kMinQuotaMiB: 1
    readonly property int kMaxQuotaMiB: 1048576
    signal changed()
    signal openLogs(string query)
    inset: Theme.contentInset
    spacing: 8
    ready: root.settings !== null
    settled: root.fresh

    function load() {
        root.client.open(["/api/settings"], function(got, fresh) {
            const data = got[0]
            root.settings = data
            root.fresh = fresh
            quota.text = String(Math.round(data.defaultQuotaBytes / root.kBytesPerMiB))
            idle.text = String(data.idleDeleteDays)
        }, root.fresh)
    }
    function save() {
        const megabytes = parseInt(quota.text || "0")
        if (megabytes < root.kMinQuotaMiB || megabytes > root.kMaxQuotaMiB) {
            footer.errorText = qsTr("Storage is a whole number of MiB")
            return
        }
        root.client.call("PUT", "/api/settings", {
            defaultQuotaBytes: megabytes * root.kBytesPerMiB, idleDeleteDays: Math.max(0, parseInt(idle.text || "0"))
        }, function() {
            footer.savedText = qsTr("Saved")
        }, function(problem) { footer.errorText = problem })
    }

    Component.onCompleted: root.load()

    BotFact {
        label: qsTr("Accounts")
        value: root.settings ? String(root.settings.accounts) : ""
    }
    BotFact {
        label: qsTr("Allocated by quota")
        value: root.settings ? App.humanBytes(root.settings.allocatedBytes) : ""
    }
    BotFact {
        label: qsTr("On disk")
        value: !root.settings ? "" : root.settings.diskUsedBytes === null
            ? qsTr("unknown (%1)").arg(root.settings.diskError) : App.humanBytes(root.settings.diskUsedBytes)
    }
    BotSectionTitle { text: qsTr("New accounts") }
    FormField {
        id: quota
        Layout.fillWidth: true
        label: qsTr("Storage, MiB")
        inputField.inputMethodHints: Qt.ImhDigitsOnly
        inputField.validator: IntValidator { bottom: root.kMinQuotaMiB; top: root.kMaxQuotaMiB }
    }
    BotHint { text: qsTr("Mailbox size for new accounts") }
    FormField {
        id: idle
        Layout.fillWidth: true
        label: qsTr("Delete when idle for, days")
        inputField.inputMethodHints: Qt.ImhDigitsOnly
        inputField.validator: IntValidator { bottom: 0 }
    }
    BotHint { text: qsTr("Accounts inactive this long are deleted. 0 keeps them forever.") }
    ServerPaneFooter {
        id: footer
        Layout.fillWidth: true
        session: root.session
        client: root.client
        note: qsTr("Applies at once")
        canSave: root.settings !== null
        onSave: root.save()
    }
}
