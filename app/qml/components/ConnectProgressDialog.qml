// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Dialog {
    id: root
    property var session: null

    property bool suppressed: false
    readonly property int kTickMs: 1000
    readonly property int kSecondsInMinute: 60
    readonly property int kClockDigits: 2
    property real startedAt: 0
    property int elapsed: 0

    function clock(seconds) {
        const rest = seconds % root.kSecondsInMinute
        return Math.floor(seconds / root.kSecondsInMinute) + ":" + String(rest).padStart(root.kClockDigits, "0")
    }

    Timer {
        interval: root.kTickMs
        repeat: true
        running: root.startedAt > 0
        onTriggered: root.elapsed = Math.floor((Date.now() - root.startedAt) / root.kTickMs)
    }

    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    onClosed: if (root.session && root.session.connecting) { root.suppressed = true }
    anchors.centerIn: Overlay.overlay
    width: Math.min(Theme.windowWidth, parent ? parent.width - Theme.windowSideRoom : Theme.windowWidth)
    height: Math.min(parent ? parent.height - Theme.windowTopRoom : implicitHeight, implicitHeight)
    padding: 0

    Connections {
        target: root.session
        function onConnectStateChanged() {
            if (root.session.connecting) {
                if (root.startedAt === 0) {
                    root.startedAt = Date.now()
                    root.elapsed = 0
                }
                if (!root.suppressed) {
                    root.open()
                }
            } else {
                root.startedAt = 0
                root.suppressed = false
                root.close()
            }
        }
    }

    background: DialogFrame { }
    header: WindowHeader {
        title: qsTr("Connecting this account")
        onCloseClicked: root.close()
    }

    contentItem: ColumnLayout {
        spacing: 14
        Layout.fillWidth: true

        ColumnLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.contentInset
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            spacing: 8

            ProgressBar {
                Layout.fillWidth: true
                from: 0; to: 100
                value: root.session ? root.session.connectPercent : 0
                Behavior on value { NumberAnimation { duration: 250 } }
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: root.session ? root.session.connectPhase : ""
                    color: Theme.text
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Label {
                    text: (root.session ? root.session.connectPercent : 0) + "%"
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                Label {
                    text: root.clock(root.elapsed)
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
            }
            Label {
                text: qsTr("The first connection over I2P can take several minutes. Do not close the app.")
                color: Theme.textFaint
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            Label {
                text: qsTr("The panel on the right shows the progress")
                color: Theme.textFaint
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Button {
                focusPolicy: Theme.pressFocus
                text: qsTr("Hide")
                leftPadding: 12
                rightPadding: 12
                onClicked: root.close()
                background: Rectangle { radius: 8; color: Theme.surfaceAlt; border.color: Theme.border }
                contentItem: IconLabel { name: "close"; color: Theme.text }
            }
        }

        Item { Layout.fillWidth: true; implicitHeight: 8 }
    }
}
