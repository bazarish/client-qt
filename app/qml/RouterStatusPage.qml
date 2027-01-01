// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root

    readonly property int kSliderHandle: 14
    readonly property int kSliderTrackHeight: 4
    readonly property int kSliderHeight: 18

    function privacyText(level) {
        if (level === 0) {
            return qsTr("One transit router in the tunnel between you and the rest of the "
                + "network. The fastest.")
        }
        if (level === 1) {
            return qsTr("One or two transit routers, chosen at random.")
        }
        return qsTr("Three transit routers in the tunnels, the I2P default. The highest latency.")
    }

    Timer {
        interval: 2000
        repeat: true
        running: root.opened
        triggeredOnStart: true
        onTriggered: I2p.refresh()
    }

    DestinationSheet { id: destinationSheet }

    component StatRow: RowLayout {
        property string label: ""
        property string value: ""
        Layout.fillWidth: true
        Label { text: label; color: Theme.textDim; Layout.fillWidth: true }
        Label { text: value; color: Theme.text; font.weight: Font.Medium }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("I2P router")
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.bottomMargin: Theme.radius
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                width: root.width
                spacing: 14

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 10

                    Label { text: qsTr("Status"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }

                    Label {
                        visible: !I2p.running && !I2p.gatewayEnabled
                        text: I2p.samEnabled
                            ? qsTr("No router answering at the address below")
                            : I2p.proxyUnreachable
                            ? qsTr("The SOCKS proxy does not answer")
                            : I2p.knownRouters < I2p.minKnownRouters
                            ? qsTr("No network database yet")
                            : qsTr("Not running")
                        color: Theme.textDim; wrapMode: Text.Wrap; Layout.fillWidth: true
                    }

                    Label {
                        visible: I2p.gatewayEnabled
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("The router is at %1").arg(I2p.gatewayHost)
                        color: Theme.text
                    }
                    Label {
                        visible: App.session !== null && App.session.gatewayRefusal.length > 0
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: App.session ? qsTr("The gateway refused a link to the server: %1")
                            .arg(App.session.gatewayRefusal) : ""
                        color: Theme.danger
                    }

                    RowLayout {
                        visible: I2p.running && !I2p.gatewayEnabled
                        Layout.fillWidth: true
                        spacing: 8
                        Rectangle {
                            Layout.alignment: Qt.AlignVCenter
                            implicitWidth: 8; implicitHeight: 8; radius: 4
                            color: I2p.paused ? Theme.textDim : I2p.ready ? Theme.greenFill : Theme.warn
                        }
                        Label {
                            text: I2p.paused ? qsTr("Paused: no account is switched on")
                                : I2p.ready ? qsTr("Running") : qsTr("Starting")
                            color: Theme.text; Layout.fillWidth: true
                            wrapMode: Text.Wrap
                        }
                    }

                    ColumnLayout {
                        visible: I2p.running && !I2p.samEnabled && !I2p.gatewayEnabled
                        Layout.fillWidth: true
                        spacing: 6
                        StatRow { label: qsTr("Routers known"); value: I2p.knownRouters }
                        StatRow { label: qsTr("Floodfills"); value: I2p.floodfills }
                        StatRow { visible: !I2p.paused; label: qsTr("Inbound tunnels"); value: I2p.inboundTunnels }
                        StatRow { visible: !I2p.paused; label: qsTr("Outbound tunnels"); value: I2p.outboundTunnels }
                    }
                }
                Hairline { visible: I2p.running }

                ColumnLayout {
                    visible: I2p.running
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 8
                    Label {
                        text: qsTr("Local destinations (%1)").arg(I2p.destinations.length)
                        color: Theme.textDim; font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Label {
                        visible: I2p.destinations.length === 0
                        text: qsTr("No destination is being served")
                        color: Theme.textDim; font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap; Layout.fillWidth: true
                    }
                    Repeater {
                        model: I2p.destinations
                        delegate: Rectangle {
                            id: destRow
                            required property var modelData
                            readonly property bool opens: modelData.detailKnown && modelData.state !== "unlinked"
                                && !modelData.localRoute && !I2p.samEnabled
                            Layout.fillWidth: true
                            radius: Theme.radiusSmall
                            color: !opens ? Theme.surface
                                : destTap.pressed ? Theme.pressed
                                : destHover.hovered ? Theme.surfaceAlt
                                : Theme.surface
                            border.color: Theme.border
                            implicitHeight: destCol.implicitHeight + 12
                            HoverHandler {
                                id: destHover
                                enabled: destRow.opens
                                cursorShape: Qt.PointingHandCursor
                            }
                            TapHandler {
                                id: destTap
                                enabled: destRow.opens
                                onTapped: destinationSheet.show(destRow.modelData.host, destRow.modelData.label, root)
                            }
                            ColumnLayout {
                                id: destCol
                                anchors.fill: parent
                                anchors.margins: 6
                                spacing: 2
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Rectangle {
                                        Layout.alignment: Qt.AlignVCenter
                                        implicitWidth: 8; implicitHeight: 8; radius: 4
                                        color: modelData.state === "building" ? Theme.warn
                                            : modelData.state === "closing" || modelData.state === "unlinked"
                                            ? Theme.textDim
                                            : Theme.greenFill
                                    }
                                    Label {
                                        text: modelData.label
                                        color: Theme.text; font.weight: Font.Medium
                                        Layout.fillWidth: true; elide: Text.ElideRight
                                    }
                                }
                                Label {
                                    id: destStatus
                                    readonly property string stateText:
                                        modelData.state === "published" ? qsTr("published")
                                        : modelData.state === "ready" ? qsTr("ready")
                                        : modelData.state === "closing" ? qsTr("closing")
                                        : modelData.state === "unlinked" ? qsTr("no connection")
                                        : qsTr("building")
                                    // LeaseSets, not peers: one encrypted address costs two of them.
                                    readonly property string full:
                                        qsTr("%1 \u00b7 tunnels %2 in / %3 out \u00b7 "
                                            + "%4 leasesets")
                                            .arg(stateText).arg(modelData.tunnelsIn)
                                            .arg(modelData.tunnelsOut).arg(modelData.leaseSets)
                                    readonly property string compact:
                                        qsTr("%1 \u00b7 %2 in / %3 out \u00b7 %4 leasesets")
                                            .arg(stateText).arg(modelData.tunnelsIn)
                                            .arg(modelData.tunnelsOut).arg(modelData.leaseSets)
                                    TextMetrics { id: fullWidth; font: destStatus.font; text: destStatus.full }
                                    text: modelData.localRoute ? qsTr("gateway routing")
                                        : I2p.samEnabled || modelData.state === "unlinked" ? stateText
                                        : fullWidth.advanceWidth <= width ? full : compact
                                    color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                    wrapMode: Text.Wrap; Layout.fillWidth: true
                                }
                                Label {
                                    text: modelData.host
                                    color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                    elide: Text.ElideRight; Layout.fillWidth: true
                                }
                            }
                        }
                    }
                }
                Hairline { visible: !I2p.gatewayEnabled }

                ColumnLayout {
                    visible: !I2p.gatewayEnabled
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 8
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Label { text: qsTr("Tunnel length"); color: Theme.text; font.weight: Font.Medium }
                        Slider {
                            id: privacySlider
                            Layout.fillWidth: true
                            Layout.topMargin: 2
                            implicitHeight: root.kSliderHeight
                            from: 0
                            to: 2
                            stepSize: 1
                            snapMode: Slider.SnapAlways
                            value: I2p.privacyLevel
                            onMoved: I2p.privacyLevel = value
                            background: FillBar {
                                x: privacySlider.leftPadding
                                y: privacySlider.topPadding
                                    + (privacySlider.availableHeight - height) / 2
                                width: privacySlider.availableWidth
                                height: root.kSliderTrackHeight
                                border.color: Theme.border2
                                border.width: 1
                                share: privacySlider.position
                            }
                            handle: Rectangle {
                                x: privacySlider.leftPadding + privacySlider.visualPosition
                                    * (privacySlider.availableWidth - width)
                                y: privacySlider.topPadding
                                    + (privacySlider.availableHeight - height) / 2
                                implicitWidth: root.kSliderHandle
                                implicitHeight: root.kSliderHandle
                                radius: width / 2
                                color: Theme.text
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: -4
                            Label {
                                text: "min"; color: Theme.textDim; font.pixelSize: Theme.fontSmall
                            }
                            Label {
                                text: "middle"; color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                horizontalAlignment: Text.AlignHCenter
                                Layout.fillWidth: true
                            }
                            Label {
                                text: "max"; color: Theme.textDim; font.pixelSize: Theme.fontSmall
                            }
                        }
                        Label {
                            text: root.privacyText(I2p.privacyLevel)
                            color: Theme.textDim; font.pixelSize: Theme.fontSmall
                            wrapMode: Text.Wrap; Layout.fillWidth: true
                        }
                        Label {
                            text: qsTr("Calls always use the shortest tunnel to keep latency down.")
                            color: Theme.textFaint; font.pixelSize: Theme.fontSmall
                            wrapMode: Text.Wrap; Layout.fillWidth: true
                        }
                    }
                }
                Rectangle {
                    visible: I2p.running && !I2p.gatewayEnabled
                    Layout.fillWidth: true; height: 1; color: Theme.border
                }

                ColumnLayout {
                    visible: I2p.running && !I2p.gatewayEnabled
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 8
                    Label {
                        visible: !I2p.transportsUnread
                        text: qsTr("Direct network connections: %1").arg(I2p.transports.length)
                        color: Theme.textDim; font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Label {
                        visible: I2p.transportsUnread
                        text: qsTr("The list of direct connections could not be read")
                        color: Theme.danger; font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Label {
                        visible: I2p.transports.length === 0 && !I2p.transportsUnread
                        text: qsTr("No direct transport connections yet")
                        color: Theme.textDim; font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Item {
                        id: transportList
                        visible: I2p.transports.length > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: 180
                        readonly property string listed: I2p.transports.join("\n")
                        property bool copied: false
                        ScrollView {
                            anchors.fill: parent
                            TextArea {
                                objectName: "transports"
                                readOnly: true
                                selectByMouse: true
                                wrapMode: TextArea.NoWrap
                                text: transportList.listed
                                color: Theme.text
                                font.pixelSize: Theme.fontSmall
                                background: Rectangle {
                                    color: Theme.surface; radius: Theme.radiusSmall; border.color: Theme.border
                                }
                            }
                        }
                        IconButton {
                            id: copyTransports
                            objectName: "copyTransports"
                            Accessible.name: qsTr("Copy")
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 2
                            iconName: transportList.copied ? "check" : "copy"
                            tint: transportList.copied ? Theme.green : Theme.textDim
                            background: Rectangle {
                                radius: Theme.radiusSmall
                                color: copyTransports.down ? Theme.pressed
                                    : (copyTransports.hovered ? Theme.surfaceAlt : Theme.surface)
                            }
                            onClicked: {
                                App.copyText(transportList.listed)
                                transportList.copied = true
                                transportCopied.restart()
                            }
                        }
                        Timer { id: transportCopied; interval: 1500; onTriggered: transportList.copied = false }
                    }
                }
                Hairline { visible: !I2p.samEnabled && !I2p.gatewayEnabled }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 8
                    visible: !I2p.samEnabled && !I2p.gatewayEnabled
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            Layout.fillWidth: true
                            Label { text: qsTr("Show I2P logs"); color: Theme.text }
                            Label {
                                text: qsTr("Surface libi2pd's own logging (debugging)")
                                color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                        }
                        Toggle {
                            checked: I2p.loggingEnabled
                            onToggled: I2p.loggingEnabled = checked
                        }
                    }
                }
            }
        }
    }
}
