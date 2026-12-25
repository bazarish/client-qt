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
    property var requests: null
    property string answering: ""
    readonly property var shown: root.requests || []
    readonly property var targets: [root.base + "/group", root.base + "/group/requests"]
    property bool openJoining: false
    property string errorText: ""
    readonly property int kShortFingerprint: 12

    inset: Theme.contentInset
    spacing: 8
    ready: root.requests !== null
    listed: true

    function failed(problem) {
        root.errorText = problem
    }
    function refresh() {
        root.client.load(root.targets, root.show)
    }
    function show(got) {
        root.openJoining = got[0].config.joinMode === "open"
        root.requests = got[1]
    }
    function underWay(request, allow) {
        return root.answering === request.number + " " + allow && root.client !== null
            && root.client.doing("POST " + root.base + "/group/requests")
    }
    function answer(request, allow) {
        root.errorText = ""
        root.answering = request.number + " " + allow
        root.client.call("POST", root.base + "/group/requests", {number: request.number, allow: allow}, root.refresh,
            root.failed)
    }

    onClientChanged: if (root.client) { root.client.open(root.targets, root.show) }

    BotHint {
        visible: root.shown.length === 0
        text: root.openJoining ? qsTr("Joining is open") : qsTr("Nobody is waiting")
    }

    Repeater {
        model: root.shown
        delegate: ListBlock {
            id: requestRow
            required property var modelData
            Label {
                Layout.fillWidth: true
                text: requestRow.modelData.name
                color: Theme.text
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                text: requestRow.modelData.fingerprint.slice(0, root.kShortFingerprint) + "... · "
                    + new Date(requestRow.modelData.at).toLocaleString(Qt.locale(Tr.language), Locale.ShortFormat)
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
            }
            Label {
                visible: text.length > 0
                Layout.fillWidth: true
                text: requestRow.modelData.intro || ""
                color: Theme.text
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8
                spacing: 8
                MenuButton {
                    Layout.fillWidth: true
                    primary: true
                    text: qsTr("Allow")
                    working: root.underWay(requestRow.modelData, true)
                    onClicked: root.answer(requestRow.modelData, true)
                }
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Decline")
                    working: root.underWay(requestRow.modelData, false)
                    onClicked: root.answer(requestRow.modelData, false)
                }
            }
        }
    }
}
