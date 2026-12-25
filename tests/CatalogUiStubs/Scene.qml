// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import Bazarish

ApplicationWindow {
    width: 480
    height: 700
    visible: true

    QtObject {
        id: session
        objectName: "session"
        property string asked: ""
        property int calls: 0
        property int cancels: 0
        signal catalogStep(string call, string connectingTo, string waitingFor)
        signal catalogPart(string call, var hits)
        function cancelCatalogSearch() { cancels += 1 }
        signal catalogResult(string call, var hits, string problem)
        function searchCatalog(query) {
            asked = query
            calls += 1
            return String(calls)
        }
        function typedAlias(typed) { return typed.startsWith("!") }
        function aliasProblem(typed) { return "" }
        function inviteProblem(typed) { return "" }
        function contactFor(invite) { return "" }
    }

    CatalogSearchPane {
        id: pane
        objectName: "pane"
        anchors.fill: parent
        session: session
        property string picked: ""
        onChosen: function(invite) { pane.picked = invite }
    }

    NewChatSheet {
        objectName: "newChat"
        session: session
    }
}
