// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var entry: ({})
    signal saveRequested()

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
        Label { text: "" + root.entry.attName; color: Theme.text; font.weight: Font.Medium; elide: Text.ElideRight; Layout.fillWidth: true }
    }
    Label { visible: root.entry.attSize > 0; text: App.humanBytes(root.entry.attSize); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    TextMetrics {
        id: stageMetrics
        font.pixelSize: Theme.fontSmall
        text: qsTr("Publishing the address")
    }

    ColumnLayout {
        visible: root.entry.outgoing && root.entry.transferStage.length > 0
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
        visible: !root.entry.outgoing
            && (root.entry.downloading || root.entry.transferStage.length > 0)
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
    Label {
        visible: root.entry.outgoing && root.entry.transferStage.length === 0
            && (root.entry.seedState === "seeding" || root.entry.seedState === "missing")
        Layout.fillWidth: true
        text: root.entry.seedState === "seeding" ? qsTr("Seeding") : qsTr("File not found")
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        elide: Text.ElideRight
    }
    Button {
        id: seedButton
        focusPolicy: Theme.pressFocus
        visible: root.entry.outgoing && root.entry.transferStage.length === 0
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
        visible: !root.entry.outgoing && !root.entry.downloading
        readonly property bool savedExists: root.entry.savedPath.length > 0
            && root.session && root.session.fileExists(root.entry.savedPath)
        text: savedExists ? qsTr("Open") : qsTr("Save")
        onClicked: {
            if (saveButton.savedExists) {
                root.session.showInFolder(root.entry.savedPath)
                return
            }
            root.saveRequested()
        }
        background: Rectangle { radius: 8; color: Theme.surface; border.color: Theme.border }
        contentItem: IconLabel {
            name: saveButton.savedExists ? "folder" : "save"
            color: Theme.accent
        }
    }
}
