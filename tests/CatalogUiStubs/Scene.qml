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
        signal catalogResult(string call, var hits, string problem)
        function searchCatalog(query) {
            asked = query
            calls += 1
            return String(calls)
        }
    }

    CatalogSearchPane {
        id: pane
        objectName: "pane"
        anchors.fill: parent
        anchors.margins: 12
        session: session
        property string picked: ""
        onChosen: function(invite) { pane.picked = invite }
    }
}
