// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property var client: null
    property var panel: null
    property string query: ""
    property string instance: ""
    property int lastSeq: 0
    property string errorText: ""
    property bool paused: false
    property int generation: 0
    readonly property int kMaxLines: 500
    readonly property int kRetryMs: 5000
    readonly property var choices: {
        const out = []
        if (root.panel) {
            root.panel.services.forEach(function(service) {
                out.push({query: "service=" + encodeURIComponent(service.name), label: service.name === service.kind ? service.name : service.name + " - " + service.kind})
            })
        }
        return out
    }
    signal changed()
    signal openLogs(string query)
    spacing: 8

    function follow() {
        if (root.query.length === 0 || root.paused) {
            return
        }
        const asked = root.generation
        feed.call("GET", "/api/service-logs?" + root.query + "&after=" + root.lastSeq, undefined, function(page) {
            if (asked !== root.generation) {
                return
            }
            if (page.instance !== root.instance) {
                if (root.instance.length > 0) {
                    lines.append({stamp: "", level: "", line: qsTr("The service restarted")})
                }
                root.instance = page.instance
                root.lastSeq = 0
            }
            page.lines.forEach(function(line) {
                lines.append({stamp: new Date(line.t).toLocaleTimeString(Qt.locale(), "HH:mm:ss"),
                    level: line.level, line: line.text})
                root.lastSeq = line.seq
            })
            while (lines.count > root.kMaxLines) {
                lines.remove(0)
            }
            root.errorText = ""
            root.follow()
        }, function(problem) {
            if (asked !== root.generation) {
                return
            }
            root.errorText = problem
            retry.restart()
        })
    }
    function choose(query) {
        feed.forget()
        picker.currentIndex = Math.max(0, root.choices.findIndex(function(entry) { return entry.query === query }))
        root.generation += 1
        root.query = query
        root.instance = ""
        root.lastSeq = 0
        lines.clear()
        root.follow()
    }

    Component.onCompleted: {
        let wanted = root.query.length > 0 ? root.query : (root.choices.length > 0 ? root.choices[0].query : "")
        if (wanted.indexOf("kind=") === 0) {
            const kind = wanted.slice("kind=".length)
            const named = root.panel.services.find(function(service) { return service.kind === kind })
            wanted = named ? "service=" + encodeURIComponent(named.name) : ""
        }
        if (wanted.length > 0) {
            root.choose(wanted)
        }
    }

    Timer {
        id: retry
        interval: root.kRetryMs
        onTriggered: root.follow()
    }

    ListModel { id: lines }

    ServerClient {
        id: feed
        session: root.client.session
        host: root.client.host
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.margins: Theme.contentInset
        spacing: 8
        Dropdown {
            id: picker
            Layout.fillWidth: true
            model: root.choices.map(function(entry) { return entry.label })
            onActivated: function(at) { root.choose(root.choices[at].query) }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            CopyableError {
                visible: root.errorText.length > 0
                Layout.fillWidth: true
                session: root.session
                reason: root.errorText
            }
            Item { Layout.fillWidth: true; visible: root.errorText.length === 0 }
            MenuButton {
                text: root.paused ? qsTr("Resume") : qsTr("Pause")
                onClicked: {
                    root.paused = !root.paused
                    feed.forget()
                    if (!root.paused) {
                        root.generation += 1
                        root.follow()
                    }
                }
            }
        }
    }

    ListView {
        id: view
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: lines
        onCountChanged: {
            if (view.atYEnd || view.count < 2) {
                Qt.callLater(view.positionViewAtEnd)
            }
        }
        delegate: Label {
            required property string stamp
            required property string level
            required property string line
            width: ListView.view.width
            leftPadding: Theme.contentInset
            rightPadding: Theme.contentInset
            text: stamp.length > 0 ? stamp + " " + level + " " + line : line
            color: level === "error" ? Theme.danger : level === "warn" ? Theme.warn : Theme.textDim
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.WrapAnywhere
        }
    }
}
