// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ItemDelegate {
    id: root
    property var session: null
    property string host: ""
    property string name: ""
    property bool active: false
    property bool online: false
    property bool answered: false
    property string problem: ""
    property var counts: ({bot: 0, group: 0, seeder: 0})
    readonly property int kRefreshMs: 60000
    readonly property int kDotSize: 10

    function refresh() {
        if (client.busy || !root.session) {
            return
        }
        client.call("GET", "/ui/accounts", undefined, function(accounts) {
            const counted = {bot: 0, group: 0, seeder: 0}
            for (const account of accounts) {
                if (counted[account.kind] !== undefined) {
                    counted[account.kind] += 1
                }
            }
            root.counts = counted
            root.online = true
            root.answered = true
        }, function(problem) {
            root.problem = problem
            root.online = false
            root.answered = true
        })
    }

    onActiveChanged: if (root.active) { root.refresh() }
    Component.onCompleted: if (root.active) { root.refresh() }

    BotHostClient {
        id: client
        session: root.session
        host: root.host
    }

    Timer {
        interval: root.kRefreshMs
        repeat: true
        running: root.active
        onTriggered: root.refresh()
    }

    padding: 10
    focusPolicy: Theme.pressFocus
    background: Rectangle {
        radius: Theme.radius
        color: root.down ? Theme.pressed : (root.hovered ? Theme.rowHover : "transparent")
    }

    contentItem: RowLayout {
        spacing: 12
        Item {
            Layout.preferredWidth: Theme.iconInline
            Layout.preferredHeight: Theme.iconInline
            BeamSpinner {
                anchors.fill: parent
                visible: client.busy
                running: client.busy
                beam: 2
                color: Theme.textDim
            }
            Rectangle {
                anchors.centerIn: parent
                visible: !client.busy && root.answered
                width: root.kDotSize
                height: root.kDotSize
                radius: root.kDotSize / 2
                color: root.online ? Theme.success : Theme.textFaint
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label {
                Layout.fillWidth: true
                text: root.name
                color: Theme.text
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                text: root.answered && !root.online
                    ? root.problem
                    : qsTr("Bots %1 · Groups %2 · Seeders %3").arg(root.counts.bot).arg(root.counts.group)
                        .arg(root.counts.seeder)
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
            }
        }
    }
}
