// Bazarish project (c) 2026
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property string version: ""
    property var changelog: ({})
    property var packages: []
    property var file: ({})
    readonly property bool offered: (root.file.name || "").length > 0
    readonly property var download: App.updateDownload.name === root.file.name ? App.updateDownload : ({})
    readonly property bool refused: root.download.phase === "refused"
    readonly property bool failed: root.refused || root.download.phase === "failed"
    readonly property bool fetching: root.offered && root.download.phase !== undefined && !root.failed
        && !root.download.ready
    readonly property int kPercent: 100
    property string failure: ""
    readonly property string kWebSite: "bazarish.org"
    readonly property string kI2pSite: "bazarish.i2p"
    readonly property int kHalfTurn: 180
    readonly property int kBlockPadding: 12
    readonly property string page: (Tr.language === "en" ? "" : Tr.language + "/") + "#download"

    // Kept by the window: dismissing the strip clears the application's own.
    onAboutToShow: {
        root.version = App.updateVersion
        root.changelog = App.updateChangelog
        root.packages = App.updatePackages
        root.file = App.updateFile
        root.failure = ""
    }
    function visit(site) {
        root.failure = Qt.openUrlExternally(site + root.page) ? ""
            : qsTr("Nothing on this system opened it. Copy the address instead.")
    }
    function fetch() {
        if (App.mobile) {
            App.fetchUpdate("")
            return
        }
        placeDialog.currentFolder = StandardPaths.writableLocation(StandardPaths.DownloadLocation)
        placeDialog.selectedFile = placeDialog.currentFolder + "/" + root.file.name
        placeDialog.open()
    }
    FileDialog {
        id: placeDialog
        fileMode: FileDialog.SaveFile
        onAccepted: App.fetchUpdate(String(selectedFile))
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Update available")
            onCloseClicked: root.close()
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.contentInset
            spacing: Theme.spacing
            MenuButton {
                visible: root.offered && !root.fetching
                Layout.fillWidth: true
                green: true
                iconName: root.download.ready ? (App.mobile ? "check" : "folder") : "save"
                text: !root.download.ready ? qsTr("Download, %1").arg(App.humanBytes(root.file.size || 0))
                    : App.mobile ? qsTr("Install") : qsTr("Show on disk")
                onClicked: root.download.ready ? App.useUpdate() : root.fetch()
            }
            RowLayout {
                visible: root.fetching
                Layout.fillWidth: true
                spacing: Theme.spacing
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacing
                        FillBar {
                            Layout.fillWidth: true
                            share: root.download.progress || 0
                        }
                        Label {
                            text: Math.floor((root.download.progress || 0) * root.kPercent) + "%"
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: root.download.phase === "checking" ? qsTr("Checking integrity")
                            : root.download.phase === "downloading"
                                ? qsTr("%1/s").arg(App.humanBytes(root.download.downloadRate))
                            : qsTr("Looking for peers")
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                    }
                }
                IconButton {
                    iconName: "blocked"
                    Accessible.name: qsTr("Stop")
                    onClicked: App.stopUpdate()
                }
            }
            Label {
                visible: root.failed
                Layout.fillWidth: true
                text: root.refused ? qsTr("The file is not signed by the release key and was deleted")
                    : qsTr("The download failed")
                color: Theme.danger
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("Press to open the downloads page")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacing
                MenuButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: root.kWebSite
                    onClicked: root.visit("https://" + root.kWebSite + "/")
                }
                MenuButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    green: !root.offered
                    text: root.kI2pSite
                    onClicked: root.visit("http://" + root.kI2pSite + "/")
                }
            }
            Label {
                Layout.fillWidth: true
                visible: root.failure.length > 0
                text: root.failure
                color: Theme.danger
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
            }
        }
        Hairline { }
        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.bottomMargin: Theme.radius
            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: Theme.contentInset
                spacing: Theme.spacing
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Version %1").arg(root.version)
                    color: Theme.text
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                }
                Label {
                    Layout.fillWidth: true
                    text: root.changelog[Tr.language] || ""
                    color: Theme.text
                    wrapMode: Text.Wrap
                }
                Repeater {
                    model: root.packages
                    ItemDelegate {
                        id: block
                        required property var modelData
                        property bool opened: false
                        Layout.fillWidth: true
                        padding: root.kBlockPadding
                        focusPolicy: Theme.pressFocus
                        background: BlockFrame { pressed: block.down; hovered: block.hovered }
                        text: block.modelData.name
                        onClicked: block.opened = !block.opened
                        contentItem: ColumnLayout {
                            spacing: Theme.spacing
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.spacing
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    Label {
                                        Layout.fillWidth: true
                                        horizontalAlignment: Text.AlignLeft
                                        text: block.text
                                        color: Theme.text
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        horizontalAlignment: Text.AlignLeft
                                        text: block.modelData.version
                                        color: Theme.textDim
                                        font.pixelSize: Theme.fontSmall
                                        elide: Text.ElideRight
                                    }
                                }
                                Icon {
                                    name: "chevron"
                                    color: Theme.textDim
                                    rotation: block.opened ? root.kHalfTurn : 0
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                visible: block.opened
                                text: block.modelData.changelog[Tr.language] || ""
                                color: Theme.text
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }
        }
    }
}
