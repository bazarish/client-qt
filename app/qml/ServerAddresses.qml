// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var client: null
    property var session: null
    property string target: ""
    property bool active: false
    property var listed: null
    property string errorText: ""
    property string savedText: ""
    property bool checkDue: false
    property bool useAsked: false
    readonly property int kPollMs: 2000
    readonly property bool pending: root.listed !== null && root.listed.pending
    readonly property bool checking: root.listed !== null
        && root.listed.addresses.some(function(row) { return row.check !== null && row.check.state === "running" })
    readonly property var verdicts: ({
        running: {icon: "", text: qsTr("Checking...")},
        answers: {icon: "check", text: qsTr("Available")},
        silent: {icon: "close", text: qsTr("Does not answer")},
        stranger: {icon: "close", text: qsTr("Another server answers")}
    })
    signal shareRequested(string link)
    spacing: 8

    function verdictOf(row) {
        return row !== null && row.check !== null ? root.verdicts[row.check.state] : null
    }
    function inkOf(row) {
        return row.check === null || row.check.state === "running" ? Theme.textDim
            : row.check.state === "answers" ? Theme.success : Theme.danger
    }
    function load() {
        root.checkDue = true
        root.client.open([root.target], function(got, fresh) { root.show(got[0], fresh) }, root.listed !== null)
    }
    function refresh() {
        root.client.load([root.target], function(got) { root.show(got[0], true) })
    }
    function show(data, fresh) {
        if (root.pending && !data.pending) {
            root.checkDue = true
        }
        root.listed = data
        if (fresh && root.checkDue && !data.pending) {
            root.checkDue = false
            root.check()
        }
    }
    function change(body, done, failed) {
        root.errorText = ""
        root.client.call("PUT", root.target, body, function(data) {
            root.show(data, true)
            if (done) {
                done()
            }
        }, failed || function(problem) { root.errorText = problem })
    }
    function check() {
        if (root.listed.addresses.length > 0) {
            root.change({check: true})
        }
    }

    onActiveChanged: {
        root.listed = null
        root.errorText = ""
        if (root.active) {
            root.load()
        }
    }
    Component.onCompleted: if (root.active && root.listed === null) { root.load() }

    Timer {
        interval: root.kPollMs
        repeat: true
        running: root.active && (root.pending || root.checking)
        onTriggered: if (!root.client.busy) { root.refresh() }
    }

    Connections {
        target: I2p
        function onGatewaySaved() {
            if (root.useAsked) {
                root.useAsked = false
                I2p.useGateway(true)
            }
        }
        function onGatewayRefused(reason) {
            if (root.useAsked) {
                root.useAsked = false
                options.problem = reason
            }
        }
    }

    BotConfirm { id: confirm }

    KeyboardDialog {
        id: adding
        objectName: "addressAdding"
        property string problem: ""
        padding: 0
        height: Math.min(implicitHeight, (parent ? parent.height : implicitHeight) - 2 * Theme.spacing)
        onAboutToShow: {
            adding.problem = ""
            fields.fill(null)
        }
        header: WindowHeader {
            title: qsTr("New address")
            crumbs: root.client ? root.client.crumbs : ""
            onCloseClicked: adding.close()
        }
        contentItem: ScrollColumn {
            inset: Theme.contentInset
            spacing: 8
            FrontFields { id: fields; objectName: "addressFields"; Layout.fillWidth: true }
            CopyableError {
                visible: adding.problem.length > 0
                Layout.fillWidth: true
                session: root.session
                reason: adding.problem
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                MenuButton {
                    primary: true
                    text: qsTr("Add")
                    working: root.client !== null && root.client.doing("PUT " + root.target)
                    enabled: fields.complete
                    onClicked: {
                        adding.problem = ""
                        root.checkDue = true
                        root.change({add: fields.asked()}, function() { adding.close() },
                            function(problem) { adding.problem = problem })
                    }
                }
            }
        }
    }

    KeyboardDialog {
        id: options
        objectName: "addressOptions"
        property string address: ""
        property string problem: ""
        readonly property var row: root.listed === null ? null
            : root.listed.addresses.find(function(entry) { return entry.address === options.address }) || null
        readonly property bool inUse: I2p.transport === "gateway" && I2p.gatewayOrigin === options.address
        function show(address) {
            options.address = address
            options.problem = ""
            options.open()
        }
        padding: 0
        height: Math.min(implicitHeight, (parent ? parent.height : implicitHeight) - 2 * Theme.spacing)
        onRowChanged: if (options.opened && options.row === null) { options.close() }
        header: WindowHeader {
            title: qsTr("Address")
            crumbs: root.client ? root.client.crumbs : ""
            onCloseClicked: options.close()
        }
        contentItem: ScrollColumn {
            inset: Theme.contentInset
            spacing: 8
            BotFact { label: qsTr("Address"); value: options.address; copyable: true }
            BotFact {
                label: qsTr("Certificate")
                value: options.row === null ? "" : fields.labelOf(fields.tlsKinds, options.row.front ? options.row.front.tls : "own")
            }
            BotFact {
                visible: options.row !== null && options.row.front !== null
                label: qsTr("For other visitors")
                value: visible ? options.row.front.proxyTo || fields.labelOf(fields.covers, options.row.front.cover) : ""
            }
            CopyableError {
                visible: options.row !== null && options.row.check !== null && options.row.check.error.length > 0
                Layout.fillWidth: true
                session: root.session
                reason: visible ? options.row.check.error : ""
            }
            CopyableError {
                visible: options.problem.length > 0
                Layout.fillWidth: true
                session: root.session
                reason: options.problem
            }
            MenuButton {
                Layout.fillWidth: true
                Layout.topMargin: Theme.spacing
                enabled: options.row !== null && !I2p.gatewayChecking && !options.inUse
                text: I2p.gatewayChecking ? qsTr("Checking...")
                    : options.inUse ? qsTr("This device uses it") : qsTr("Use on this device")
                onClicked: {
                    options.problem = ""
                    root.useAsked = true
                    I2p.checkAndSaveGateway(options.row.link)
                }
            }
        }
    }

    Bones {
        visible: root.active && root.listed === null
        Layout.fillWidth: true
    }
    BotHint {
        visible: root.listed !== null && root.listed.addresses.length === 0 && !root.pending
        text: qsTr("Devices connect to the gateway at its address. It has none yet")
    }
    Repeater {
        model: root.listed !== null ? root.listed.addresses : []
        delegate: ListBlock {
            id: row
            required property var modelData
            readonly property var verdict: root.verdictOf(row.modelData)
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item {
                    visible: row.verdict !== null
                    Layout.preferredWidth: Theme.iconInline
                    Layout.preferredHeight: Theme.iconInline
                    BeamSpinner {
                        anchors.fill: parent
                        visible: row.verdict !== null && row.verdict.icon.length === 0
                        beam: 2
                        color: Theme.textDim
                        running: visible
                    }
                    Icon {
                        anchors.centerIn: parent
                        visible: row.verdict !== null && row.verdict.icon.length > 0
                        name: visible ? row.verdict.icon : ""
                        color: root.inkOf(row.modelData)
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: row.modelData.address
                    color: Theme.text
                    wrapMode: Text.WrapAnywhere
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    Layout.fillWidth: true
                    text: row.verdict !== null ? row.verdict.text : ""
                    color: root.inkOf(row.modelData)
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                }
                MenuButton {
                    iconName: "link"
                    text: qsTr("Share")
                    onClicked: root.shareRequested(row.modelData.link)
                }
                IconButton {
                    iconName: "gear"
                    Accessible.name: qsTr("Settings")
                    onClicked: options.show(row.modelData.address)
                }
                IconButton {
                    iconName: "trash"
                    Accessible.name: qsTr("Remove")
                    onClicked: confirm.ask(qsTr("Remove the address?"),
                        qsTr("%1: devices that use this address lose the gateway").arg(row.modelData.address),
                        qsTr("Remove"), true, function() { root.change({remove: row.modelData.address}) })
                }
            }
        }
    }
    CopyableError {
        visible: root.listed !== null && root.listed.error.length > 0 && !root.pending
        Layout.fillWidth: true
        session: root.session
        reason: root.listed ? root.listed.error : ""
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
    BotHint {
        visible: root.listed !== null && root.listed.addresses.length > 0
        text: qsTr("Checked from the server itself: a port closed from outside does not show here")
    }
    RowLayout {
        visible: root.listed !== null
        Layout.fillWidth: true
        spacing: 8
        Item { Layout.fillWidth: true }
        MenuButton {
            visible: root.listed !== null && root.listed.addresses.length > 0
            text: qsTr("Check")
            working: root.checking
            enabled: !root.pending
            onClicked: root.check()
        }
        MenuButton {
            iconName: "plus"
            primary: root.listed !== null && root.listed.addresses.length === 0
            text: qsTr("Add address")
            onClicked: adding.open()
        }
    }
}
