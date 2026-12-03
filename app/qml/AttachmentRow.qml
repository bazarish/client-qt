// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var entry: ({})
    // A player above this row takes play, progress and opening.
    property bool played: false
    signal saveRequested()
    signal saveAsRequested()

    // The account's own file, sent from another of its devices: fetched here as an incoming one is.
    readonly property bool elsewhere: root.entry.outgoing && root.session !== null
        && root.session.deviceId.length > 0 && root.entry.device !== root.session.deviceId
    readonly property bool fetchable: !root.entry.outgoing || root.elsewhere
    readonly property bool keyed: root.session !== null && root.session.fileKeyed(root.entry.e2eId)
    readonly property bool folder: root.entry.attMime === "inode/directory"
    // An encrypted file fetched here stays in the account's store; it leaves only by Save as.
    readonly property bool stored: root.keyed && !root.folder && root.fetchable
    readonly property bool storedWhole: root.stored
        && root.session.mediaState(root.entry.e2eId, root.entry.attSize).whole === true

    spacing: 2
    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        Icon {
            visible: root.entry.attMime === "inode/directory"
            name: "folder"
            color: Theme.textDim
            size: Theme.iconInline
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
    RowLayout {
        visible: !root.seed && !root.entry.carried && (root.keyed || root.entry.transferStage.length === 0)
        spacing: 4
        Icon {
            name: root.keyed ? "lock" : "unlock"
            color: root.keyed ? Theme.green : Theme.textDim
            size: Theme.iconInline
        }
        Label {
            text: root.keyed ? qsTr("Encrypted share") : qsTr("Plain share")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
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
                Layout.fillWidth: true
                Layout.preferredHeight: 4
                from: 0
                to: 1
                indeterminate: root.entry.uploadProgress < 0
                value: root.entry.uploadProgress >= 0 ? root.entry.uploadProgress : 0
            }
            Label {
                text: root.entry.uploadProgress >= 0
                    ? Math.round(root.entry.uploadProgress * 100) + "%"
                    : ""
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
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
    readonly property bool seeding: root.entry.seedState !== undefined && root.entry.seedState.startsWith("seeding:")
    Label {
        visible: root.seed && root.seeder.encrypted === true
        Layout.fillWidth: true
        text: qsTr("The content is encrypted, the seeder cannot read it")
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
            }
            return ""
        }
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        elide: Text.ElideRight
    }
    RowLayout {
        readonly property var told: root.seeding ? root.entry.seedState.split(":") : []
        visible: !root.seed && root.entry.outgoing && root.entry.transferStage.length === 0 && root.seeding
        Layout.fillWidth: true
        spacing: 4
        Icon {
            name: "up"
            color: Theme.green
            size: Theme.iconInline
            weight: 2.5
        }
        Label {
            Layout.fillWidth: true
            text: parent.told.length > 2
                ? parent.told[1] + " (" + qsTr("%1/s").arg(App.humanBytes(Number(parent.told[2]))) + ")" : ""
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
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
    Button {
        id: seedButton
        focusPolicy: Theme.pressFocus
        visible: !root.seed && root.entry.outgoing && root.entry.transferStage.length === 0
            && root.entry.seedState === "stopped"
        text: qsTr("Seed")
        onClicked: if (root.session) {
            root.session.seedAgain(root.entry.e2eId)
        }
        background: Rectangle { radius: 8; color: Theme.surface; border.color: Theme.border }
        contentItem: IconLabel { name: "cloud"; color: Theme.accent }
    }
    CopyableError {
        visible: root.entry.downloadError.length > 0
        Layout.fillWidth: true
        reason: qsTr("Save failed: %1").arg(root.entry.downloadError)
        session: root.session
    }
    Button {
        id: saveButton
        focusPolicy: Theme.pressFocus
        visible: root.fetchable && !root.entry.downloading && !root.played
        readonly property bool savedExists: !root.stored && root.entry.savedPath.length > 0
            && root.session && root.session.fileExists(root.entry.savedPath)
        text: root.storedWhole ? qsTr("Save as") : root.stored ? qsTr("Download")
            : savedExists ? qsTr("Open") : qsTr("Save")
        onClicked: {
            if (root.storedWhole) {
                root.saveAsRequested()
            } else if (root.stored) {
                root.session.fetchMedia(root.entry.e2eId)
            } else if (saveButton.savedExists) {
                root.session.showInFolder(root.entry.savedPath)
            } else {
                root.saveRequested()
            }
        }
        background: Rectangle { radius: 8; color: Theme.surface; border.color: Theme.border }
        contentItem: IconLabel {
            name: saveButton.savedExists ? "folder" : "save"
            color: Theme.accent
        }
    }
}
