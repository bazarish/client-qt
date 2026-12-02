// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

ApplicationWindow {
    width: 600
    height: 700
    visible: true
    QtObject {
        id: session
        objectName: "session"
        property var downloads: [
            { id: "d-enc", name: "secret.bin", encrypted: true, own: true, size: 2048, progress: 1, addedAt: 300,
              downloadRate: 0, uploadRate: 512, connections: 1, seedUntil: 1764500000000, phase: "seeding",
              error: "", path: "", folder: false, peer: "fp-alice", lost: "" },
            { id: "d-bad", name: "broken.iso", encrypted: false, own: false, size: 4096, progress: 0.5, addedAt: 100,
              downloadRate: 0, uploadRate: 0, connections: 0, seedUntil: 0, phase: "failed", error: "x", path: "", folder: false,
              peer: "", lost: "" },
            { id: "d-plain", name: "public.iso", encrypted: false, own: false, size: 734003200, progress: 0.25,
              addedAt: 200, downloadRate: 98304, uploadRate: 0, connections: 2, seedUntil: 0, phase: "downloading", error: "",
              path: "/tmp/public.iso", folder: true, peer: "", lost: "" }
        ]
        property url downloadFolder: "file:///tmp"
        property var watched: []
        property var shared: []
        property var removed: []
        readonly property ListModel chatList: ListModel {
            ListElement { fingerprint: "fp-alice"; name: "Alice"; saved: false }
            ListElement { fingerprint: "fp-group"; name: "Club"; saved: false }
            ListElement { fingerprint: "fp-saved"; name: "Saved"; saved: true }
        }
        function watchDownloads(on) { watched = watched.concat([on]) }
        function takesTorrents(fp) { return fp === "fp-alice" }
        function shareDownload(id, fp) { shared = [id, fp] }
        function cancelTransfer(id) { removed = removed.concat([id]) }
        function showInFolder(path) {}
        function seedFile(url) {}
        function addDownload(source, folder) {}
        function stopSharing(id) {}
        function relocateDownload(id, url) {}
    }
    DownloadsSheet { objectName: "downloads"; session: session }
}
