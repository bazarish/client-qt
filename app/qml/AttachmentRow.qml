// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var entry: ({})
    property bool played: false
    property bool headed: false
    signal saveRequested()
    signal saveAsRequested()

    readonly property bool elsewhere: root.entry.outgoing && root.session !== null
        && root.session.deviceId.length > 0 && root.entry.device !== root.session.deviceId
    readonly property bool fetchable: !root.seed && (!root.entry.outgoing || root.elsewhere)
    readonly property bool keyed: root.session !== null && root.session.fileKeyed(root.entry.e2eId)
    readonly property bool folder: root.entry.attMime === "inode/directory"
    readonly property bool stored: root.keyed && !root.folder && root.fetchable
    readonly property bool storedWhole: root.stored
        && root.session.mediaState(root.entry.e2eId, root.entry.attSize).whole === true
    readonly property bool savedExists: !root.stored && (root.entry.savedPath || "").length > 0
        && root.session !== null && root.session.fileExists(root.entry.savedPath)
    readonly property bool preparing: !root.seed && root.entry.outgoing && !root.entry.downloading
        && root.entry.transferStage.length > 0 && !(root.entry.uploadProgress >= 0)
    readonly property real kButtonShrink: 0.7
    readonly property int kRing: 26
    readonly property int kBeam: 2

    spacing: 2
    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        IconButton {
            visible: !root.seed && root.entry.outgoing && root.entry.transferStage.length === 0
                && root.entry.seedState === "stopped"
            shrink: root.kButtonShrink
            iconName: "up"
            tint: Theme.accent
            Accessible.name: qsTr("Seed")
            onClicked: root.session.seedAgain(root.entry.e2eId)
        }
        IconButton {
            visible: root.fetchable && !root.entry.downloading && !root.played && !root.savedExists
            shrink: root.kButtonShrink
            iconName: "save"
            tint: Theme.accent
            Accessible.name: root.storedWhole ? qsTr("Save as") : root.stored ? qsTr("Download") : qsTr("Save")
            onClicked: {
                if (root.storedWhole) {
                    root.saveAsRequested()
                } else if (root.stored) {
                    root.session.fetchMedia(root.entry.e2eId)
                } else {
                    root.saveRequested()
                }
            }
        }
        IconButton {
            visible: root.fetchable && !root.entry.downloading && !root.played && root.savedExists
            shrink: root.kButtonShrink
            iconName: "folder-open"
            tint: Theme.accent
            Accessible.name: qsTr("Open")
            onClicked: root.session.showInFolder(root.entry.savedPath)
        }
        Item {
            visible: root.folder || (root.preparing && !root.played)
            implicitWidth: root.preparing ? root.kRing : Theme.iconInline
            implicitHeight: implicitWidth
            BeamSpinner {
                anchors.fill: parent
                visible: root.preparing
                beam: root.kBeam
            }
            Icon {
                anchors.centerIn: parent
                name: root.folder ? "folder" : "file"
                color: Theme.textDim
                size: Theme.iconInline
            }
        }
        Label {
            Layout.fillWidth: true
            text: "" + root.entry.attName
            color: Theme.text
            font.weight: Font.Medium
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        }
    }
    Label {
        visible: root.entry.attSize > 0
        text: root.played && root.entry.downloading && root.entry.downloadTotal > 0
            ? App.humanBytes(root.entry.downloadReceived) + " / " + App.humanBytes(root.entry.downloadTotal)
            : App.humanBytes(root.entry.attSize)
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }

    TextMetrics {
        id: stageMetrics
        font.pixelSize: Theme.fontSmall
        text: qsTr("Publishing the address")
    }

    ColumnLayout {
        visible: !root.seed && root.entry.outgoing && !root.entry.downloading
            && root.entry.transferStage.length > 0
        Layout.fillWidth: true
        Layout.minimumWidth: stageMetrics.width
        spacing: 2
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            ProgressBar {
                visible: !root.preparing
                Layout.fillWidth: true
                Layout.preferredHeight: 4
                from: 0
                to: 1
                value: root.entry.uploadProgress
            }
            Label {
                visible: !root.preparing
                text: Math.round(root.entry.uploadProgress * 100) + "%"
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }
            Item {
                visible: root.preparing
                Layout.fillWidth: true
            }
            Button {
                id: stopUpload
                focusPolicy: Theme.pressFocus
                implicitWidth: 18
                implicitHeight: 18
                padding: 0
                hoverEnabled: true
                Accessible.name: qsTr("Stop")
                onClicked: if (root.session) {
                    root.session.cancelTransfer(root.entry.e2eId)
                }
                background: Rectangle {
                    radius: 4
                    color: stopUpload.hovered ? Theme.surfaceAlt : "transparent"
                    border.color: Theme.border
                }
                contentItem: Icon { name: "close"; color: Theme.textDim; size: 10 }
            }
        }
        Label {
            Layout.fillWidth: true
            text: root.entry.transferStage.length > 0 ? root.entry.transferStage
                : qsTr("Sending...")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
    }
    ColumnLayout {
        visible: !root.played && (root.entry.downloading || (!root.entry.outgoing && root.entry.transferStage.length > 0))
        Layout.fillWidth: true
        Layout.minimumWidth: stageMetrics.width
        spacing: 2
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            ProgressBar {
                Layout.fillWidth: true
                Layout.preferredHeight: 4
                from: 0
                to: 1
                indeterminate: root.entry.downloadTotal <= 0
                value: root.entry.downloadTotal > 0
                    ? root.entry.downloadReceived / root.entry.downloadTotal : 0
            }
            Label {
                text: root.entry.downloadTotal > 0
                    ? Math.round(root.entry.downloadReceived / root.entry.downloadTotal * 100) + "%"
                    : ""
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }
            Button {
                id: stopDownload
                focusPolicy: Theme.pressFocus
                implicitWidth: 18
                implicitHeight: 18
                padding: 0
                hoverEnabled: true
                Accessible.name: qsTr("Stop")
                onClicked: if (root.session) {
                    root.session.cancelTransfer(root.entry.e2eId)
                }
                background: Rectangle {
                    radius: 4
                    color: stopDownload.hovered ? Theme.surfaceAlt : "transparent"
                    border.color: Theme.border
                }
                contentItem: Icon { name: "close"; color: Theme.textDim; size: 10 }
            }
        }
        Label {
            Layout.fillWidth: true
            text: root.entry.downloadTotal > 0
                ? (App.humanBytes(root.entry.downloadReceived) + " / "
                    + App.humanBytes(root.entry.downloadTotal))
                : (root.entry.transferStage.length > 0
                    ? root.entry.transferStage
                    : qsTr("Sending the request..."))
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
    }
    readonly property bool seed: root.entry.type === "seed"
    readonly property var seeder: root.seed && root.entry.seeder ? root.entry.seeder : ({})
    readonly property string seederPhase: root.seeder.state || ""
    Label {
        visible: root.seed && root.seeder.encrypted !== undefined
        Layout.fillWidth: true
        text: root.seeder.encrypted === true ? qsTr("The content is encrypted, the seeder cannot read it")
            : qsTr("The content is not encrypted, the seeder can read it")
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        font.italic: true
        wrapMode: Text.Wrap
    }
    RowLayout {
        visible: root.seederPhase === "fetching"
        Layout.fillWidth: true
        spacing: 6
        ProgressBar {
            Layout.fillWidth: true
            Layout.preferredHeight: 4
            from: 0
            to: 100
            value: root.seeder.percent || 0
        }
        Label {
            text: (root.seeder.percent || 0) + "%"
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
    }
    Label {
        visible: root.seederPhase.length > 0 && root.seederPhase !== "fetching"
        Layout.fillWidth: true
        text: {
            switch (root.seederPhase) {
            case "connecting": return qsTr("Connecting")
            case "seeding": return qsTr("Seeding (%1)").arg(root.seeder.peers || 0)
            case "paused": return qsTr("Paused")
            case "too-large": return qsTr("Larger than the quota")
            case "refused": return qsTr("Not accepted")
            case "evicted": return qsTr("Removed by quota")
            case "no-room": return qsTr("No room on the seeder")
            }
            return ""
        }
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        elide: Text.ElideRight
    }
    SeedRate {
        id: rate
        visible: !root.headed && !root.seed && root.entry.transferStage.length === 0 && rate.seeding
        Layout.fillWidth: true
        seedState: root.entry.seedState || ""
    }
    Label {
        visible: !root.seed && root.entry.outgoing && root.entry.transferStage.length === 0
            && (root.entry.seedState === "missing" || root.entry.seedState === "changed")
        Layout.fillWidth: true
        text: root.entry.seedState === "missing" ? qsTr("File moved or deleted") : qsTr("File changed or damaged")
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        elide: Text.ElideRight
    }
    CopyableError {
        visible: root.entry.downloadError.length > 0
        Layout.fillWidth: true
        reason: qsTr("Save failed: %1").arg(root.entry.downloadError)
        session: root.session
    }
}
