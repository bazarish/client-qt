// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var client: null
    property var session: null
    property string query: ""
    property bool active: false
    property var front: null
    property bool editing: false
    property string errorText: ""
    property string savedText: ""
    readonly property bool pending: root.front !== null && root.front.pending !== null
    readonly property bool set: root.front !== null && root.front.applied !== null
    readonly property bool wizard: root.front !== null && (root.editing || (!root.set && !root.pending))
    readonly property int kFrontPollMs: 3000
    readonly property int kDefaultPort: 443
    spacing: 8

    function urlOf(spec) {
        const host = spec.name.indexOf(":") >= 0 ? "[" + spec.name + "]" : spec.name
        return "https://" + host + (spec.port === root.kDefaultPort ? "" : ":" + spec.port)
    }
    function refresh() {
        if (!root.active || root.query.length === 0 || root.client === null) {
            return
        }
        const asked = root.query
        root.client.load(["/api/service-front?" + asked], function(got) {
            if (asked === root.query) {
                root.front = got[0]
            }
        })
    }
    function put(asked) {
        root.errorText = ""
        root.client.call("PUT", "/api/service-front?" + root.query, asked, function(data) {
            root.front = data
            root.editing = false
        }, function(problem) { root.errorText = problem })
    }

    BotConfirm { id: confirm; objectName: "frontConfirm" }

    Component.onCompleted: root.refresh()
    onActiveChanged: {
        root.front = null
        root.editing = false
        root.errorText = ""
        root.refresh()
    }
    onQueryChanged: {
        root.front = null
        root.refresh()
    }
    onWizardChanged: {
        if (root.wizard) {
            fields.fill(root.front.pending || root.front.applied)
        }
    }

    Timer {
        interval: root.kFrontPollMs
        repeat: true
        running: root.active && root.pending
        onTriggered: root.refresh()
    }

    Bones {
        visible: root.active && root.query.length > 0 && root.front === null
        Layout.fillWidth: true
    }
    CopyableError {
        visible: root.front !== null && root.front.error.length > 0 && !root.pending
        Layout.fillWidth: true
        session: root.session
        reason: root.front ? root.front.error : ""
    }
    RowLayout {
        visible: root.pending
        Layout.fillWidth: true
        spacing: 8
        BeamSpinner {
            Layout.preferredWidth: Theme.iconInline
            Layout.preferredHeight: Theme.iconInline
            beam: 2
            color: Theme.textDim
            running: root.pending
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("Applying...")
            color: Theme.textDim
            wrapMode: Text.Wrap
        }
    }

    ColumnLayout {
        visible: root.front !== null && !root.wizard
        Layout.fillWidth: true
        spacing: 8
        BotFact {
            label: qsTr("Public address")
            value: root.set ? root.urlOf(root.front.applied) : ""
            copyable: root.set
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                text: qsTr("Change address")
                enabled: !root.pending
                onClicked: root.editing = true
            }
            IconButton {
                objectName: "frontRemove"
                visible: root.set
                enabled: !root.pending
                iconName: "trash"
                Accessible.name: qsTr("Remove")
                onClicked: confirm.ask(qsTr("Remove the address?"),
                    qsTr("%1: the portal and the reseed no longer open at this address")
                        .arg(root.urlOf(root.front.applied)),
                    qsTr("Remove"), true, function() { root.put({remove: true}) })
            }
        }
    }

    ColumnLayout {
        visible: root.wizard
        Layout.fillWidth: true
        spacing: 10
        FrontFields { id: fields; portal: true; Layout.fillWidth: true }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            MenuButton {
                visible: root.editing
                text: qsTr("Cancel")
                onClicked: root.editing = false
            }
            MenuButton {
                primary: true
                text: qsTr("Apply")
                working: root.client.doing("PUT /api/service-front?" + root.query)
                enabled: fields.complete
                onClicked: root.put(fields.asked())
            }
        }
    }
}
