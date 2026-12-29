// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Rectangle {
    id: root
    property var session: null
    property var client: null
    property var owner: null
    property var window: null
    readonly property string failure: root.owner && root.owner.errorText ? root.owner.errorText : ""
    readonly property string saved: root.owner && root.owner.savedText ? root.owner.savedText : ""
    readonly property bool silent: root.failure.length === 0 && root.client !== null
        && root.client.silence.length > 0
    readonly property bool told: root.failure.length > 0 || root.silent || root.saved.length > 0
    readonly property bool good: root.failure.length === 0 && !root.silent
    readonly property int kPadding: 10
    readonly property int kSavedMs: 6000
    readonly property int kEdge: 8
    readonly property real covered: root.visible ? root.height + root.kEdge : 0

    function dismiss() {
        if (root.failure.length > 0) {
            root.owner.errorText = ""
        } else {
            root.owner.savedText = ""
        }
    }
    function silenceText() {
        const at = root.client.answeredAt
        return root.client.silence + (at > 0 ? "\n" + qsTr("Data as of %1").arg(new Date(at)
            .toLocaleTimeString(Qt.locale(Tr.language), Locale.ShortFormat)) : "")
    }

    onWindowChanged: root.parent = root.window.contentItem.parent
    z: 2
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.margins: root.kEdge
    visible: root.told
    implicitHeight: line.implicitHeight + 2 * root.kPadding
    radius: Theme.radius
    color: root.good ? Theme.bubbleOut : Theme.dangerFill
    border.color: root.good ? Theme.green : Theme.danger

    Timer {
        interval: root.kSavedMs
        running: root.good && root.saved.length > 0
        onTriggered: root.dismiss()
    }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
    }

    RowLayout {
        id: line
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.margins: root.kPadding
        spacing: 8
        CopyableError {
            Layout.fillWidth: true
            session: root.good ? null : root.session
            reason: root.failure.length > 0 ? root.failure : root.silent ? root.silenceText() : root.saved
            textColor: root.good ? Theme.selectedInk : Theme.dangerInk
        }
        MenuButton {
            visible: root.silent
            text: qsTr("Retry")
            onClicked: root.client.retry()
        }
        IconButton {
            visible: !root.silent
            iconName: "close"
            Accessible.name: qsTr("Close")
            onClicked: root.dismiss()
        }
    }
}
