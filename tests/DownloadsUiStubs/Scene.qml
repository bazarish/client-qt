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
              downloadRate: 0, uploadRate: 524288, seeders: 12, leecherCount: 2, seederPeers: [], leechers: [{ host: "4kqbz7pmvjtdlx6wlh2ixs5gkkouv3oqxfe7ccrj7y2bnw6c4cpq.b32.i2p", have: 0.45 },
                { host: "pq3mtgxbluy6xw4vdn2kyzu5xwwkhqyz2rwp7d5gw3jrhh4f7tea.b32.i2p", have: 0.08 }], seedUntil: 1764500000000, forever: false,
              phase: "seeding", error: "", path: "", folder: false, peer: "fp-alice", lost: "", chat: "Alice",
              infoHash: "5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c5c", uploaded: 3221225472, downloaded: 0, magnet: "magnet:?xt=urn:btih:00", onDisk: true, stored: false,
              verifiable: true, matchedAt: 1764450000000 },
            { id: "d-bad", name: "a-very-long-name-of-a-disc-image-that-would-push-the-buttons-out-of-the-row-if-it-were-not-cut.iso", encrypted: false, own: false, size: 4096, progress: 0.5, addedAt: 1764200000000,
              downloadRate: 0, uploadRate: 0, seeders: 0, leecherCount: 0, leechers: [], seederPeers: [], seedUntil: 0, forever: false, phase: "preparing", error: "",
              path: "", folder: false, peer: "", lost: "", chat: "", infoHash: "", uploaded: 0, downloaded: 2048, magnet: "", onDisk: false, stored: false,
              verifiable: false, matchedAt: 0 },
            { id: "d-plain", name: "public.iso", encrypted: false, own: false, size: 734003200, progress: 0.25,
              addedAt: 1764300000000, downloadRate: 98304, uploadRate: 2048, seeders: 1, leecherCount: 7, seederPeers: [{ host: "sd1bz7pmvjtdlx6wlh2ixs5gkkouv3oqxfe7ccrj7y2bnw6c4cpq.b32.i2p", have: 1 }], leechers: [{ host: "zz2bz7pmvjtdlx6wlh2ixs5gkkouv3oqxfe7ccrj7y2bnw6c4cpq.b32.i2p", have: 0.9 }, { host: "p0bz7pmvjtdlx6wlh2ixs5gkkouv3oqxfe7ccrj7y2bnw6c4cpq.b32.i2p", have: 0.1 }, { host: "p1bz7pmvjtdlx6wlh2ixs5gkkouv3oqxfe7ccrj7y2bnw6c4cpq.b32.i2p", have: 0.75 }, { host: "p2bz7pmvjtdlx6wlh2ixs5gkkouv3oqxfe7ccrj7y2bnw6c4cpq.b32.i2p", have: 0.3 }, { host: "p3bz7pmvjtdlx6wlh2ixs5gkkouv3oqxfe7ccrj7y2bnw6c4cpq.b32.i2p", have: 0.05 }, { host: "p4bz7pmvjtdlx6wlh2ixs5gkkouv3oqxfe7ccrj7y2bnw6c4cpq.b32.i2p", have: 0.6 }, { host: "p5bz7pmvjtdlx6wlh2ixs5gkkouv3oqxfe7ccrj7y2bnw6c4cpq.b32.i2p", have: 0.2 }], seedUntil: 0, forever: false,
              phase: "downloading", error: "", path: "/tmp/public.iso", folder: true, peer: "", lost: "", chat: "",
              infoHash: "0123456789abcdef0123456789abcdef01234567", uploaded: 1048576, downloaded: 183500800,
              magnet: "magnet:?xt=urn:btih:00", onDisk: true, stored: false, verifiable: false, matchedAt: 0 },
            { id: "d-lost", name: "moved.bin", encrypted: true, own: true, size: 734003200, progress: 1, addedAt: 1764100000000,
              downloadRate: 0, uploadRate: 0, seeders: 0, leecherCount: 0, leechers: [], seederPeers: [], seedUntil: 0, forever: false, phase: "stopped", error: "",
              path: "/tmp/moved.bin", folder: false, peer: "fp-alice", lost: "changed", chat: "Alice", infoHash: "",
              uploaded: 0, downloaded: 0, magnet: "magnet:?xt=urn:btih:00", onDisk: true, stored: false, verifiable: false, matchedAt: 0 }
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
        property var files: ({ "d-plain": [ { path: "disc/readme.txt", size: 1200 },
            { path: "disc/images/a-rather-long-name-for-the-installer-image-of-the-system.img", size: 734001000 } ] })
        signal downloadFilesListed(string id, var files)
        function listDownloadFiles(id) { Qt.callLater(() => downloadFilesListed(id, files[id] || [])) }
        function removeDownload(id, withData) { removed = removed.concat([id + (withData ? ":files" : ":app")]) }
        property var paused: []
        function pauseDownload(id) { paused = paused.concat([id]) }
        function resumeDownload(id) {}
        property var forever: []
        function seedForever(id, on) { forever = forever.concat([id + (on ? ":on" : ":off")]) }
        function verifyDownload(id) {}
        function showInFolder(path) {}
        property string opened: ""
        function openConversation(peer) { opened = peer }
        function playableKind(name) { return "" }
        function seedFile(url, encrypted) {}
        function saveTorrentFile(id, url) {}
        function saveMediaAs(id, size, url) {}
        function addDownload(source, folder) {}
        function relocateDownload(id, url) {}
    }
    DownloadsSheet { objectName: "downloads"; session: session }
}
