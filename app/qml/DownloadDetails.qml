// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ListView {
    id: root
    required property var sheet
    required property var row
    property var files: null

    readonly property bool checking: root.row.phase === "checking"
    // A copy made in the store when seeding a phone document: its key stays with the core.
    readonly property bool seededFromStore: root.row.stored && root.row.peer.length === 0
    readonly property bool fetching: root.row.phase === "downloading" || root.row.phase === "info"
    readonly property string dateFormat: "d MMM yyyy hh:mm"
    readonly property int kToggleSize: 36
    readonly property int kHaveBarWidth: 60
    readonly property int kPercent: 100
    readonly property real kIdleOpacity: 0.4
    readonly property int kHaveTextWidth: 40
    readonly property int kPeersShown: 5

    function resumeToFetch() {
        if (root.sheet.canResume(root.row)) {
            root.sheet.toggle(root.row)
        }
    }
    function topPeers(peers) {
        return peers.slice().sort((a, b) => b.have - a.have).slice(0, root.kPeersShown)
    }

    clip: true
    model: root.files || []
    ScrollBar.vertical: ScrollBar {}

    component Fact: RowLayout {
        property string label: ""
        property string value: ""
        property string icon: ""
        property color iconColor: Theme.text
        property string rate: ""
        property string rateIcon: ""
        property color rateColor: Theme.text
        property bool link: false
        signal valueClicked()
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
            id: valueLabel
            Layout.fillWidth: true
            text: parent.value
            color: parent.link ? Theme.green : Theme.text
            font.underline: parent.link && valueHover.hovered
            horizontalAlignment: Text.AlignRight
            wrapMode: Text.Wrap
            HoverHandler {
                id: valueHover
                enabled: valueLabel.parent.link
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                enabled: valueLabel.parent.link
                onTapped: valueLabel.parent.valueClicked()
            }
        }
        Icon {
            visible: parent.rateIcon.length > 0
            name: parent.rateIcon
            color: parent.rateColor
            size: Theme.iconInline
            weight: 2.5
        }
        Label {
            visible: parent.rate.length > 0
            text: parent.rate
            color: Theme.text
        }
    }

    component PeerRow: RowLayout {
        required property var modelData
        Layout.fillWidth: true
        Layout.leftMargin: Theme.iconInline + 6
        spacing: 8
        Label {
            Layout.fillWidth: true
            text: modelData.host
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
        Rectangle {
            Layout.preferredWidth: root.kHaveBarWidth
            height: 4
            radius: 2
            color: Theme.deep
            Rectangle {
                width: parent.width * modelData.have
                height: parent.height
                radius: 2
                color: Theme.greenFill
            }
        }
        Label {
            Layout.preferredWidth: root.kHaveTextWidth
            horizontalAlignment: Text.AlignRight
            text: Math.floor(modelData.have * root.kPercent) + "%"
            color: Theme.text
            font.pixelSize: Theme.fontSmall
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

    header: ColumnLayout {
        width: root.width
        spacing: 0

        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.contentInset
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Item {
                    Layout.alignment: Qt.AlignTop
                    implicitWidth: root.kToggleSize
                    implicitHeight: root.kToggleSize
                    IconButton {
                        id: toggle
                        readonly property bool running: root.sheet.canPause(root.row)
                        anchors.fill: parent
                        enabled: !root.checking && (toggle.running || root.sheet.canResume(root.row))
                        opacity: enabled ? 1 : root.kIdleOpacity
                        iconName: toggle.running ? "blocked" : "signal"
                        Accessible.name: toggle.running ? qsTr("Stop") : qsTr("Resume")
                        background: Rectangle {
                            radius: Theme.radiusSmall
                            color: toggle.down ? Theme.pressed : (toggle.hovered ? Theme.controlHover : Theme.control)
                            border.color: Theme.controlEdge
                        }
                        onClicked: root.sheet.toggle(root.row)
                    }
                    BeamSpinner {
                        anchors.fill: parent
                        visible: root.sheet.settling(root.row)
                        beam: root.sheet.kBeam
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: root.sheet.kArrowGap
                        Icon {
                            Layout.alignment: Qt.AlignTop
                            Layout.topMargin: (nameMetrics.height - Theme.iconInline) / 2
                            name: root.row.own ? "up" : "down"
                            color: root.row.own ? Theme.green : Theme.accent
                            size: Theme.iconInline
                            weight: 2.5
                        }
                        Label {
                            id: nameLabel
                            Layout.fillWidth: true
                            text: root.row.name
                            color: Theme.text
                            font.weight: Font.Medium
                            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                        }
                        FontMetrics {
                            id: nameMetrics
                            font: nameLabel.font
                        }
                    }
                    Label {
                        id: statusLine
                        Layout.fillWidth: true
                        rightPadding: term.visible ? term.width : 0
                        text: root.sheet.statusText(root.row)
                        color: root.row.phase === "failed" || root.row.lost.length > 0 ? Theme.danger : Theme.textDim
                        wrapMode: Text.Wrap
                        SeedTermButton {
                            id: term
                            x: Math.min(statusLine.contentWidth, statusLine.width - width)
                            anchors.verticalCenter: parent.verticalCenter
                            sheet: root.sheet
                            row: root.row
                        }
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

            Loader {
                readonly property string kind: root.sheet.session.playableKind(root.row.name)
                active: !root.row.folder && kind.length > 0 && !root.seededFromStore
                visible: active
                Layout.fillWidth: true
                sourceComponent: kind === "video" ? videoCard : filePlayer
            }
            Component {
                id: filePlayer
                FilePlayer {
                    session: root.sheet.session
                    stored: root.row.stored
                    entry: ({
                        e2eId: root.row.id,
                        peer: root.row.peer,
                        attName: root.row.name,
                        attSize: root.row.size,
                        outgoing: root.row.own,
                        localPath: root.row.stored ? "" : root.row.path,
                        downloading: root.fetching,
                        transferStage: ""
                    })
                    onSaveRequested: root.resumeToFetch()
                }
            }
            Component {
                id: videoCard
                VideoCard {
                    session: root.sheet.session
                    e2eId: root.row.id
                    name: root.row.name
                    size: root.row.size
                    stored: root.row.stored
                    path: root.row.stored ? "" : root.row.path
                    peer: root.row.peer
                    outgoing: root.row.own
                    fetching: root.fetching
                    onSaveRequested: root.resumeToFetch()
                    onRefused: window.showToast(qsTr("The video format does not suit streaming"))
                }
            }

            RowLayout {
                readonly property real share: Math.max(0, Math.min(1, root.row.progress))
                visible: root.sheet.showsProgress(root.row)
                Layout.fillWidth: true
                spacing: 8
                Rectangle {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    height: 4
                    radius: 2
                    color: Theme.deep
                    Rectangle {
                        width: parent.width * parent.parent.share
                        height: parent.height
                        radius: 2
                        color: Theme.greenFill
                    }
                }
                Label {
                    text: Math.floor(parent.share * root.kPercent) + "%"
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
            }

            MenuButton {
                visible: !root.row.stored && root.row.path.length > 0 && root.row.lost.length === 0
                Layout.fillWidth: true
                iconName: "folder"
                text: qsTr("Show on disk")
                onClicked: root.sheet.session.showInFolder(root.row.path)
            }
            MenuButton {
                visible: root.row.stored && !root.seededFromStore
                enabled: root.row.progress >= 1
                Layout.fillWidth: true
                iconName: "save"
                text: qsTr("Save as")
                onClicked: root.sheet.saveStored(root.row)
            }
            MenuButton {
                visible: root.row.lost.length > 0 && Qt.platform.os !== "android"
                Layout.fillWidth: true
                text: qsTr("Specify new location")
                onClicked: root.sheet.relocate(root.row)
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                MenuButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    iconName: "share"
                    enabled: root.sheet.canShare(root.row)
                    text: qsTr("Share")
                    onClicked: root.sheet.share(root.row)
                }
                MenuButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    iconName: "trash"
                    danger: true
                    text: qsTr("Delete")
                    onClicked: root.sheet.remove(root.row)
                }
            }
        }

        Hairline { }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.contentInset
            spacing: 8

            Fact {
                icon: root.row.encrypted ? "lock" : "file"
                iconColor: root.row.encrypted ? Theme.green : Theme.textDim
                label: root.row.encrypted ? qsTr("Encrypted share") : qsTr("Plain share")
            }
            Fact {
                visible: value.length > 0
                label: qsTr("Size")
                value: root.sheet.sizeText(root.row)
            }
            Fact {
                label: qsTr("Leechers")
                value: root.row.leecherCount
                rateIcon: "up"
                rateColor: Theme.green
                rate: root.sheet.perSecond(root.row.uploadRate)
            }
            Repeater {
                model: root.topPeers(root.row.leechers)
                delegate: PeerRow { }
            }
            Fact {
                label: qsTr("Seeders")
                value: root.row.seeders
                rateIcon: "down"
                rateColor: Theme.accent
                rate: root.sheet.perSecond(root.row.downloadRate)
            }
            Repeater {
                model: root.topPeers(root.row.seederPeers)
                delegate: PeerRow { }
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
                value: new Date(root.row.addedAt).toLocaleString(Qt.locale(Tr.language), root.dateFormat)
            }
            Fact {
                visible: root.row.chat.length > 0
                label: qsTr("Chat")
                value: root.row.chat
                link: true
                onValueClicked: {
                    root.sheet.session.openConversation(root.row.peer)
                    root.sheet.close()
                }
            }
            LongFact {
                visible: !root.row.stored && root.row.path.length > 0
                label: qsTr("Location")
                value: root.row.path
            }
            LongFact {
                visible: root.row.infoHash.length > 0
                label: qsTr("Info hash")
                value: root.row.infoHash
            }
            RowLayout {
                visible: root.row.magnet.length > 0
                Layout.fillWidth: true
                spacing: 8
                MenuButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    iconName: "link"
                    text: qsTr("Copy magnet")
                    onClicked: {
                        App.copyText(root.row.magnet)
                        window.showToast(qsTr("Copied to clipboard"))
                    }
                }
                MenuButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    iconName: "save"
                    enabled: root.row.phase !== "info"
                    text: qsTr("Save .torrent")
                    onClicked: root.sheet.saveTorrent(root.row)
                }
            }
            Label {
                visible: root.row.verifiable || root.checking
                text: root.checking ? qsTr("Checking integrity") : qsTr("Check integrity")
                color: root.checking ? Theme.textFaint : Theme.green
                font.underline: !root.checking && verifyHover.hovered
                HoverHandler {
                    id: verifyHover
                    enabled: !root.checking
                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    enabled: !root.checking
                    onTapped: root.sheet.session.verifyDownload(root.row.id)
                }
            }
            Label {
                visible: root.row.matchedAt > 0 && root.row.lost.length === 0
                Layout.fillWidth: true
                text: qsTr("Intact, checked %1").arg(new Date(root.row.matchedAt).toLocaleString(Qt.locale(Tr.language), "hh:mm"))
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Hairline { }
            Fact {
                Layout.margins: Theme.contentInset
                label: qsTr("Files")
                value: root.files === null ? "" : root.files.length
            }
            BusyIndicator {
                visible: root.files === null
                running: visible
                Layout.alignment: Qt.AlignHCenter
                Layout.bottomMargin: Theme.contentInset
            }
        }
    }

    delegate: RowLayout {
        required property var modelData
        width: root.width
        spacing: 8
        Icon {
            Layout.alignment: Qt.AlignTop
            Layout.leftMargin: Theme.contentInset
            Layout.bottomMargin: 8
            name: "file"
            color: Theme.textDim
            size: Theme.iconInline
        }
        Label {
            Layout.fillWidth: true
            Layout.bottomMargin: 8
            text: modelData.path
            color: Theme.text
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        }
        Label {
            Layout.alignment: Qt.AlignTop
            Layout.rightMargin: Theme.contentInset
            Layout.bottomMargin: 8
            text: App.humanBytes(modelData.size)
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
    }
}
