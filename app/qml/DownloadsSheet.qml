// Bazarish project (c) 2026
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property var session: null
    // Taken by the folder dialog once the source is chosen.
    property string pendingSource: ""
    property string relocating: ""
    property bool showEncrypted: true
    property bool showPlain: true
    readonly property int kDirectionBadge: 36
    readonly property int kDirectionIcon: 20
    readonly property var listed: root.session ? root.session.downloads : []
    readonly property var rows: root.listed.filter(row =>
            (row.encrypted ? root.showEncrypted : root.showPlain)
            && row.name.toLowerCase().indexOf(search.displayText.trim().toLowerCase()) >= 0)
        .sort((a, b) => b.addedAt - a.addedAt)

    height: parent ? root.room - Theme.windowTopRoom : implicitHeight

    onOpened: if (root.session) { root.session.watchDownloads(true) }
    onClosed: {
        magnetRow.visible = false
        if (root.session) {
            root.session.watchDownloads(false)
        }
    }

    function phaseText(row) {
        switch (row.phase) {
        case "preparing": return qsTr("Preparing")
        case "info": return qsTr("Getting the details")
        case "checking": return qsTr("Checking")
        case "downloading": return qsTr("Downloading")
        case "seeding": return qsTr("Seeding")
        case "stopped": return qsTr("Stopped")
        }
        return qsTr("Failed")
    }

    function detailText(row) {
        let parts = [row.lost === "missing" ? qsTr("File moved or deleted")
            : row.lost === "changed" ? qsTr("File changed or damaged")
            : root.phaseText(row)]
        if (row.size > 0) {
            parts.push(row.phase === "downloading" || row.phase === "checking"
                ? App.humanBytes(Math.round(row.size * row.progress)) + " / " + App.humanBytes(row.size)
                : App.humanBytes(row.size))
        }
        if (row.downloadRate > 0) {
            parts.push("↓ " + qsTr("%1/s").arg(App.humanBytes(row.downloadRate)))
        }
        if (row.uploadRate > 0) {
            parts.push("↑ " + qsTr("%1/s").arg(App.humanBytes(row.uploadRate)))
        }
        if (row.own) {
            parts.push(qsTr("Leechers: %1").arg(row.connections))
        } else if (row.connections > 0) {
            parts.push(qsTr("Peers: %1").arg(row.connections))
        }
        if (row.seedUntil > 0 && row.phase === "seeding") {
            parts.push(qsTr("until %1").arg(Qt.formatDateTime(new Date(row.seedUntil), "d MMM hh:mm")))
        }
        return parts.join("  ·  ")
    }

    function askFolder(source) {
        root.pendingSource = source
        folderDialog.open()
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Downloads")
            onCloseClicked: root.close()
            IconButton {
                iconName: "plus"
                Accessible.name: qsTr("Add")
                onClicked: addMenu.open()
                ContextMenu {
                    id: addMenu
                    y: parent.height
                    ContextMenuItem {
                        text: qsTr("Magnet link...")
                        onTriggered: { magnetRow.visible = true; magnetField.forceActiveFocus() }
                    }
                    ContextMenuItem { text: qsTr("Torrent file..."); onTriggered: torrentDialog.open() }
                    ContextMenuItem { text: qsTr("Seed a file..."); onTriggered: seedDialog.open() }
                    ContextMenuItem { text: qsTr("Seed a folder..."); onTriggered: seedFolderDialog.open() }
                }
            }
        }

        RowLayout {
            id: magnetRow
            visible: false
            Layout.fillWidth: true
            Layout.margins: Theme.contentInset
            spacing: 8
            FormField {
                id: magnetField
                Layout.fillWidth: true
                placeholder: qsTr("Magnet link")
            }
            MenuButton {
                id: addMagnet
                text: qsTr("Add")
                enabled: magnetField.text.trim().startsWith("magnet:")
                onClicked: {
                    const magnet = magnetField.text.trim()
                    magnetField.text = ""
                    magnetRow.visible = false
                    root.askFolder(magnet)
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            Layout.topMargin: Theme.contentInset
            spacing: 4
            TextField {
                id: search
                Layout.fillWidth: true
                placeholderText: qsTr("Search downloads")
            }
            Repeater {
                model: [
                    { icon: "lock", name: qsTr("Encrypted"), encrypted: true },
                    { icon: "file", name: qsTr("Plain"), encrypted: false }
                ]
                delegate: IconButton {
                    id: kind
                    required property var modelData
                    readonly property bool shown: kind.modelData.encrypted ? root.showEncrypted : root.showPlain
                    iconName: kind.modelData.icon
                    tint: kind.shown ? Theme.selectedInk : Theme.textFaint
                    Accessible.name: kind.modelData.name
                    background: Rectangle {
                        radius: 8
                        color: kind.shown ? Theme.selected : (kind.hovered ? Theme.surfaceAlt : "transparent")
                    }
                    onClicked: {
                        if (kind.modelData.encrypted) {
                            root.showEncrypted = !root.showEncrypted
                        } else {
                            root.showPlain = !root.showPlain
                        }
                    }
                }
            }
        }

        Label {
            visible: root.rows.length === 0
            Layout.fillWidth: true
            Layout.margins: Theme.contentInset
            text: root.listed.length === 0 ? qsTr("No downloads") : qsTr("Nothing found")
            color: Theme.textDim
            wrapMode: Text.Wrap
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.rows
            ScrollBar.vertical: ScrollBar {}
            delegate: ColumnLayout {
                id: row
                required property var modelData
                width: list.width
                spacing: 4

                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.contentInset
                    spacing: 10
                    Rectangle {
                        Layout.alignment: Qt.AlignVCenter
                        Layout.topMargin: 8
                        width: root.kDirectionBadge
                        height: width
                        radius: width / 2
                        color: Theme.surfaceAlt
                        Icon {
                            anchors.centerIn: parent
                            name: row.modelData.own ? "up" : "down"
                            color: row.modelData.own ? Theme.green : Theme.accent
                            size: root.kDirectionIcon
                            weight: 2.5
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.rightMargin: Theme.contentInset
                            Layout.topMargin: 8
                            spacing: 8
                            Icon {
                                visible: row.modelData.encrypted
                                name: "lock"
                                color: Theme.green
                                size: Theme.iconInline
                            }
                            Icon {
                                visible: row.modelData.folder || !row.modelData.encrypted
                                name: row.modelData.folder ? "folder" : "file"
                                color: Theme.textDim
                                size: Theme.iconInline
                            }
                            Label {
                                Layout.fillWidth: true
                                text: row.modelData.name
                                color: Theme.text
                                elide: Text.ElideMiddle
                                TapHandler {
                                    enabled: row.modelData.path.length > 0
                                    onTapped: root.session.showInFolder(row.modelData.path)
                                }
                                HoverHandler {
                                    enabled: row.modelData.path.length > 0
                                    cursorShape: Qt.PointingHandCursor
                                }
                            }
                            MenuButton {
                                visible: row.modelData.lost.length > 0
                                text: qsTr("Specify new location")
                                onClicked: {
                                    root.relocating = row.modelData.id
                                    if (row.modelData.folder) {
                                        relocateFolderDialog.open()
                                    } else {
                                        relocateFileDialog.open()
                                    }
                                }
                            }
                            IconButton {
                                visible: row.modelData.phase === "seeding" && row.modelData.peer.length > 0
                                iconName: "stop"
                                Accessible.name: qsTr("Stop seeding")
                                onClicked: root.session.stopSharing(row.modelData.id)
                            }
                            MenuButton {
                                text: qsTr("Share")
                                enabled: row.modelData.phase !== "failed" && row.modelData.phase !== "preparing"
                                    && row.modelData.size > 0
                                onClicked: shareSheet.openForDownload(row.modelData.id)
                            }
                            IconButton {
                                iconName: "trash"
                                Accessible.name: qsTr("Remove")
                                onClicked: root.session.cancelTransfer(row.modelData.id)
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            Layout.rightMargin: Theme.contentInset
                            text: root.detailText(row.modelData)
                            color: row.modelData.phase === "failed" ? Theme.danger : Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            elide: Text.ElideRight
                        }
                        Rectangle {
                            visible: row.modelData.progress < 1 && row.modelData.phase !== "seeding"
                                && row.modelData.phase !== "failed" && row.modelData.phase !== "stopped"
                            Layout.fillWidth: true
                            Layout.rightMargin: Theme.contentInset
                            height: 4
                            radius: 2
                            color: Theme.deep
                            Rectangle {
                                width: parent.width * Math.max(0, Math.min(1, row.modelData.progress))
                                height: parent.height
                                radius: 2
                                color: Theme.greenFill
                            }
                        }
                    }
                }
                Hairline { Layout.topMargin: 4 }
            }
        }
    }

    ForwardSheet { id: shareSheet; session: root.session }

    FileDialog {
        id: torrentDialog
        title: qsTr("Torrent file")
        nameFilters: [qsTr("Torrent files") + " (*.torrent)"]
        onAccepted: root.askFolder(String(selectedFile))
    }

    FileDialog {
        id: seedDialog
        title: qsTr("Seed a file")
        onAccepted: root.session.seedFile(String(selectedFile))
    }

    FolderDialog {
        id: seedFolderDialog
        title: qsTr("Seed a folder")
        currentFolder: StandardPaths.writableLocation(StandardPaths.HomeLocation)
        onAccepted: root.session.seedFile(String(selectedFolder))
    }

    FileDialog {
        id: relocateFileDialog
        title: qsTr("Specify new location")
        onAccepted: root.session.relocateDownload(root.relocating, String(selectedFile))
    }

    FolderDialog {
        id: relocateFolderDialog
        title: qsTr("Specify new location")
        currentFolder: StandardPaths.writableLocation(StandardPaths.HomeLocation)
        onAccepted: root.session.relocateDownload(root.relocating, String(selectedFolder))
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Save into")
        currentFolder: root.session ? root.session.downloadFolder : ""
        onAccepted: root.session.addDownload(root.pendingSource, String(selectedFolder))
    }
}
