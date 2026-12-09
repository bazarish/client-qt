// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    bottomMargin: typing ? App.keyboardInset : 0
    property string title: ""
    property var contacts: []
    property var picked: ({})
    readonly property int kRowHeight: 52
    readonly property int kContactAvatar: 32

    signal changed(var picked)

    function openWith(title, contacts, picked) {
        root.title = title
        root.contacts = contacts
        root.picked = picked
        filter.text = ""
        root.open()
    }
    function set(fingerprint, on) {
        const next = Object.assign({}, root.picked)
        next[fingerprint] = on
        root.picked = next
        root.changed(next)
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: root.title
            showBack: true
            showClose: false
            onBackClicked: root.close()
        }

        FormField {
            id: filter
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            Layout.topMargin: Theme.contentInset
            placeholder: qsTr("Search")
        }

        ListView {
            id: people
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: Theme.rowInset
            Layout.bottomMargin: Theme.radius
            clip: true
            model: root.contacts
            ScrollBar.vertical: ScrollBar { }
            delegate: ItemDelegate {
                id: row
                required property var modelData
                readonly property bool on: root.picked[row.modelData.fingerprint] === true
                width: people.width
                visible: filter.displayText.length === 0
                    || row.modelData.name.toLowerCase().indexOf(filter.displayText.toLowerCase()) >= 0
                height: visible ? root.kRowHeight : 0
                leftPadding: Theme.contentInset
                rightPadding: Theme.contentInset
                background: Rectangle { color: row.hovered ? Theme.surfaceAlt : "transparent" }
                onClicked: root.set(row.modelData.fingerprint, !row.on)
                contentItem: RowLayout {
                    spacing: Theme.spacing
                    Avatar { fingerprint: row.modelData.fingerprint; size: root.kContactAvatar }
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    Toggle {
                        checked: row.on
                        onToggled: root.set(row.modelData.fingerprint, checked)
                    }
                }
            }
        }
    }
}
