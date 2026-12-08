// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Dialog {
    id: root
    property var session: null
    property string fileUrl: ""
    property int lifeDays: 1
    property bool only: false
    property var picked: ({})
    property var contacts: []
    property bool video: false
    readonly property int kPreviewHeight: 160
    readonly property int kCaptionHeight: 72
    readonly property int kListHeight: 200
    readonly property int kContactAvatar: 28

    function start(url) {
        root.fileUrl = url
        root.lifeDays = 1
        root.video = root.session.storyIsVideo(url)
        root.contacts = root.session.storyContacts()
        const last = root.session.lastStoryAudience
        root.only = last.only === true
        const chosen = {}
        for (const fingerprint of (last.contacts || [])) {
            chosen[fingerprint] = true
        }
        root.picked = chosen
        caption.text = ""
        root.open()
    }
    function chosenContacts() {
        return Object.keys(root.picked).filter(key => root.picked[key])
    }

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
    padding: 0

    background: DialogFrame { }
    header: WindowHeader {
        title: qsTr("New story")
        showClose: false
    }
    footer: DialogButtons {
        acceptText: qsTr("Publish")
        acceptEnabled: root.session !== null && root.session.canPublishStory
            && (!root.video || root.session.storySeederReady)
            && (!root.only || root.chosenContacts().length > 0)
        onAccepted: root.accept()
        onRejected: root.reject()
    }

    onAccepted: root.session.publishStory(root.fileUrl, caption.text, root.lifeDays, root.only, root.chosenContacts())

    contentItem: ColumnLayout {
        spacing: 12

        Image {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            Layout.preferredHeight: root.kPreviewHeight
            visible: !root.video
            fillMode: Image.PreserveAspectFit
            source: root.video ? "" : root.fileUrl
            sourceSize.height: root.kPreviewHeight
            asynchronous: true
        }
        IconLabel {
            Layout.topMargin: Theme.contentInset
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            visible: root.video
            name: "play"
            text: root.video ? root.session.storyFileName(root.fileUrl) : ""
        }
        Label {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            visible: root.session !== null && !root.session.canPublishStory
            text: qsTr("At most 24 stories at a time, delete one to publish")
            color: Theme.danger
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            visible: root.video && root.session !== null && !root.session.storySeederReady
            text: qsTr("A video story needs a seeder")
            color: Theme.danger
            wrapMode: Text.Wrap
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            Layout.preferredHeight: root.kCaptionHeight
            TextArea {
                id: caption
                wrapMode: TextArea.Wrap
                placeholderText: qsTr("Caption")
                color: Theme.text
                placeholderTextColor: Theme.textDim
                selectByMouse: true
                background: Rectangle { radius: 8; color: Theme.control; border.color: Theme.controlEdge }
            }
        }
        Label {
            Layout.leftMargin: Theme.contentInset
            text: qsTr("Shown for")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
        TabBar {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            currentIndex: root.lifeDays - 1
            onCurrentIndexChanged: root.lifeDays = currentIndex + 1
            background: Rectangle { radius: Theme.radius; color: Theme.surface; border.color: Theme.border }
            ModeTab { text: qsTr("1 day") }
            ModeTab { text: qsTr("2 days") }
            ModeTab { text: qsTr("3 days") }
        }
        Label {
            Layout.leftMargin: Theme.contentInset
            text: qsTr("Who sees it")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
        TabBar {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            currentIndex: root.only ? 1 : 0
            onCurrentIndexChanged: root.only = currentIndex === 1
            background: Rectangle { radius: Theme.radius; color: Theme.surface; border.color: Theme.border }
            ModeTab { text: qsTr("Everyone except") }
            ModeTab { text: qsTr("Only") }
        }
        ListView {
            id: contactList
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(root.kListHeight, contentHeight)
            clip: true
            model: root.contacts
            ScrollBar.vertical: ScrollBar { }
            delegate: ItemDelegate {
                id: contactRow
                required property var modelData
                width: ListView.view.width
                leftPadding: Theme.contentInset
                rightPadding: Theme.contentInset
                onClicked: {
                    const next = Object.assign({}, root.picked)
                    next[contactRow.modelData.fingerprint] = !next[contactRow.modelData.fingerprint]
                    root.picked = next
                }
                contentItem: RowLayout {
                    spacing: 10
                    Avatar { fingerprint: contactRow.modelData.fingerprint; size: root.kContactAvatar }
                    Label {
                        Layout.fillWidth: true
                        text: contactRow.modelData.name
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    Toggle {
                        checked: root.picked[contactRow.modelData.fingerprint] === true
                        onToggled: {
                            const next = Object.assign({}, root.picked)
                            next[contactRow.modelData.fingerprint] = checked
                            root.picked = next
                        }
                    }
                }
            }
        }
    }
}
