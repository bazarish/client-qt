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
    property var requests: []
    property bool openJoining: false
    property string errorText: ""
    readonly property int kShortFingerprint: 12

    inset: Theme.contentInset
    spacing: 8

    function failed(problem) {
        root.errorText = problem
    }
    function refresh() {
        root.client.call("GET", root.base + "/group", undefined, function(data) {
            root.openJoining = data.config.joinMode === "open"
        }, root.failed)
        root.client.call("GET", root.base + "/group/requests", undefined, function(data) { root.requests = data },
            root.failed)
    }
    function answer(request, allow) {
        root.client.call("POST", root.base + "/group/requests", {number: request.number, allow: allow}, root.refresh,
            root.failed)
    }

    onClientChanged: if (root.client) { root.refresh() }

    CopyableError {
        visible: root.errorText.length > 0
        Layout.fillWidth: true
        session: root.session
        reason: root.errorText
    }

    BotHint {
        visible: root.requests.length === 0
        text: root.openJoining ? qsTr("Joining is open") : qsTr("Nobody is waiting")
    }

    Repeater {
        model: root.requests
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
                    onClicked: root.answer(requestRow.modelData, true)
                }
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Decline")
                    onClicked: root.answer(requestRow.modelData, false)
                }
            }
        }
    }
}
