// Bazarish project (c) 2026
pragma Singleton
import QtQuick

QtObject {
    id: root
    property var answers: ({})
    property Connections app: Connections {
        target: App
        function onAccountClosed(id) { root.forgetAccount(id) }
    }

    function placeOf(accountId, host, target) {
        return accountId + " " + host + " " + target
    }
    function expect(place) {
        if (!(place in root.answers)) {
            root.answers[place] = null
        }
    }
    function renew(place, data) {
        if (place in root.answers) {
            root.answers[place] = {data: data, at: Date.now()}
        }
    }
    function recall(place) {
        return root.answers[place] || null
    }
    function forgetAccount(accountId) {
        Object.keys(root.answers).forEach(function(place) {
            if (place.startsWith(accountId + " ")) {
                delete root.answers[place]
            }
        })
    }
}
