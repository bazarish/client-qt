// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    bottomMargin: typing ? App.keyboardInset : 0
    property var session: null
    property string e2eId: ""
    property var localIds: []
    property string downloadId: ""
    signal forwarded()
    signal closedAll()

    function openFor(id) {
        root.e2eId = id
        root.localIds = []
        root.downloadId = ""
        filter.text = ""
        root.open()
    }
    function openForMany(ids) {
        root.e2eId = ""
        root.localIds = ids
        root.downloadId = ""
        filter.text = ""
        root.open()
    }
    function openForDownload(id) {
        root.e2eId = ""
        root.localIds = []
        root.downloadId = id
        filter.text = ""
        root.open()
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.downloadId.length > 0 ? qsTr("Share") : qsTr("Forward to")
            showBack: root.downloadId.length > 0
            onBackClicked: root.close()
            onCloseClicked: {
                const fromDownloads = root.downloadId.length > 0
                root.close()
                if (fromDownloads) {
                    root.closedAll()
                }
            }
        }

        FormField {
            id: filter
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            Layout.topMargin: Theme.contentInset
            placeholder: qsTr("Search chats")
        }

        ListView {
            id: chats
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: contentHeight
            Layout.topMargin: 8
            Layout.bottomMargin: Theme.radius
            clip: true
            model: root.session ? root.session.chatList : null
            delegate: ItemDelegate {
                width: chats.width
                height: visible ? 56 : 0
                visible: (root.downloadId.length === 0 || root.session.takesTorrents(model.fingerprint))
                    && (filter.displayText.length === 0
                        || (model.name || "").toLowerCase().indexOf(filter.displayText.toLowerCase()) >= 0)
                background: Rectangle {
                    color: parent.hovered ? Theme.surfaceAlt : "transparent"
                }
                contentItem: RowLayout {
                    spacing: 10
                    SavedMark {
                        visible: model.saved
                        size: 34
                        iconSize: 18
                    }
                    Avatar { visible: !model.saved; fingerprint: model.fingerprint; size: 34 }
                    Fingerprint {
                        value: model.fingerprint
                        replacement: model.name && model.name.length > 0 ? model.name : ""
                        color: Theme.text
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
                onClicked: {
                    // Taken first: closing tears down the delegate this handler runs in.
                    const sheet = root
                    const session = root.session
                    const message = root.e2eId
                    const many = root.localIds
                    const download = root.downloadId
                    const target = model.fingerprint
                    root.close()
                    if (download.length > 0) {
                        session.shareDownload(download, target)
                    } else if (many.length > 0) {
                        session.forwardMessages(many, target)
                    } else {
                        session.forwardMessage(message, target)
                    }
                    sheet.forwarded()
                }
            }
        }
    }
}
