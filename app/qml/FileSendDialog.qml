// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Dialog {
    id: root
    property var session: null
    property var fileUrls: []
    property bool attach: false
    property bool folder: false
    readonly property int kNamesShown: 4
    readonly property bool several: root.fileUrls.length > 1

    readonly property bool carried: !root.folder && root.session !== null
        && root.fileUrls.every(url => root.session.carriedInMessage("" + url))

    function nameOf(url) {
        const s = decodeURIComponent("" + url)
        const i = s.lastIndexOf("/")
        return i >= 0 ? s.substring(i + 1) : s
    }

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
    padding: 0

    background: DialogFrame { }
    header: WindowHeader {
        title: root.folder ? qsTr("Send folder") : root.several ? qsTr("Send files") : qsTr("Send file")
        showClose: false
    }
    footer: DialogButtons {
        acceptText: root.attach ? qsTr("Attach") : qsTr("Send")
        onAccepted: root.accept()
        onRejected: root.reject()
    }

    onAccepted: {
        for (const url of root.fileUrls) {
            if (root.attach) {
                root.session.attachFile(url)
            } else {
                root.session.sendFile(url)
            }
        }
        root.fileUrls = []
    }
    onRejected: root.fileUrls = []

    contentItem: ColumnLayout {
        spacing: 12

        ColumnLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.topMargin: 16
            spacing: 4
            Repeater {
                model: root.fileUrls.slice(0, root.kNamesShown)
                MiddleElided {
                    required property var modelData
                    Layout.fillWidth: true
                    full: root.nameOf(modelData)
                    color: Theme.text
                }
            }
            Label {
                visible: root.fileUrls.length > root.kNamesShown
                Layout.fillWidth: true
                text: qsTr("and %1 more").arg(root.fileUrls.length - root.kNamesShown)
                color: Theme.textDim
            }
        }
        Label {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.bottomMargin: 12
            text: root.folder
                ? qsTr("This device will seed the folder for an hour. Seeding resumes automatically "
                    + "if the recipient asks. The app has to be online while seeding. If the folder "
                    + "is deleted, this device can no longer seed it.")
                : root.carried
                ? (root.several
                    ? qsTr("These are small files, they go inside the messages. No direct seeding is needed.")
                    : qsTr("This is a small file, it goes inside the message. No direct seeding is needed."))
                : root.several
                ? qsTr("This device will seed the files for an hour. Seeding resumes automatically "
                    + "if the recipient asks. The app has to be online while seeding. If a file "
                    + "is deleted, this device can no longer seed it.")
                : qsTr("This device will seed the file for an hour. Seeding resumes automatically "
                    + "if the recipient asks. The app has to be online while seeding. If the file "
                    + "is deleted, this device can no longer seed it.")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.Wrap
        }
    }
}
