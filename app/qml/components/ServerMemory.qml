// Bazarish project (c) 2026
pragma Singleton
import QtQuick

QtObject {
    id: root
    property var answers: ({})

    function keep(place, data) {
        root.answers[place] = {data: data, at: Date.now()}
    }
    function recall(place) {
        return root.answers[place]
    }
}
