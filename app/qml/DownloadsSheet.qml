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
    property string pendingSource: ""
    property string relocating: ""
    property bool showEncrypted: true
    property bool showPlain: true
    readonly property int kDirectionGap: 10
    readonly property int kArrowGap: 2
    readonly property int kFilterIcon: 12
    readonly property int kKindIcon: 16
    property bool showOwn: true
    property bool showFetched: true
    readonly property int kDirectionIcon: 20
    readonly property int kTermButton: 24
    readonly property int kBeam: 3
    readonly property real kIdleOpacity: 0.4
    readonly property var listed: root.session ? root.session.downloads : []
    property string detailId: ""
    readonly property var detail: root.listed.find(row => row.id === root.detailId) || null
    property var detailFiles: null
    readonly property var update: App.updateDownload.id !== undefined ? [App.updateDownload] : []
    readonly property var rows: root.update.concat(root.listed.filter(row =>
            (row.encrypted ? root.showEncrypted : root.showPlain) && (row.own ? root.showOwn : root.showFetched)
            && row.name.toLowerCase().indexOf(search.displayText.trim().toLowerCase()) >= 0)
        .sort((a, b) => b.addedAt - a.addedAt))


    onOpened: if (root.session) { root.session.watchDownloads(true) }
    onDetailChanged: if (root.detail === null) { root.detailId = "" }
    onDetailIdChanged: {
        root.detailFiles = null
        if (root.detailId.length > 0) {
            root.session.listDownloadFiles(root.detailId)
        }
    }
    closePolicy: root.detail !== null ? Popup.CloseOnPressOutside : Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onClosed: {
        root.detailId = ""
        magnetRow.visible = false
        if (root.session) {
            root.session.watchDownloads(false)
        }
    }

    function isUpdate(row) {
        return root.update.length > 0 && row.id === root.update[0].id
    }

    function phaseText(row) {
        switch (row.phase) {
        case "preparing": return qsTr("Preparing")
        case "info": return qsTr("Getting the details")
        case "checking": return qsTr("Checking integrity")
        case "downloading": return qsTr("Downloading")
        case "seeding": return qsTr("Seeding")
        case "stopped": return qsTr("Stopped")
        }
        return qsTr("Failed")
    }

    readonly property var swarmPhases: ["info", "checking", "downloading", "seeding"]
    readonly property var fetchPhases: ["info", "downloading"]
    readonly property var pausePhases: ["info", "downloading", "seeding"]
    readonly property int seedingCount: root.listed.filter(row => row.phase === "seeding").length
    readonly property int fetchingCount: root.listed.filter(row => root.fetchPhases.indexOf(row.phase) >= 0).length
    readonly property real uploadRate: root.listed.reduce((sum, row) => sum + row.uploadRate, 0)
    readonly property real downloadRate: root.listed.reduce((sum, row) => sum + row.downloadRate, 0)

    function perSecond(bytes) {
        return qsTr("%1/s").arg(App.humanBytes(bytes))
    }

    function stateText(row) {
        if (row.lost.length > 0) {
            return row.lost === "missing" ? qsTr("File moved or deleted") : qsTr("File changed or damaged")
        }
        return root.phaseText(row)
    }

    function statusText(row) {
        if (!root.hasTerm(row)) {
            return root.stateText(row)
        }
        return root.stateText(row) + " " + (row.forever ? qsTr("indefinitely")
            : qsTr("until %1").arg(new Date(row.seedUntil).toLocaleString(Qt.locale(Tr.language), "d MMM hh:mm")))
    }

    function hasTerm(row) {
        return row.lost.length === 0 && row.phase === "seeding" && (row.seedUntil > 0 || row.forever)
    }

    function sizeText(row) {
        if (row.size <= 0) {
            return ""
        }
        return row.phase === "downloading"
            ? App.humanBytes(Math.round(row.size * row.progress)) + " / " + App.humanBytes(row.size)
            : App.humanBytes(row.size)
    }

    function rateOfFiles(bytes, count) {
        return qsTr("%1, files: %2").arg(root.perSecond(bytes)).arg(count)
    }

    function showsProgress(row) {
        return row.progress < 1 && row.phase !== "seeding" && row.phase !== "failed" && row.phase !== "stopped"
    }

    function canPause(row) {
        return root.pausePhases.indexOf(row.phase) >= 0
    }

    function canResume(row) {
        return row.phase === "stopped" && row.lost.length === 0
    }

    function settling(row) {
        return !root.canPause(row) && !root.canResume(row) && row.phase !== "failed" && row.lost.length === 0
    }

    function toggle(row) {
        if (root.canPause(row)) {
            root.session.pauseDownload(row.id)
        } else {
            root.session.resumeDownload(row.id)
        }
    }

    function remove(row) {
        if (!row.own && row.onDisk) {
            removeDialog.row = row
            removeDialog.open()
        } else {
            root.session.removeDownload(row.id, false)
        }
    }

    function openDetail(id) {
        root.open()
        root.detailId = id
    }

    function canShare(row) {
        return row.phase !== "failed" && row.phase !== "preparing" && row.size > 0
    }

    function share(row) {
        shareSheet.openForDownload(row.id)
    }

    function relocate(row) {
        root.relocating = row.id
        if (row.folder) {
            relocateFolderDialog.open()
        } else {
            relocateFileDialog.open()
        }
    }

    function askFolder(source) {
        if (Qt.platform.os === "android") {
            root.session.addDownload(source, String(root.session.downloadFolder))
            return
        }
        root.pendingSource = source
        folderDialog.open()
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.detail === null ? qsTr("Downloads") : root.detail.folder ? qsTr("Folder") : qsTr("File")
            showBack: root.detail !== null
            onBackClicked: root.detailId = ""
            onCloseClicked: root.close()
            IconButton {
                visible: root.detail === null
                iconName: "plus"
                Accessible.name: qsTr("Add")
                onClicked: addMenu.open()
                ContextMenu {
                    id: addMenu
                    y: parent.height
                    ContextMenuItem {
                        text: qsTr("Magnet link...")
                        onTriggered: { magnetRow.visible = true; magnetField.inputField.forceActiveFocus() }
                    }
                    ContextMenuItem { text: qsTr("Torrent file..."); onTriggered: torrentDialog.open() }
                    ContextMenuItem { text: qsTr("Seed a file..."); onTriggered: seedKind.ask(false) }
                    ContextMenuItem { text: qsTr("Seed a folder..."); onTriggered: seedKind.ask(true) }
                }
            }
        }

        ColumnLayout {
            visible: root.detail === null
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            RowLayout {
                visible: root.listed.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: Theme.contentInset
                Layout.rightMargin: Theme.contentInset
                Layout.topMargin: Theme.contentInset
                spacing: 6
                Icon {
                    name: "down"
                    color: Theme.accent
                    size: Theme.iconInline
                    weight: 2.5
                }
                Label {
                    text: root.rateOfFiles(root.downloadRate, root.fetchingCount)
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                Icon {
                    Layout.leftMargin: 18
                    name: "up"
                    color: Theme.green
                    size: Theme.iconInline
                    weight: 2.5
                }
                Label {
                    Layout.fillWidth: true
                    text: root.rateOfFiles(root.uploadRate, root.seedingCount)
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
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
                    Layout.alignment: Qt.AlignBottom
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
                ColumnLayout {
                    Layout.preferredWidth: root.kDirectionIcon
                    Layout.rightMargin: root.kDirectionGap - parent.spacing
                    spacing: 2
                    Repeater {
                        model: [
                            { icon: "up", name: qsTr("Shared"), own: true },
                            { icon: "down", name: qsTr("Downloaded"), own: false }
                        ]
                        delegate: IconButton {
                            id: side
                            required property var modelData
                            readonly property bool shown: side.modelData.own ? root.showOwn : root.showFetched
                            Layout.alignment: Qt.AlignHCenter
                            implicitWidth: root.kDirectionIcon
                            implicitHeight: Math.floor((search.implicitHeight - parent.spacing) / 2)
                            iconName: side.modelData.icon
                            iconSize: root.kFilterIcon
                            iconWeight: 2.5
                            tint: side.shown ? Theme.selectedInk : Theme.textFaint
                            Accessible.name: side.modelData.name
                            background: Rectangle {
                                radius: Theme.radiusSmall
                                color: side.shown ? Theme.selected : (side.hovered ? Theme.surfaceAlt : "transparent")
                            }
                            onClicked: {
                                if (side.shown && root.showOwn !== root.showFetched) {
                                    return
                                }
                                if (side.modelData.own) {
                                    root.showOwn = !root.showOwn
                                } else {
                                    root.showFetched = !root.showFetched
                                }
                            }
                        }
                    }
                }
                TextField {
                    id: search
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search downloads")
                    color: Theme.text
                    placeholderTextColor: Theme.textDim
                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: Theme.control
                        border.color: search.activeFocus ? Theme.green : Theme.controlEdge
                    }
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
                        implicitWidth: search.implicitHeight
                        implicitHeight: search.implicitHeight
                        iconSize: root.kKindIcon
                        iconName: kind.modelData.icon
                        tint: kind.shown ? Theme.selectedInk : Theme.textFaint
                        Accessible.name: kind.modelData.name
                        background: Rectangle {
                            radius: 8
                            color: kind.shown ? Theme.selected : (kind.hovered ? Theme.surfaceAlt : "transparent")
                        }
                        onClicked: {
                            if (kind.shown && root.showEncrypted !== root.showPlain) {
                                return
                            }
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
                Layout.topMargin: root.update.length > 0 ? Theme.spacing : 0
                Layout.fillHeight: true
                clip: true
                model: root.rows
                ScrollBar.vertical: ScrollBar {}
                delegate: Item {
                    id: row
                    required property var modelData
                    width: list.width
                    height: rowBody.implicitHeight

                    Rectangle {
                        anchors.fill: parent
                        color: root.isUpdate(row.modelData) ? Theme.bubbleOut
                            : open.containsMouse ? Theme.surfaceAlt : "transparent"
                    }
                    MouseArea {
                        id: open
                        enabled: !root.isUpdate(row.modelData)
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.detailId = row.modelData.id
                    }
                    ColumnLayout {
                        id: rowBody
                        width: parent.width
                        spacing: 4

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: Theme.contentInset
                            spacing: root.kDirectionGap
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.rightMargin: Theme.contentInset
                                    Layout.topMargin: 8
                                    spacing: 8
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: 0
                                        Layout.maximumWidth: Number.POSITIVE_INFINITY
                                        spacing: 0
                                        Label {
                                            visible: root.isUpdate(row.modelData)
                                            text: qsTr("Update", "a new version of the application")
                                            color: Theme.green
                                            font.pixelSize: Theme.fontSmall
                                            font.weight: Font.DemiBold
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: root.kArrowGap
                                            Icon {
                                                name: row.modelData.own ? "up" : "down"
                                                color: row.modelData.own ? Theme.green : Theme.accent
                                                size: Theme.iconInline
                                                weight: 2.5
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                Layout.maximumWidth: Math.ceil(implicitWidth)
                                                text: row.modelData.name
                                                color: Theme.text
                                                elide: Text.ElideRight
                                            }
                                            Row {
                                                spacing: root.kArrowGap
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
                                            }
                                        }
                                        Label {
                                            visible: text.length > 0
                                            leftPadding: Theme.iconInline + root.kArrowGap
                                            text: root.sizeText(row.modelData)
                                            color: Theme.textFaint
                                            font.pixelSize: Theme.fontSmall
                                        }
                                    }
                                    Item {
                                        implicitWidth: rowToggle.implicitWidth
                                        implicitHeight: rowToggle.implicitHeight
                                        BeamSpinner {
                                            anchors.fill: parent
                                            visible: !root.isUpdate(row.modelData) && root.settling(row.modelData)
                                            beam: root.kBeam
                                        }
                                        IconButton {
                                            id: rowToggle
                                            readonly property bool running: root.isUpdate(row.modelData) || root.canPause(row.modelData)
                                            anchors.fill: parent
                                            enabled: rowToggle.running || root.canResume(row.modelData)
                                            opacity: rowToggle.enabled ? 1 : root.kIdleOpacity
                                            iconName: rowToggle.running ? "blocked" : "signal"
                                            Accessible.name: rowToggle.running ? qsTr("Stop") : qsTr("Resume")
                                            onClicked: root.isUpdate(row.modelData) ? App.stopUpdate() : root.toggle(row.modelData)
                                        }
                                    }
                                    IconButton {
                                        visible: !root.isUpdate(row.modelData)
                                        iconName: "trash"
                                        Accessible.name: qsTr("Remove")
                                        onClicked: root.remove(row.modelData)
                                    }
                                }
                                Label {
                                    id: statusLine
                                    Layout.fillWidth: true
                                    Layout.rightMargin: Theme.contentInset
                                    rightPadding: term.visible ? term.width : 0
                                    text: root.statusText(row.modelData)
                                    color: row.modelData.phase === "failed" ? Theme.danger : Theme.textDim
                                    font.pixelSize: Theme.fontSmall
                                    wrapMode: Text.Wrap
                                    SeedTermButton {
                                        id: term
                                        visible: !root.isUpdate(row.modelData) && root.hasTerm(row.modelData)
                                        x: Math.min(statusLine.contentWidth, statusLine.width - width)
                                        anchors.bottom: parent.bottom
                                        anchors.bottomMargin: (Theme.fontSmall - height) / 2
                                        sheet: root
                                        row: row.modelData
                                    }
                                }
                                RowLayout {
                                    visible: root.swarmPhases.indexOf(row.modelData.phase) >= 0
                                    Layout.fillWidth: true
                                    Layout.rightMargin: Theme.contentInset
                                    spacing: 4
                                    Icon {
                                        name: "down"
                                        color: Theme.accent
                                        size: Theme.iconInline
                                        weight: 2.5
                                    }
                                    Label {
                                        text: root.perSecond(row.modelData.downloadRate)
                                        color: Theme.textDim
                                        font.pixelSize: Theme.fontSmall
                                    }
                                    Icon {
                                        Layout.leftMargin: 12
                                        name: "up"
                                        color: Theme.green
                                        size: Theme.iconInline
                                        weight: 2.5
                                    }
                                    Label {
                                        text: root.perSecond(row.modelData.uploadRate)
                                        color: Theme.textDim
                                        font.pixelSize: Theme.fontSmall
                                    }
                                    Icon {
                                        Layout.leftMargin: 12
                                        name: "people"
                                        color: Theme.textDim
                                        size: Theme.iconInline
                                        weight: 2.5
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        text: row.modelData.seeders + row.modelData.leecherCount
                                        color: Theme.textDim
                                        font.pixelSize: Theme.fontSmall
                                        elide: Text.ElideRight
                                    }
                                }
                                MenuButton {
                                    visible: row.modelData.ready === true && !(App.mobile && row.modelData.installed)
                                    text: App.mobile ? qsTr("Install") : qsTr("Show on disk")
                                    onClicked: App.useUpdate()
                                }
                                MenuButton {
                                    visible: !root.isUpdate(row.modelData) && row.modelData.lost.length > 0 && Qt.platform.os !== "android"
                                    text: qsTr("Specify new location")
                                    onClicked: root.relocate(row.modelData)
                                }
                                FillBar {
                                    visible: root.showsProgress(row.modelData)
                                    Layout.fillWidth: true
                                    Layout.rightMargin: Theme.contentInset
                                    share: row.modelData.progress
                                }
                            }
                        }
                        Hairline { Layout.topMargin: 4 }
                    }
                }
            }
        }

        Loader {
            active: root.detail !== null
            visible: active
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: DownloadDetails {
                sheet: root
                row: root.detail
                files: root.detailFiles
            }
        }
    }

    Shortcut {
        sequences: [StandardKey.Cancel, "Back"]
        enabled: root.opened && root.detail !== null && !shareSheet.opened && !removeDialog.opened
        onActivated: root.detailId = ""
    }

    Connections {
        target: root.session
        function onDownloadFilesListed(id, files) {
            if (id === root.detailId) {
                root.detailFiles = files
            }
        }
    }

    Dialog {
        id: removeDialog
        property var row: null
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        focus: true
        width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
        function removeWith(withData) {
            root.session.removeDownload(removeDialog.row.id, withData)
            removeDialog.close()
        }
        footer: DialogButtons {
            acceptText: qsTr("With the files")
            danger: true
            rejectText: qsTr("In the app only")
            showCancel: true
            cancelOnOwnLine: true
            onAccepted: removeDialog.removeWith(true)
            onRejected: removeDialog.removeWith(false)
            onCancelled: removeDialog.close()
        }
        background: DialogFrame { destructive: true }
        header: WindowHeader {
            title: qsTr("Delete download")
            showClose: false
        }
        contentItem: Label {
            text: qsTr("Delete it only in the app, or its files on the disk too?")
            color: Theme.text
            wrapMode: Text.Wrap
        }
    }

    Dialog {
        id: seedKind
        property bool folder: false
        property bool encrypted: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        focus: true
        width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
        function ask(folder) {
            seedKind.folder = folder
            seedKind.open()
        }
        function choose(encrypted) {
            seedKind.encrypted = encrypted
            seedKind.close()
            if (seedKind.folder) {
                seedFolderDialog.open()
            } else {
                seedDialog.open()
            }
        }
        footer: DialogButtons {
            acceptText: qsTr("Encrypted torrent")
            rejectText: qsTr("Plain torrent")
            positive: true
            onAccepted: seedKind.choose(true)
            onRejected: seedKind.choose(false)
        }
        background: DialogFrame { }
        header: WindowHeader {
            title: qsTr("New share")
            onCloseClicked: seedKind.close()
        }
        contentItem: Label {
            text: qsTr("An encrypted share suits exchange inside the messenger, its content is unavailable to outside observers. A plain share suits public files, such files can be fetched with third-party torrent clients that support I2P.")
            color: Theme.text
            wrapMode: Text.Wrap
        }
    }

    FileDialog {
        id: torrentSaveDialog
        property string id: ""
        title: qsTr("Save .torrent")
        fileMode: FileDialog.SaveFile
        onAccepted: root.session.saveTorrentFile(torrentSaveDialog.id, String(selectedFile))
    }

    FileDialog {
        id: storedSaveDialog
        property var row: ({})
        title: qsTr("Save as")
        fileMode: FileDialog.SaveFile
        onAccepted: root.session.saveMediaAs(storedSaveDialog.row.id, storedSaveDialog.row.size, String(selectedFile))
    }

    function saveStored(row) {
        storedSaveDialog.row = row
        storedSaveDialog.currentFile = root.session.defaultSaveUrl(row.name)
        storedSaveDialog.open()
    }

    function saveTorrent(row) {
        torrentSaveDialog.id = row.id
        torrentSaveDialog.currentFile = root.session.defaultSaveUrl(row.name + ".torrent")
        torrentSaveDialog.open()
    }

    ForwardSheet { id: shareSheet; session: root.session; onClosedAll: root.close() }

    FileDialog {
        id: torrentDialog
        title: qsTr("Torrent file")
        nameFilters: [qsTr("Torrent files") + " (*.torrent)"]
        onAccepted: root.askFolder(String(selectedFile))
    }

    FileDialog {
        id: seedDialog
        title: qsTr("Seed a file")
        onAccepted: root.session.seedFile(String(selectedFile), seedKind.encrypted)
    }

    FolderDialog {
        id: seedFolderDialog
        title: qsTr("Seed a folder")
        currentFolder: StandardPaths.writableLocation(StandardPaths.HomeLocation)
        onAccepted: root.session.seedFile(String(selectedFolder), seedKind.encrypted)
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
