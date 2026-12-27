// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ScrollColumn {
    id: root
    property var session: null
    property var client: null
    property string base: ""
    property var account: null
    property var posts: null
    readonly property var shown: root.posts || []
    readonly property string target: root.base + "/group/posts?limit=" + root.kPostsPage
    property string errorText: ""
    readonly property int kPostsPage: 100
    readonly property int kWordsHeight: 120
    readonly property real kDeletedOpacity: 0.5
    readonly property string words: (postWords.text + postWords.preeditText).trim()

    inset: Theme.contentInset
    spacing: 8
    ready: root.posts !== null
    listed: true

    function failed(problem) {
        root.errorText = problem
    }
    function refresh() {
        root.client.load([root.target], root.show)
    }
    function show(got) {
        root.posts = got[0]
    }
    function publish() {
        root.errorText = ""
        root.client.call("POST", root.base + "/group/posts", {text: root.words}, function() {
            postWords.text = ""
            root.refresh()
        }, root.failed)
    }
    function remove(post) {
        confirm.ask(qsTr("Delete the post?"), qsTr("The post is removed for every member"), qsTr("Delete"),
            true, function() {
                root.client.call("DELETE", root.base + "/group/posts/" + encodeURIComponent(post.id), undefined,
                    root.refresh, root.failed)
            })
    }
    function bodyOf(post) {
        return post.type === "image" ? qsTr("Picture") : post.type === "audio" ? qsTr("Voice message") : post.text
    }
    function reactionsOf(post) {
        return Object.keys(post.reactions).map(function(emoji) { return emoji + " " + post.reactions[emoji] }).join(" ")
    }

    onClientChanged: if (root.client) { root.client.open([root.target], root.show) }

    BotConfirm { id: confirm }

    TextArea {
        id: postWords
        color: Theme.text
        placeholderTextColor: Theme.textDim
        selectByMouse: true
        background: Rectangle {
            radius: Theme.radius
            color: Theme.control
            border.color: postWords.activeFocus ? Theme.accent : Theme.controlEdge
        }
        Layout.fillWidth: true
        Layout.preferredHeight: root.kWordsHeight
        wrapMode: TextEdit.Wrap
        placeholderText: qsTr("**bold** *italic* ~~strikethrough~~ ```code```")
    }
    BotHint {
        visible: root.words.length > 0
        text: qsTr("Preview")
    }
    BotMarkupText {
        visible: root.words.length > 0
        Layout.fillWidth: true
        source: root.words
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        MenuButton {
            primary: true
            text: qsTr("Publish")
            working: root.client !== null && root.client.doing("POST " + root.base + "/group/posts")
            enabled: root.words.length > 0
            onClicked: root.publish()
        }
    }

    Hairline { }

    BotHint {
        visible: root.shown.length === 0
        text: qsTr("No posts yet")
    }

    Repeater {
        model: root.shown
        delegate: ListBlock {
            id: postItem
            required property var modelData
            spacing: 2
            Label {
                Layout.fillWidth: true
                text: (postItem.modelData.fromHost ? (root.account ? root.account.name : "")
                    : (postItem.modelData.authorName || qsTr("no name yet")))
                    + " · " + new Date(postItem.modelData.sentAt).toLocaleString(Qt.locale(Tr.language), Locale.ShortFormat)
                    + (postItem.modelData.edited ? " · " + qsTr("edited") : "")
                    + (postItem.modelData.deleted ? " · " + qsTr("deleted") : "")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
            }
            BotMarkupText {
                visible: postItem.modelData.type === "text"
                Layout.fillWidth: true
                source: postItem.modelData.type === "text" ? postItem.modelData.text : ""
                opacity: postItem.modelData.deleted ? root.kDeletedOpacity : 1
            }
            Label {
                visible: postItem.modelData.type !== "text"
                Layout.fillWidth: true
                text: root.bodyOf(postItem.modelData)
                color: Theme.textDim
            }
            RowLayout {
                visible: !postItem.modelData.deleted || reactions.text.length > 0
                Layout.fillWidth: true
                Label {
                    id: reactions
                    Layout.fillWidth: true
                    text: root.reactionsOf(postItem.modelData)
                }
                MenuButton {
                    visible: !postItem.modelData.deleted
                    danger: true
                    text: qsTr("Delete")
                    working: root.client !== null && root.client.doing("DELETE " + root.base + "/group/posts/"
                        + encodeURIComponent(postItem.modelData.id))
                    onClicked: root.remove(postItem.modelData)
                }
            }
        }
    }
}
