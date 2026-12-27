// Bazarish project (c) 2026
import QtQuick
import Bazarish

Timer {
    id: root
    property date today: new Date()
    readonly property int kGraceMs: 1000

    function untilNextDay(from) {
        const next = new Date(from.getFullYear(), from.getMonth(), from.getDate() + 1)
        return next.getTime() - from.getTime() + root.kGraceMs
    }

    running: true
    repeat: true
    interval: root.untilNextDay(root.today)
    onTriggered: root.today = new Date()

    // The timer stands still while a phone sleeps.
    property Connections wake: Connections {
        target: App
        function onInFrontChanged() { root.today = new Date() }
    }
}
