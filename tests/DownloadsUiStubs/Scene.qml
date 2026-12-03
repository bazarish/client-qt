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
            { id: "d-enc", name: "secret.bin", encrypted: true, own: true, size: 2147483648, progress: 1, addedAt: 1764400000000,
              downloadRate: 0, uploadRate: 524288, seeders: 12, leechers: 3, seedUntil: 1764500000000,
              phase: "seeding", error: "", path: "", folder: false, peer: "fp-alice", lost: "", chat: "Alice",
              infoHash: "5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c", uploaded: 3221225472, downloaded: 0, files: [] },
            { id: "d-bad", name: "broken.iso", encrypted: false, own: false, size: 4096, progress: 0.5, addedAt: 1764200000000,
              downloadRate: 0, uploadRate: 0, seeders: 0, leechers: 0, seedUntil: 0, phase: "failed", error: "x",
              path: "", folder: false, peer: "", lost: "", chat: "", infoHash: "", uploaded: 0, downloaded: 2048, files: [] },
            { id: "d-plain", name: "public.iso", encrypted: false, own: false, size: 734003200, progress: 0.25,
              addedAt: 1764300000000, downloadRate: 98304, uploadRate: 2048, seeders: 1, leechers: 12, seedUntil: 0,
              phase: "downloading", error: "", path: "/tmp/public.iso", folder: true, peer: "", lost: "", chat: "",
              infoHash: "0123456789abcdef0123456789abcdef01234567", uploaded: 1048576, downloaded: 183500800,
              files: [ { path: "disc/readme.txt", size: 1200 },
                       { path: "disc/images/a-rather-long-name-for-the-installer-image-of-the-system.img", size: 734001000 } ] },
            { id: "d-lost", name: "moved.bin", encrypted: true, own: true, size: 734003200, progress: 1, addedAt: 1764100000000,
              downloadRate: 0, uploadRate: 0, seeders: 0, leechers: 0, seedUntil: 0, phase: "stopped", error: "",
              path: "/tmp/moved.bin", folder: false, peer: "fp-alice", lost: "changed", chat: "Alice", infoHash: "",
              uploaded: 0, downloaded: 0, files: [] }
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
