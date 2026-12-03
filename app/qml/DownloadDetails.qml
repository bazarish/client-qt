// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ScrollView {
    id: root
    required property var sheet
    required property var row

    readonly property bool swarm: root.sheet.swarmPhases.indexOf(root.row.phase) >= 0
    readonly property string dateFormat: "d MMM yyyy hh:mm"

    contentWidth: availableWidth
    clip: true

    component Fact: RowLayout {
        property string label: ""
        property string value: ""
        property string icon: ""
        property color iconColor: Theme.text
        Layout.fillWidth: true
        spacing: 6
        Icon {
            visible: parent.icon.length > 0
            name: parent.icon
            color: parent.iconColor
            size: Theme.iconInline
            weight: 2.5
        }
        Label {
            text: parent.label
            color: Theme.textDim
        }
        Label {
            Layout.fillWidth: true
            text: parent.value
            color: Theme.text
            horizontalAlignment: Text.AlignRight
            wrapMode: Text.Wrap
        }
    }

    component LongFact: ColumnLayout {
        property string label: ""
        property string value: ""
        Layout.fillWidth: true
        spacing: 2
        Label {
            text: parent.label
            color: Theme.textDim
        }
        Label {
            Layout.fillWidth: true
            text: parent.value
            color: Theme.text
            wrapMode: Text.WrapAnywhere
        }
    }

    ColumnLayout {
        width: root.availableWidth
        spacing: 0

        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.contentInset
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Rectangle {
                    Layout.alignment: Qt.AlignTop
                    width: root.sheet.kDirectionBadge
                    height: width
                    radius: width / 2
                    color: Theme.surfaceAlt
                    Icon {
                        anchors.centerIn: parent
                        name: root.row.own ? "up" : "down"
                        color: root.row.own ? Theme.green : Theme.accent
                        size: root.sheet.kDirectionIcon
                        weight: 2.5
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        Layout.fillWidth: true
                        text: root.row.name
                        color: Theme.text
                        font.weight: Font.Medium
                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    }
                    Label {
                        Layout.fillWidth: true
                        text: root.sheet.stateText(root.row)
                        color: root.row.phase === "failed" || root.row.lost.length > 0 ? Theme.danger : Theme.textDim
                        wrapMode: Text.Wrap
                    }
                }
            }

            Label {
                visible: root.row.phase === "failed" && root.row.error.length > 0
                Layout.fillWidth: true
                text: root.row.error
                color: Theme.danger
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            }

            Rectangle {
                visible: root.sheet.showsProgress(root.row)
                Layout.fillWidth: true
                height: 4
                radius: 2
                color: Theme.deep
                Rectangle {
                    width: parent.width * Math.max(0, Math.min(1, root.row.progress))
                    height: parent.height
                    radius: 2
                    color: Theme.greenFill
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: 8
                MenuButton {
                    visible: root.row.path.length > 0 && root.row.lost.length === 0
                    iconName: "folder"
                    text: qsTr("Show in folder")
                    onClicked: root.sheet.session.showInFolder(root.row.path)
                }
                MenuButton {
                    visible: root.row.lost.length > 0
                    text: qsTr("Specify new location")
                    onClicked: root.sheet.relocate(root.row)
                }
                MenuButton {
                    enabled: root.sheet.canShare(root.row)
                    iconName: "share"
                    text: qsTr("Share")
                    onClicked: root.sheet.share(root.row)
                }
                MenuButton {
                    visible: root.sheet.canStop(root.row)
                    iconName: "stop"
                    text: qsTr("Stop seeding")
                    onClicked: root.sheet.session.stopSharing(root.row.id)
                }
                MenuButton {
                    iconName: "trash"
                    danger: true
                    text: qsTr("Remove")
                    onClicked: root.sheet.session.cancelTransfer(root.row.id)
                }
            }
        }

        Hairline { }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.contentInset
            spacing: 8

            Fact {
                visible: value.length > 0
                label: qsTr("Size")
                value: root.sheet.sizeText(root.row)
            }
            Fact {
                visible: root.swarm
                icon: "up"
                iconColor: Theme.green
                label: qsTr("Seeders")
                value: root.row.seeders
            }
            Fact {
                visible: root.swarm
                icon: "down"
                iconColor: Theme.danger
                label: qsTr("Leechers")
                value: root.row.leechers
            }
            Fact {
                visible: root.swarm && !root.row.own
                label: qsTr("Download speed")
                value: root.sheet.perSecond(root.row.downloadRate)
            }
            Fact {
                visible: root.swarm
                label: qsTr("Upload speed")
                value: root.sheet.perSecond(root.row.uploadRate)
            }
            Fact {
                visible: !root.row.own
                label: qsTr("Downloaded since start")
                value: App.humanBytes(root.row.downloaded)
            }
            Fact {
                label: qsTr("Uploaded since start")
                value: App.humanBytes(root.row.uploaded)
            }
            Fact {
                label: qsTr("Added")
                value: Qt.formatDateTime(new Date(root.row.addedAt), root.dateFormat)
            }
            Fact {
                visible: root.row.seedUntil > 0 && root.row.phase === "seeding"
                label: qsTr("Seeding until")
                value: Qt.formatDateTime(new Date(root.row.seedUntil), root.dateFormat)
            }
            Fact {
                visible: root.row.chat.length > 0
                label: qsTr("Chat")
                value: root.row.chat
            }
            Fact {
                icon: root.row.encrypted ? "lock" : "file"
                iconColor: root.row.encrypted ? Theme.green : Theme.textDim
                label: root.row.encrypted ? qsTr("The content is encrypted") : qsTr("The content is not encrypted")
            }
            LongFact {
                visible: root.row.path.length > 0
                label: qsTr("Location")
                value: root.row.path
            }
            LongFact {
                visible: root.row.infoHash.length > 0
                label: qsTr("Info hash")
                value: root.row.infoHash
            }
        }

        ColumnLayout {
            visible: root.row.files.length > 0
            Layout.fillWidth: true
            spacing: 0
            Hairline { }
            Fact {
                Layout.margins: Theme.contentInset
                label: qsTr("Files")
                value: root.row.files.length
            }
            Repeater {
                model: root.row.files
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.contentInset
                    Layout.rightMargin: Theme.contentInset
                    Layout.bottomMargin: 8
                    spacing: 8
                    Icon {
                        Layout.alignment: Qt.AlignTop
                        name: "file"
                        color: Theme.textDim
                        size: Theme.iconInline
                    }
                    Label {
                        Layout.fillWidth: true
                        text: modelData.path
                        color: Theme.text
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    }
                    Label {
                        Layout.alignment: Qt.AlignTop
                        text: App.humanBytes(modelData.size)
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                    }
                }
            }
        }
    }
}
