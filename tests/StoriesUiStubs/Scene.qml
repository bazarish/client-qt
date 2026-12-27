// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

ApplicationWindow {
    id: window
    width: 400
    height: 760
    visible: true
    property var toasts: []
    property bool rightToLeft: false
    property real chatsWidth: width
    LayoutMirroring.enabled: rightToLeft
    LayoutMirroring.childrenInherit: true
    function showToast(message) { toasts = toasts.concat([message]) }
    function clearToasts() { toasts = [] }

    readonly property real hourMs: 3600000
    readonly property real now: Date.now()

    function story(id, author, mine, hoursAgo, video, phase, seen, text) {
        return { id: id, author: author, mine: mine, sentAt: window.now - hoursAgo * window.hourMs,
            expiresAt: window.now + 24 * window.hourMs, text: text, video: video, name: video ? "clip.mp4" : "",
            size: video ? 4194304 : 0, phase: phase, seen: seen, seenBy: mine ? ["fp-bob", "fp-carol"] : [],
            reactions: mine ? { "fp-bob": "❤️" } : {}, myReaction: "" }
    }

    QtObject {
        id: session
        objectName: "session"
        property string fingerprint: "fp-me"
        property string displayName: "Me"
        property var stories: [
            window.story("m1", "fp-me", true, 5, false, 0, false, "Morning in Plovdiv"),
            window.story("m2", "fp-me", true, 1, true, 3, false, ""),
            window.story("c1", "fp-carol", false, 3, false, 0, true, "Seen already"),
            window.story("b1", "fp-bob", false, 4, false, 0, true, "First one"),
            window.story("b2", "fp-bob", false, 2, false, 0, false, "A caption that runs over two lines so the footer wraps it, see https://example.org/plovdiv"),
            window.story("b3", "fp-bob", false, 1, true, 1, false, "")
        ]
        property bool canPublishStory: true
        property bool storySeederReady: false
        property var lastStoryAudience: ({ only: true, contacts: ["fp-carol"] })
        property var standardReactions: ["👍", "❤️", "😂", "😮", "😢", "🔥"]
        property var recentReactions: []
        property var opened: []
        property var fetched: []
        property var deleted: []
        property var replies: []
        property var reacted: []
        property var published: []
        readonly property string pictures: Qt.resolvedUrl("pics/")
        function contactName(fp) { return fp === "fp-bob" ? "Bob" : fp === "fp-carol" ? "Carol" : fp === "fp-dan" ? "Dan" : fp }
        function storyPictureUrl(id) { return pictures + (id === "b2" ? "tall.png" : "wide.png") }
        function posterUrl(id) { return pictures + "poster.png" }
        function storyThumbUrl(id) { return pictures + "wide.png" }
        property bool marksSeen: false
        function openStory(author, id) {
            opened = opened.concat([id])
            if (marksSeen) {
                stories = stories.map(story => story.id === id ? Object.assign({}, story, { seen: true }) : story)
            }
        }
        function fetchStory(author, id) { fetched = fetched.concat([id]) }
        function deleteStory(id) { deleted = deleted.concat([id]) }
        function replyToStory(author, id, text) { replies = replies.concat([id + ":" + text]) }
        function reactToStory(author, id, emoji) {
            reacted = reacted.concat([id + ":" + emoji])
            stories = stories.map(story => story.id === id ? Object.assign({}, story, { myReaction: emoji }) : story)
        }
        function storyContacts() {
            return [{ fingerprint: "fp-bob", name: "Bob" }, { fingerprint: "fp-carol", name: "Carol" },
                { fingerprint: "fp-dan", name: "Dan" }]
        }
        function storyIsVideo(url) { return String(url).endsWith(".mp4") }
        function storyFileName(url) { return "clip.mp4" }
        function publishStory(url, text, days, only, contacts, edit) {
            const part = edit.part ? [edit.part.x, edit.part.y, edit.part.width, edit.part.height]
                .map(value => value.toFixed(3)).join(",") : edit.fromMs + "+" + edit.lengthMs
            published = published.concat([[String(url), text, days, only, contacts.join(","), part].join("|")])
        }
        readonly property var pictureOrder: ["p1", "p2", "p3"]
        function pictureBeside(e2eId, step) {
            const at = pictureOrder.indexOf(e2eId) + step
            return at >= 0 && at < pictureOrder.length
                ? { found: true, e2eId: pictureOrder[at], name: pictureOrder[at] + ".png" } : { found: false }
        }
        function savePictureToDownloads(e2eId, name) { return true }
        function copyPicture(e2eId) {}
        function defaultPictureSaveUrl(e2eId, name) { return "" }
        function attachMedia(player, id, size, name) { return false }
        function releaseMedia(player) {}

        readonly property ListModel chatList: ListModel {
            ListElement { fingerprint: "fp-bob"; name: "Bob"; saved: false; pinned: false; lastTime: 0; lastText: "See my story"; mentions: 0; unread: 2 }
            ListElement { fingerprint: "fp-carol"; name: "Carol"; saved: false; pinned: false; lastTime: 0; lastText: "Ok"; mentions: 0; unread: 0 }
            ListElement { fingerprint: "fp-dan"; name: "Dan"; saved: false; pinned: false; lastTime: 0; lastText: "No stories here"; mentions: 0; unread: 0 }
        }
        property int contactsRevision: 0
        property int presenceRevision: 0
        property string activePeer: ""
        property bool syncing: false
        property bool reachable: true
        property bool uploading: false
        property bool downloading: false
        property bool searching: false
        property real syncProgress: 0
        function contactKind(fp) { return "user" }
        function peerOnline(fp) { return false }
        function peerTyping(fp) { return false }
        function setChatFilter(text) {}
        function setVisibleChats(peers) {}
        function openConversation(fp) {}
        function pinChat(fp, pinned) {}
        function openAtFirstMention(fp) {}
    }
    ChatList {
        objectName: "chats"
        width: window.chatsWidth
        height: parent.height
        session: session
        property var globalSearches: []
        onGlobalSearchRequested: function(query) { globalSearches = globalSearches.concat([query]) }
    }
    ImageViewer { session: session }
}
