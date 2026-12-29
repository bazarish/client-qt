// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property var updateFile: ({})
    property var updateDownload: ({})
    property int updateStops: 0
    function stopUpdate() { updateStops += 1; updateDownload = ({}) }
    property var updateFetched: []
    function fetchUpdate(place) { updateFetched = updateFetched.concat([String(place)]) }
    property int updateUses: 0
    function useUpdate() { updateUses += 1 }
    property bool lightTheme: true
    property bool mobile: true
    property int keyboardInset: 0
    property int maxReactionChars: 16
    property bool uiLockEnabled: false
    property bool uiLocked: false
    property bool inFront: true
    property int unreadElsewhere: 0
    property bool storiesInBackground: false
    property int picks: 0
    signal storyMediaPicked(string uri, string preview)
    signal storyPickFailed(string reason)
    property int storyDrops: 0
    function pickStoryMedia() { picks += 1 }
    function dropStoryPick() { storyDrops += 1 }
    function holdFeedback() {}
    function tapFeedback() {}
    function copyText(text) {}
    function lockUi() {}
    function markupPlain(text) { return text }
    function linksHtml(text) { return text.replace(/https?:\/\/\S+/g, function(url) { return "<a href=\"" + url + "\">" + url + "</a>" }) }
    function isAppLink(link) { return false }
}
