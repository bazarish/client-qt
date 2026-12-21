// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

RowLayout {
    id: root
    property bool busy: false
    property string text: qsTr("Waiting for the registry")
    property string opId: ""
    property bool opSeen: false
    readonly property bool opRunning: root.opId.length > 0
    readonly property string stage: root.opRunning && !root.opSeen ? qsTr("In the queue")
        : (App.session ? App.session.aliasStage : "")
    function follow(id) {
        root.opSeen = false
        root.opId = id
    }
    Connections {
        target: App.session
        ignoreUnknownSignals: true
        function onOperationsChanged() {
            if (!root.opRunning) {
                return
            }
            if (App.session.operationRunning(root.opId)) {
                root.opSeen = true
            } else if (root.opSeen) {
                root.opId = ""
                root.opSeen = false
            }
        }
    }
    visible: busy || opRunning
    Layout.fillWidth: true
    spacing: 8
    BeamSpinner {
        Layout.preferredWidth: Theme.iconInline
        Layout.preferredHeight: Theme.iconInline
        beam: 2
        color: Theme.textDim
        running: root.visible
    }
    Label {
        text: root.stage.length > 0 ? root.stage : root.text
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }
}
