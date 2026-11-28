// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property bool mobile: false
    property bool canPickPictures: false
    property int keyboardInset: 0
    signal picturesPicked(var uris)
    function markupPlain(text) { return text }
    function clipboardHasImage() { return false }
    function pickPictures() {}
    function holdFeedback() {}
    function utf8Bytes(text) { return unescape(encodeURIComponent(text)).length }
    function cutToUtf8Bytes(text, bytes) {
        let kept = text
        while (utf8Bytes(kept) > bytes) {
            kept = kept.slice(0, -1)
        }
        return kept
    }
    function humanBytes(bytes) { return bytes + " B" }
}
