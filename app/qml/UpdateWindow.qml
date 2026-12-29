// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    property string version: ""
    property var changelog: ({})
    property var packages: []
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
        root.failure = ""
    }
    function visit(site) {
        root.failure = Qt.openUrlExternally(site + root.page) ? ""
            : qsTr("Nothing on this system opened it. Copy the address instead.")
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
                    green: true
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
