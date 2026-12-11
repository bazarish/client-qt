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
    property var config: null
    property var users: []
    property var names: ({})
    property string errorText: ""
    property string savedText: ""
    readonly property real kBytesPerGigabyte: 1024 * 1024 * 1024
    readonly property int kQuotaSteps: 100
    readonly property int kShortFingerprint: 12

    inset: Theme.contentInset
    spacing: 8

    function failed(problem) {
        root.errorText = problem
    }
    function gigabytes(bytes) {
        return Math.round(bytes / root.kBytesPerGigabyte * root.kQuotaSteps) / root.kQuotaSteps
    }
    function bytesOf(text) {
        return Math.round(Number(text) * root.kBytesPerGigabyte)
    }
    function refresh() {
        root.client.call("GET", root.base + "/seeder", undefined, function(data) {
            root.config = data.config
            root.users = data.users
            autoAccept.checked = data.config.autoAccept
            quota.text = String(root.gigabytes(data.config.defaultQuota))
            fileLimit.text = String(data.config.defaultFileLimit)
        }, root.failed)
    }
    function save() {
        root.errorText = ""
        root.savedText = ""
        root.client.call("POST", root.base + "/seeder", {autoAccept: autoAccept.checked,
            defaultQuota: root.bytesOf(quota.text), defaultFileLimit: Number(fileLimit.text)},
            function() { root.savedText = qsTr("Saved") }, root.failed)
    }
    function act(body) {
        root.errorText = ""
        root.client.call("POST", root.base + "/seeder/users", body, root.refresh, root.failed)
    }
    function serviceText(service) {
        return service === "pending" ? qsTr("Waiting for approval") : service === "active" ? qsTr("Served")
            : service === "suspended" ? qsTr("Suspended") : service
    }

    onClientChanged: if (root.client) {
        root.client.call("GET", root.base + "/contacts", undefined, function(contacts) {
            const known = {}
            for (const contact of contacts) {
                known[contact.fingerprint] = contact.name
            }
            root.names = known
        }, root.failed)
        root.refresh()
    }

    CopyableError {
        visible: root.errorText.length > 0
        Layout.fillWidth: true
        session: root.session
        reason: root.errorText
    }

    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: qsTr("Serve new users without approval")
            color: Theme.text
            wrapMode: Text.Wrap
        }
        Toggle { id: autoAccept }
    }
    FormField {
        id: quota
        Layout.fillWidth: true
        label: qsTr("Quota for a new user, GB")
        inputField.inputMethodHints: Qt.ImhFormattedNumbersOnly
        validator: DoubleValidator { bottom: 0 }
    }
    FormField {
        id: fileLimit
        Layout.fillWidth: true
        label: qsTr("File limit for a new user")
        inputField.inputMethodHints: Qt.ImhDigitsOnly
        validator: IntValidator { bottom: 0 }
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
            enabled: root.config !== null
            onClicked: root.save()
        }
    }

    BotSectionTitle { text: qsTr("Users") }
    BotHint {
        visible: root.users.length === 0
        text: qsTr("Nobody uses this seeder yet")
    }
    Repeater {
        model: root.users
        delegate: ColumnLayout {
            id: userRow
            required property var modelData
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 4
            Label {
                Layout.fillWidth: true
                text: root.names[userRow.modelData.fingerprint]
                    || userRow.modelData.fingerprint.slice(0, root.kShortFingerprint) + "..."
                color: Theme.text
                elide: Text.ElideRight
            }
            BotHint {
                text: root.serviceText(userRow.modelData.service) + " · "
                    + qsTr("%1 of %2, files: %3 of %4").arg(App.humanBytes(userRow.modelData.used))
                        .arg(App.humanBytes(userRow.modelData.quota)).arg(userRow.modelData.files)
                        .arg(userRow.modelData.fileLimit)
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                FormField {
                    id: ownQuota
                    Layout.fillWidth: true
                    label: qsTr("Quota, GB")
                    text: String(root.gigabytes(userRow.modelData.quota))
                    inputField.inputMethodHints: Qt.ImhFormattedNumbersOnly
                    validator: DoubleValidator { bottom: 0 }
                }
                MenuButton {
                    Layout.alignment: Qt.AlignBottom
                    text: qsTr("Set")
                    onClicked: root.act({fingerprint: userRow.modelData.fingerprint, quota: root.bytesOf(ownQuota.text)})
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                FormField {
                    id: ownFiles
                    Layout.fillWidth: true
                    label: qsTr("File limit")
                    text: String(userRow.modelData.fileLimit)
                    inputField.inputMethodHints: Qt.ImhDigitsOnly
                    validator: IntValidator { bottom: 0 }
                }
                MenuButton {
                    Layout.alignment: Qt.AlignBottom
                    text: qsTr("Set")
                    onClicked: root.act({fingerprint: userRow.modelData.fingerprint, fileLimit: Number(ownFiles.text)})
                }
            }
            ButtonRow {
                Layout.fillWidth: true
                MenuButton {
                    primary: userRow.modelData.service !== "active"
                    text: userRow.modelData.service === "active" ? qsTr("Suspend") : qsTr("Serve")
                    onClicked: root.act({fingerprint: userRow.modelData.fingerprint,
                        service: userRow.modelData.service === "active" ? "suspended" : "active"})
                }
                MenuButton {
                    danger: true
                    text: qsTr("Remove")
                    onClicked: root.client.call("DELETE", root.base + "/seeder/users/"
                        + encodeURIComponent(userRow.modelData.fingerprint), undefined, root.refresh, root.failed)
                }
            }
        }
    }
}
