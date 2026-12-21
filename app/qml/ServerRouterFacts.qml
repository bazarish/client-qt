// Bazarish project (c) 2026
import QtQuick
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var client: null
    property string query: ""
    property var router: null
    property string errorText: ""
    spacing: 8

    function networkText(router) {
        const lines = []
        for (const family of [["IPv4", router.v4], ["IPv6", router.v6]]) {
            if (family[1]) {
                lines.push(family[0] + ": " + family[1].status + (family[1].error ? ", " + family[1].error : ""))
            }
        }
        return lines.join("\n")
    }
    function load() {
        root.client.call("GET", "/api/service-router?" + root.query, undefined, function(data) {
            root.router = data
        }, function(problem) { root.errorText = problem })
    }

    MenuButton {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing
        iconName: "satellite"
        text: qsTr("I2P router")
        onClicked: facts.open()
    }

    KeyboardDialog {
        id: facts
        padding: 0
        height: Math.min(implicitHeight, (parent ? parent.height : implicitHeight) - 2 * Theme.spacing)
        onAboutToShow: {
            root.errorText = ""
            root.load()
        }
        header: WindowHeader {
            title: qsTr("I2P router")
            onCloseClicked: facts.close()
        }
        contentItem: ScrollColumn {
            inset: Theme.contentInset
            spacing: 8
            CopyableError {
                visible: root.errorText.length > 0
                Layout.fillWidth: true
                session: root.session
                reason: root.errorText
            }
            ColumnLayout {
                visible: root.router !== null
                Layout.fillWidth: true
                spacing: 8
                BotFact { label: qsTr("Version"); value: root.router ? root.router.version : "" }
                BotFact { label: qsTr("Uptime"); value: root.router ? App.humanUptime(root.router.uptimeSeconds) : "" }
                BotFact {
                    label: qsTr("Network")
                    value: root.router ? root.networkText(root.router) : ""
                }
                BotFact {
                    label: qsTr("Tunnels in / out / transit")
                    value: root.router ? root.router.tunnels.inbound + " / " + root.router.tunnels.outbound + " / "
                        + root.router.tunnels.transit : ""
                }
                BotFact {
                    label: qsTr("Traffic received / sent")
                    value: root.router ? App.humanBytes(root.router.traffic.receivedBytes) + " / "
                        + App.humanBytes(root.router.traffic.sentBytes) : ""
                }
                BotFact {
                    label: qsTr("Routers known")
                    value: root.router ? String(root.router.netDb.routers) : ""
                }
            }
        }
    }
}
