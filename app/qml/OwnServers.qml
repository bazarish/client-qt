// Bazarish project (c) 2026
import QtQuick
import Bazarish

Item {
    id: root
    property var session: null

    function openList(from) {
        list.openFrom(from)
    }
    function openAdd(link, from) {
        add.openLink(link, from)
    }
    function openEntry(entry, from) {
        const window = entry.kind === "bot" ? botHost : entry.kind === "gateway" ? gateway : server
        window.host = entry.host
        window.name = entry.name
        window.openFrom(from)
    }

    MyServersWindow {
        id: list
        session: root.session
        onChosen: function(entry) {
            list.close()
            root.openEntry(entry, list)
        }
        onAddAsked: {
            list.close()
            add.openLink("", list)
        }
    }
    AddServerWindow {
        id: add
        session: root.session
        onConnected: function(host, name, kind) { root.openEntry({host: host, name: name, kind: kind}, null) }
    }
    ServerWindow {
        id: server
        session: root.session
    }
    GatewayWindow {
        id: gateway
        session: root.session
    }
    BotHostWindow {
        id: botHost
        session: root.session
    }
}
