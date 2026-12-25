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
    property string changing: ""
    readonly property var targets: [root.base + "/seeder", root.base + "/contacts"]
    readonly property real kBytesPerGigabyte: 1024 * 1024 * 1024
    readonly property int kQuotaSteps: 100
    readonly property int kShortFingerprint: 12

    inset: Theme.contentInset
    spacing: 8
    ready: root.config !== null
    listed: true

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
        root.client.load(root.targets, root.show)
    }
    function show(got) {
        const known = {}
        for (const contact of got[1]) {
            known[contact.fingerprint] = contact.name
        }
        root.names = known
        root.config = got[0].config
        root.users = got[0].users
    }
    function save() {
        root.errorText = ""
        root.client.call("POST", root.base + "/seeder", {autoAccept: autoAccept.checked,
            defaultQuota: root.bytesOf(quota.text), defaultFileLimit: Number(fileLimit.text)},
            root.refresh, root.failed)
    }
    function nameOf(user) {
        return root.names[user.fingerprint] || user.fingerprint.slice(0, root.kShortFingerprint) + "..."
    }
    function openDefaults() {
        autoAccept.checked = root.config.autoAccept
        quota.text = String(root.gigabytes(root.config.defaultQuota))
        fileLimit.text = String(root.config.defaultFileLimit)
        defaults.open()
    }
    function openLimits(user) {
        limits.fingerprint = user.fingerprint
        limits.heading = root.nameOf(user)
        ownQuota.text = String(root.gigabytes(user.quota))
        ownFiles.text = String(user.fileLimit)
        limits.open()
    }
    function act(body) {
        root.errorText = ""
        root.changing = body.fingerprint + (body.service || "")
        root.client.call("POST", root.base + "/seeder/users", body, root.refresh, root.failed)
    }
    function changingNow(what) {
        return root.changing === what && root.client !== null
            && root.client.doing("POST " + root.base + "/seeder/users")
    }
    function serviceText(service) {
        return service === "pending" ? qsTr("Waiting for approval") : service === "active" ? qsTr("Served")
            : service === "suspended" ? qsTr("Suspended") : service
    }

    onClientChanged: if (root.client) {
        root.client.open(root.targets, root.show)
    }

    RowLayout {
        Layout.fillWidth: true
        BotSectionTitle {
            Layout.fillWidth: true
            Layout.topMargin: 0
            text: qsTr("Users")
        }
        IconButton {
            iconName: "gear"
            working: root.client !== null && root.client.doing("POST " + root.base + "/seeder")
            Accessible.name: qsTr("New users")
            onClicked: root.openDefaults()
        }
    }
    BotHint {
        visible: root.users.length === 0
        text: qsTr("Nobody uses this seeder yet")
    }
    Repeater {
        model: root.users
        delegate: ListBlock {
            id: userRow
            required property var modelData
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Label {
                        Layout.fillWidth: true
                        text: root.nameOf(userRow.modelData)
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.fillWidth: true
                        text: root.serviceText(userRow.modelData.service)
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                    }
                    Label {
                        Layout.fillWidth: true
                        text: App.humanBytes(userRow.modelData.used) + "/" + App.humanBytes(userRow.modelData.quota)
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        elide: Text.ElideRight
                    }
                }
                IconButton {
                    iconName: "gear"
                    working: root.changingNow(userRow.modelData.fingerprint)
                    Accessible.name: qsTr("Limits")
                    onClicked: root.openLimits(userRow.modelData)
                }
                IconButton {
                    iconName: "trash"
                    working: root.client !== null && root.client.doing("DELETE " + root.base + "/seeder/users/"
                        + encodeURIComponent(userRow.modelData.fingerprint))
                    Accessible.name: qsTr("Remove")
                    onClicked: confirm.ask(qsTr("Remove %1?").arg(root.nameOf(userRow.modelData)),
                        qsTr("The seeder stops keeping this user's files"), qsTr("Remove"), true, function() {
                            root.client.call("DELETE", root.base + "/seeder/users/"
                                + encodeURIComponent(userRow.modelData.fingerprint), undefined, root.refresh, root.failed)
                        })
                }
            }
            MenuButton {
                Layout.alignment: Qt.AlignRight
                primary: userRow.modelData.service !== "active"
                text: userRow.modelData.service === "active" ? qsTr("Suspend") : qsTr("Serve")
                working: root.changingNow(userRow.modelData.fingerprint + "active")
                    || root.changingNow(userRow.modelData.fingerprint + "suspended")
                onClicked: root.act({fingerprint: userRow.modelData.fingerprint,
                    service: userRow.modelData.service === "active" ? "suspended" : "active"})
            }
        }
    }

    BotConfirm { id: confirm }

    KeyboardDialog {
        id: defaults
        padding: 0
        header: WindowHeader {
            title: qsTr("New users")
            crumbs: root.client ? root.client.crumbs : ""
            showClose: false
        }
        footer: DialogButtons {
            acceptText: qsTr("Save")
            onAccepted: defaults.accept()
            onRejected: defaults.reject()
        }
        onAccepted: root.save()
        contentItem: ColumnLayout {
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 14
                Layout.rightMargin: 14
                Layout.topMargin: 14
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
                Layout.leftMargin: 14
                Layout.rightMargin: 14
                label: qsTr("Quota for a new user, GB")
                inputField.inputMethodHints: Qt.ImhFormattedNumbersOnly
                validator: DoubleValidator { bottom: 0 }
            }
            FormField {
                id: fileLimit
                Layout.fillWidth: true
                Layout.leftMargin: 14
                Layout.rightMargin: 14
                Layout.bottomMargin: 14
                label: qsTr("File limit for a new user")
                inputField.inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 0 }
            }
        }
    }

    KeyboardDialog {
        id: limits
        property string fingerprint: ""
        property string heading: ""
        header: WindowHeader {
            title: limits.heading
            crumbs: root.client ? root.client.crumbs : ""
            showClose: false
        }
        footer: DialogButtons {
            acceptText: qsTr("Save")
            onAccepted: limits.accept()
            onRejected: limits.reject()
        }
        onAccepted: root.act({fingerprint: limits.fingerprint, quota: root.bytesOf(ownQuota.text),
            fileLimit: Number(ownFiles.text)})
        contentItem: ColumnLayout {
            spacing: 8
            FormField {
                id: ownQuota
                Layout.fillWidth: true
                Layout.leftMargin: 14
                Layout.rightMargin: 14
                Layout.topMargin: 14
                label: qsTr("Quota, GB")
                inputField.inputMethodHints: Qt.ImhFormattedNumbersOnly
                validator: DoubleValidator { bottom: 0 }
            }
            FormField {
                id: ownFiles
                Layout.fillWidth: true
                Layout.leftMargin: 14
                Layout.rightMargin: 14
                Layout.bottomMargin: 14
                label: qsTr("File limit")
                inputField.inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 0 }
            }
        }
    }
}
